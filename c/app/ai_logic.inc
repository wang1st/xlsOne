static void app_ai_start(app_state *app);
static void app_ai_finish_inline(app_state *app);
static void app_ai_show(app_state *app);
/* Included in main.c: UI thread owns app state; worker only owns snapshots. */
static void app_ai_free_cell_text(xls_merged_cell *cell)
{
    /* The worksheet owns sources and formatting. Only the result text moves. */
    free(cell->display_value);
    free(cell->single_value);
    free(cell->decision.reason);
}

static void app_ai_free_sheet_undo(app_ai_sheet_undo *undo)
{
    for(size_t i = 0; i < undo->count; ++i)
        if(undo->entries[i].active)app_ai_free_cell_text(&undo->entries[i].cell);
    free(undo->entries);
    *undo = (app_ai_sheet_undo){0};
}

static void app_ai_clear_undo(app_ai_state *ai)
{
    for(size_t i = 0; i < ai->undo_count; ++i)app_ai_free_sheet_undo(&ai->undo[i]);
    free(ai->undo);
    ai->undo = NULL;
    ai->undo_count = 0;
}

static void app_ai_forget_cell_undo(app_state *app, size_t sheet, size_t index)
{
    if(sheet >= app->ai.undo_count)return;
    app_ai_sheet_undo *undo = &app->ai.undo[sheet];
    size_t low = 0, high = undo->count;
    while(low < high) {
        size_t mid = low + (high - low) / 2;
        if(undo->entries[mid].index < index)low = mid + 1;
        else high = mid;
    }
    if(low == undo->count || undo->entries[low].index != index || !undo->entries[low].active)return;
    app_ai_free_cell_text(&undo->entries[low].cell);
    undo->entries[low].active = 0;
    if(--undo->remaining == 0)app_ai_free_sheet_undo(undo);
}

static int app_ai_can_undo(const app_state *app)
{
    return !app->ai.worker && !app->ai.preview && app->selected_sheet < app->ai.undo_count
        && app->ai.undo[app->selected_sheet].remaining > 0;
}

static void app_ai_free_sheets(xls_merged_sheet *s, size_t n)
{
    for(size_t i = 0; i<n; i++)xls_merged_sheet_free(&s[i]);
    free(s);
}

static void app_ai_restore(app_state *app)
{
    app_ai_state*a = &app->ai;
    if(a->preview)
    {
        app_ai_free_sheets(app->merged_sheets, app->merged_sheet_count);
        app->merged_sheets = a->baseline;
        app->merged_sheet_count = a->baseline_count;
        a->baseline = NULL;
        a->baseline_count = 0;
        a->preview = 0;
    }
}

static void app_ai_invalidate(app_state *app, int restore)
{
    app_ai_state*a = &app->ai;
    a->revision.draft++;
    a->restart_pending = 0;
    if(a->worker)SDL_AtomicSet(&a->worker->cancelled, 1);
    if(restore)app_ai_restore(app);
    free(a->candidate);
    a->candidate = NULL;
    xls_ai_context_free(&a->candidate_context);
    a->legacy = 0;
    a->accepted = 0;
}

static void app_ai_edit(app_state *app)
{
    app_ai_invalidate(app, 0);
}

static void app_ai_undo_current(app_state *app)
{
    if(!app_ai_can_undo(app))return;
    app_ai_sheet_undo *undo = &app->ai.undo[app->selected_sheet];
    xls_merged_sheet *sheet = &app->merged_sheets[app->selected_sheet];
    for(size_t i = 0; i < undo->count; ++i) {
        app_ai_cell_undo *entry = &undo->entries[i];
        if(!entry->active)continue;
        app_ai_free_cell_text(&sheet->cells[entry->index]);
        sheet->cells[entry->index] = entry->cell;
        entry->active = 0;
    }
    app_ai_free_sheet_undo(undo);
    app_ai_invalidate(app, 0);
    if(!app->ai.retry_needed && !app->ai.config_required)
        (void)snprintf(app->ai.message, sizeof(app->ai.message), "%s", "已撤销本表最近一次 AI 修改");
    app_set_interaction_feedback(app, "已撤销本表最近一次 AI 修改");
}

static void app_ai_before_workspace(app_state *app)
{
    app->ai.export_pending = 0;
    app_ai_invalidate(app, 1);
    app_ai_clear_undo(&app->ai);
    app->ai.revision.workspace++;
    xls_ai_context_free(&app->ai.context);
    app->ai.context_error = 0;
    app->ai.context_message[0] = 0;
    app->ai.recipe_hit = 0;
}

static int app_ai_cancelled(void *p)
{
    return SDL_AtomicGet(&((app_ai_worker*)p)->cancelled);
}

static int app_ai_worker_run(void *p)
{
    app_ai_worker*w = p;
    if(w->connection_test)
    {
        cJSON*j = cJSON_CreateObject();
        cJSON_AddStringToObject(j, "model", w->config.model);
        cJSON_AddNumberToObject(j, "max_tokens", 8);
        cJSON*a = cJSON_AddArrayToObject(j, "messages");
        cJSON*m = cJSON_CreateObject();
        cJSON_AddItemToArray(a, m);
        cJSON_AddStringToObject(m, "role", "user");
        cJSON_AddStringToObject(m, "content", "Reply with OK only.");
        char*body = cJSON_PrintUnformatted(j);
        cJSON_Delete(j);
        char *prepared = xls_ai_service_options(&w->config, body, &w->error); free(body); body = prepared;
        char*response = NULL;
        long status = 0;
        if(body && xls_ai_connection_post(&w->config, body, app_ai_cancelled, w, &response, &status, &w->error))
        {
            cJSON*root = cJSON_Parse(response);
            cJSON*choice = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(root, "choices"), 0);
            cJSON*content = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(choice, "message"), "content");
            w->success = cJSON_IsString(content) && content->valuestring[0];
            cJSON_Delete(root);
        }
        free(body);
        free(response);
        goto done;
    }
    w->decisions = calloc(w->context.count?w->context.count:1, sizeof(*w->decisions));
    if(!w->decisions)goto done;
    for(size_t start = 0; start<w->context.count; )
    {
        size_t n = w->context.count-start;
        if(n>XLS_AI_CHUNK)n = XLS_AI_CHUNK;
        for(size_t i = 1; i<n; i++)if(w->context.targets[start+i].sheet != w->context.targets[start].sheet)
        {
            n = i;
            break;
        }
        char*body = xls_ai_request_json(&w->context, start, n, w->config.model, &w->error);
        char *prepared = xls_ai_service_options(&w->config, body, &w->error); free(body); body = prepared;
        char*response = NULL;
        long status = 0;
        if(!body)goto done;
        int ok = xls_ai_connection_post(&w->config, body, app_ai_cancelled, w, &response, &status, &w->error);
        w->http_status = status;
        free(body);
        if(!ok)goto done;
        cJSON*root = cJSON_ParseWithLengthOpts(response, strlen(response)+1, NULL, 1);
        free(response);
        cJSON*choice = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(root, "choices"), 0);
        cJSON*message = cJSON_GetObjectItemCaseSensitive(choice, "message");
        cJSON*content = cJSON_GetObjectItemCaseSensitive(message, "content");
        cJSON*finish = cJSON_GetObjectItemCaseSensitive(choice, "finish_reason");
        xls_ai_decision*d = NULL;
        ok = cJSON_IsString(content) && (!cJSON_IsString(finish) || !strcmp(finish->valuestring, "stop")) && xls_ai_response_parse(&w->context, start, n, content->valuestring, &d, &w->error);
        cJSON_Delete(root);
        if(!ok)
        {
            if(w->error.code == XLS_OK)
            {
                w->error.code = XLS_ERROR_FORMAT;
                (void)snprintf(w->error.message, sizeof(w->error.message), "模型返回不完整，已保留原结果");
            }
            goto done;
        }
        memcpy(w->decisions+start, d, n*sizeof(*d));
        free(d);
        start += n;
        SDL_AtomicSet(&w->progress, (int)start);
        if(app_ai_cancelled(w))goto done;
    }
    w->success = 1;
    done:xls_ai_secret_clear(w->config.api_key, sizeof(w->config.api_key));
    SDL_AtomicSet(&w->done, 1);
    return 0;
}

static void app_ai_worker_free(app_ai_worker*w)
{
    if(!w)return;
    if(w->thread)SDL_WaitThread(w->thread, NULL);
    xls_ai_context_free(&w->context);
    free(w->decisions);
    xls_ai_secret_clear(w, sizeof(*w));
    free(w);
}

static void app_ai_poll(app_state*app)
{
    app_ai_state*a = &app->ai;
    app_ai_worker*w = a->worker;
    if(!w || !SDL_AtomicGet(&w->done))return;
    int apply_inline = 0;
    int inline_task = w->inline_result;
    if(xls_ai_revision_equal(w->revision, a->revision) && (a->config.enabled || w->connection_test) && !SDL_AtomicGet(&w->cancelled))
    {
        if(w->connection_test)
        {
            (void)snprintf(a->service_message, sizeof(a->service_message), "%s", w->success?"连接测试通过：模型已实际返回响应（未发送报表数据）":w->error.message[0]?w->error.message:"模型未返回兼容的响应，请检查服务类型和模型名称");
        }
        else if(w->success)
        {
            a->retry_needed = 0;
            free(a->candidate);
            xls_ai_context_free(&a->candidate_context);
            a->candidate = w->decisions;
            w->decisions = NULL;
            a->candidate_context = w->context;
            memset(&w->context, 0, sizeof(w->context));
            size_t changes = 0;
            for (size_t i = 0; i < a->candidate_context.count; ++i) {
                const xls_ai_target *target = &a->candidate_context.targets[i];
                const xls_merged_cell *cell = xls_merged_sheet_cell(&app->merged_sheets[target->sheet], target->row, target->column);
                if (a->candidate[i].pending || cell->kind != a->candidate[i].operation) changes++;
            }
            (void)snprintf(a->message, sizeof(a->message), changes ? "识别完成，%zu 个字段建议调整或核对" : "核对完成，本次建议与当前处理一致", changes);
            if (changes && !w->inline_result && app->dialog == APP_DIALOG_PLAN) { a->inspect = 3; a->inspect_start = 0; }
            apply_inline = w->inline_result;
            if (!changes && !apply_inline) {
                free(a->candidate);
                a->candidate = NULL;
                xls_ai_context_free(&a->candidate_context);
            }

        }
        else {
            a->config_required = w->http_status == 401 || w->http_status == 403
                || w->http_status == 404 || (w->http_status >= 300 && w->http_status < 400);
            a->retry_needed = !a->config_required;
            (void)snprintf(a->message, sizeof(a->message), "%s", w->error.message[0]?w->error.message:"AI 判断失败，当前处理结果已保留");
            if(a->config_required)
                (void)snprintf(a->config_message, sizeof(a->config_message), "%s", a->message);
        }
    }
    int same_workspace = w->revision.workspace == a->revision.workspace
        && w->revision.config == a->revision.config;
    if(inline_task && same_workspace && SDL_AtomicGet(&w->cancelled))
        (void)snprintf(a->message, sizeof(a->message), "AI 判断已取消，当前处理结果已保留");
    a->worker = NULL;
    app_ai_worker_free(w);
    if(inline_task && same_workspace && !apply_inline)app_set_interaction_feedback(app, a->message);
    if(apply_inline)app_ai_finish_inline(app);
    if(a->restart_pending)
    {
        a->restart_pending = 0;
        app_ai_start(app);
    }
}

static void app_ai_start(app_state*app)
{
    app_ai_state*a = &app->ai;
    xls_error e;
    app_ai_poll(app);
    if(a->worker)
    {
        (void)snprintf(a->message, sizeof(a->message), "已有任务正在处理，请完成或停止后再识别当前表");
        return;
    }
    if (app->selected_sheet >= app->merged_sheet_count || !app->merged_sheets[app->selected_sheet].row_count) {
        (void)snprintf(a->message, sizeof(a->message), "当前表未汇总，请先核对结构差异"); return;
    }
    if(a->network_unavailable || !a->config.enabled || a->preview || a->context_error || !a->context.count)return;
    if(!a->config.local && !a->config.api_key[0])
        (void)xls_ai_key_get(&a->config, a->config.api_key, sizeof(a->config.api_key));
    if(!xls_ai_config_validate(&a->config, &e))
    {
        a->config_required = 1;
        (void)snprintf(a->message, sizeof(a->message), "%s", e.message);
        (void)snprintf(a->config_message, sizeof(a->config_message), "%s", e.message);
        return;
    }
    if(!xls_ai_consent_valid(&a->config))
    {
        a->config_required = 1;
        (void)snprintf(a->message, sizeof(a->message), "请先查看发送内容，并在 AI 设置中允许向该服务发送模板字段结构");
        (void)snprintf(a->config_message, sizeof(a->config_message), "%s", a->message);
        return;
    }
    xls_ai_context current;
    if (!xls_ai_context_for_sheet(&a->context, app->selected_sheet, &current, &e)) {
        (void)snprintf(a->message, sizeof(a->message), "%s", e.message);
        a->retry_needed = 1;
        return;
    }
    if (!current.count) {
        (void)snprintf(a->message, sizeof(a->message), "本表缺少可用于判断的模板字段，可继续使用本地规则");
        return;
    }
    app_ai_worker *w = calloc(1, sizeof(*w));
    if (!w) {
        xls_ai_context_free(&current);
        a->retry_needed = 1;
        (void)snprintf(a->message, sizeof(a->message), "内存不足，未启动 AI 判断");
        return;
    }
    for (size_t i = 0; i < current.count; ++i) {
        xls_ai_target *target = &current.targets[i];
        const xls_merged_cell *cell = xls_merged_sheet_cell(
            &app->merged_sheets[app->selected_sheet], target->row, target->column);
        target->baseline = cell->kind;
        target->manual = cell->is_manual;
    }
    app_ai_invalidate(app, 0);
    a->recipe_hit = 0;
    w->config = a->config;
    w->revision = a->revision;
    w->context = current;
    w->thread = SDL_CreateThread(app_ai_worker_run, "xlsone-ai", w);
    if(!w->thread)
    {
        app_ai_worker_free(w);
        a->retry_needed = 1;
        (void)snprintf(a->message, sizeof(a->message), "无法启动 AI 任务");
        return;
    }
    a->worker = w;
    (void)snprintf(a->message, sizeof(a->message), "正在参考多张表判断本页汇总方式");
}

static int app_ai_needs_settings(const app_state *app)
{
    return !app->ai.config.enabled || app->ai.config_required
        || !xls_ai_consent_valid(&app->ai.config);
}

static int app_ai_sheet_has_targets(const app_state *app)
{
    const xls_ai_context *context = &app->ai.context;
    size_t low = 0, high = context->count;
    while(low < high) {
        size_t mid = low + (high - low) / 2;
        if(context->targets[mid].sheet < app->selected_sheet)low = mid + 1;
        else high = mid;
    }
    while (low < context->count && context->targets[low].sheet == app->selected_sheet) {
        if (context->targets[low++].template_slot) return 1;
    }
    return 0;
}

static void app_ai_identify_current(app_state *app)
{
    if(app->ai.worker || app->ai.network_unavailable)return;
    if(app_ai_needs_settings(app)) {
        app_ai_show(app);
        return;
    }
    app_ai_start(app);
    if(app->ai.worker && !app->ai.worker->connection_test)app->ai.worker->inline_result = 1;
    app_set_interaction_feedback(app, app->ai.message);
}

static cJSON*app_ai_recipe_document(int document)
{
    char*json = NULL;
    cJSON*list = NULL;
    if(xls_platform_read_ai_document(document, &json))
    {
        list = cJSON_ParseWithLengthOpts(json, strlen(json)+1, NULL, 1);
        free(json);
    }
    if(!cJSON_IsArray(list))
    {
        cJSON_Delete(list);
        list = cJSON_CreateArray();
    }
    return list;
}

static cJSON*app_ai_recipe_list(void)
{
    return app_ai_recipe_document(1);
}

static int app_ai_reuse(app_state*app)
{
    app_ai_state*a = &app->ai;
    cJSON*list = app_ai_recipe_list(),
    *item,
    *match = NULL;
    int matches = 0;
    cJSON_ArrayForEach(item, list)
    {
        cJSON*d = cJSON_GetObjectItemCaseSensitive(item, "descriptor");
        if(cJSON_IsString(d) && xls_ai_context_matches(&a->context, d->valuestring))
        {
            matches++;
            match = item;
        }
    }
    int ok = 0;
    if(matches == 1)
    {
        char*json = cJSON_PrintUnformatted(match);
        xls_error e;
        if(json)ok = xls_ai_recipe_apply(json, &a->context, app->merged_sheets, app->merged_sheet_count, &e);
        free(json);
    }
    cJSON_Delete(list);
    return ok;
}

static int app_ai_legacy_candidate(app_state*app)
{
    app_state shadow = *app;
    shadow.merged_sheets = calloc(app->merged_sheet_count, sizeof(*shadow.merged_sheets));
    if(!shadow.merged_sheets)return 0;
    xls_error e;
    for(size_t i = 0; i<app->merged_sheet_count; i++)if(!xls_merge_validated_sheet(app->workbooks, app->workbook_count, &app->validation, app->merged_sheets[i].sheet_name, &shadow.merged_sheets[i], &e))
    {
        app_ai_free_sheets(shadow.merged_sheets, app->merged_sheet_count);
        return 0;
    }
    size_t applied = app_apply_saved_rules(&shadow);
    int ok = 0;
    if(applied)
    {
        for(size_t si = 0; si<shadow.merged_sheet_count; si++)for(size_t j = 0; j<shadow.merged_sheets[si].row_count*shadow.merged_sheets[si].column_count; j++)
        {
            xls_merged_cell*m = &shadow.merged_sheets[si].cells[j];
            if(m->kind == XLS_CELL_MIXED || m->kind == XLS_CELL_SINGLE)(void)xls_merged_cell_set_kind(m, XLS_CELL_LABEL, &e);
        }
        xls_ai_context context =
        {
            0
        };
        if(xls_ai_context_build(shadow.merged_sheets, shadow.merged_sheet_count, &context, &e))
        {
            xls_ai_decision*d = calloc(context.count?context.count:1, sizeof(*d));
            if(d)
            {
                for(size_t i = 0; i<context.count; i++)
                {
                    xls_ai_target*t = &context.targets[i];
                    const xls_merged_cell*m = xls_merged_sheet_cell(&shadow.merged_sheets[t->sheet], t->row, t->column);
                    d[i].operation = m->kind;
                    d[i].pending = m->requires_review;
                    (void)snprintf(d[i].reason, sizeof(d[i].reason), "旧版规则迁移候选，请核对类型与结果");
                }
                xls_ai_context_free(&app->ai.context);
                app->ai.context = context;
                app->ai.candidate = d;
                app->ai.legacy = 1;
                ok = 1;
                (void)snprintf(app->ai.message, sizeof(app->ai.message), "找到旧版规则，仅作为候选。旧多值/单值已转为标签，请预览确认。");
            }
            else xls_ai_context_free(&context);
        }
    }
    app_ai_free_sheets(shadow.merged_sheets, shadow.merged_sheet_count);
    return ok;
}

static void app_ai_workspace(app_state*app)
{
    app_ai_state*a = &app->ai;
    xls_error e;
    if(!xls_ai_context_build(app->merged_sheets, app->merged_sheet_count, &a->context, &e))
    {
        a->context_error = e.code;
        (void)snprintf(a->context_message, sizeof(a->context_message), "%s", e.message);
        return;
    }
    if(app_ai_reuse(app))
    {
        a->recipe_hit = 1;
        a->accepted = 1;
        (void)snprintf(a->message, sizeof(a->message), "已复用确认方案，本批次不调用模型");
        return;
    }
    if(!a->config_required && !a->retry_needed)
        (void)snprintf(a->message, sizeof(a->message), "当前使用本地规则");
    if(app_ai_legacy_candidate(app))return;
}

static void app_ai_load(app_state*app)
{
    app_ai_state*a = &app->ai;
    xls_ai_config_default(&a->config);
    a->remember = 1;
    char*json = NULL;
    if(xls_platform_read_ai_document(0, &json))
    {
        (void)xls_ai_config_decode(json, &a->config);
        free(json);
    }
    /* Load credentials only on an explicit AI action; ordinary local work stays independent. */
    if(!xls_ai_connection_init())
    {
        a->network_unavailable = 1;
        (void)snprintf(a->message, sizeof(a->message), "AI 网络组件初始化失败，可继续使用本地规则");
    }
}

static void app_ai_show(app_state*app)
{
    app_ai_state*a = &app->ai;
    a->edit = a->config;
    a->field = 1;
    a->replace_text = 0;
    a->inspect = 0;
    a->files = 0;
    a->key_edited = 0;
    a->key_visible = 0;
    a->providers = 0;
    a->advanced = 0;
    (void)snprintf(a->service_message, sizeof(a->service_message), "%s",
        a->config_required ? a->config_message : "");
    app->dialog = APP_DIALOG_AI;
    app->active_menu = APP_MENU_NONE;
    SDL_StartTextInput();
}

static void app_plan_show(app_state *app)
{
    app->ai.inspect = 0;
    app->ai.files = 0;
    app->ai.advanced = 0;
    app->dialog = APP_DIALOG_PLAN;
    app->active_menu = APP_MENU_NONE;
    SDL_StopTextInput();
}

static void app_validation_show(app_state *app)
{
    app->ai.inspect_page = 0;
    app->dialog = APP_DIALOG_VALIDATION;
    app->active_menu = APP_MENU_NONE;
    SDL_StopTextInput();
}

static void app_ai_test_connection(app_state*app)
{
    app_ai_state*a = &app->ai;
    xls_error e;
    if(a->network_unavailable) {
        (void)snprintf(a->service_message, sizeof(a->service_message), "AI 网络组件不可用，可继续使用本地规则");
        return;
    }
    app_ai_poll(app);
    if(a->worker)
    {
        (void)snprintf(a->service_message, sizeof(a->service_message), "请先停止当前识别任务，再测试连接");
        return;
    }
    if(!a->edit.local && !a->edit.api_key[0])
        a->key_edited = xls_ai_key_get(&a->edit, a->edit.api_key, sizeof(a->edit.api_key));
    if(!xls_ai_config_validate(&a->edit, &e))
    {
        (void)snprintf(a->service_message, sizeof(a->service_message), "%s", e.message);
        return;
    }
    app_ai_worker*w = calloc(1, sizeof(*w));
    if(!w)return;
    w->config = a->edit;
    w->revision = a->revision;
    w->connection_test = 1;
    w->thread = SDL_CreateThread(app_ai_worker_run, "xlsone-ai-test", w);
    if(!w->thread)
    {
        app_ai_worker_free(w);
        return;
    }
    a->worker = w;
    (void)snprintf(a->service_message, sizeof(a->service_message), "正在测试：只发送固定测试语句，不含报表内容");
}

static size_t app_ai_pending(const app_state*app)
{
    size_t n = 0;
    for(size_t s = 0; s<app->merged_sheet_count; s++)for(size_t i = 0; i<app->merged_sheets[s].row_count*app->merged_sheets[s].column_count; i++)if(app->merged_sheets[s].cells[i].requires_review)n++;
    return n;
}

typedef struct app_ai_pending_group
{
    size_t sheet,
    row,
    column,
    count;
    char key[768],
    title[256],
    reason[384];
} app_ai_pending_group;
static const xls_ai_target*app_ai_target_at(const xls_ai_context*c, size_t s, size_t r, size_t col)
{
    size_t lo = 0,
    hi = c->count;
    while(lo<hi)
    {
        size_t mid = lo+(hi-lo)/2;
        const xls_ai_target*t = &c->targets[mid];
        int before = t->sheet<s || (t->sheet == s && (t->row<r || (t->row == r && t->column<col)));
        if(before)lo = mid+1;
        else hi = mid;
    }
    if(lo<c->count)
    {
        const xls_ai_target*t = &c->targets[lo];
        if(t->sheet == s && t->row == r && t->column == col)return t;
    }
    return NULL;
}

static app_ai_pending_group*app_ai_pending_groups(const app_state*app, size_t*count)
{
    *count = 0;
    size_t pending = app_ai_pending(app);
    if(!pending || pending>XLS_AI_MAX_TARGETS)return NULL;
    app_ai_pending_group*groups = calloc(pending, sizeof(*groups));
    size_t slots_count = 1;
    while(slots_count<pending*2)slots_count *= 2;
    size_t*slots = malloc(slots_count*sizeof(*slots));
    if(!groups || !slots)
    {
        free(groups);
        free(slots);
        return NULL;
    }
    for(size_t i = 0; i<slots_count; i++)slots[i] = (size_t)-1;
    for(size_t s = 0; s<app->merged_sheet_count; s++)for(size_t r = 0; r<app->merged_sheets[s].row_count; r++)for(size_t col = 0; col<app->merged_sheets[s].column_count; col++)
    {
        const xls_merged_cell*m = xls_merged_sheet_cell(&app->merged_sheets[s], r, col);
        if(!m->requires_review)continue;
        const xls_ai_target*t = app_ai_target_at(&app->ai.context, s, r, col);
        char key[768];
        if(t && (t->row_label[0] || t->column_label[0]))(void)snprintf(key, sizeof(key), "%zu|%s|%s|%.383s", s, t->row_label, t->column_label, m->decision.reason);
        else (void)snprintf(key, sizeof(key), "%zu|%zu|%zu", s, r, col);
        unsigned long long hash = 1469598103934665603ULL;
        for(const unsigned char*p = (const unsigned char*)key; *p; p++)
        {
            hash^= *p;
            hash *= 1099511628211ULL;
        }
        size_t slot = (size_t)hash&(slots_count-1);
        while(slots[slot] != (size_t)-1 && strcmp(groups[slots[slot]].key, key))slot = (slot+1)&(slots_count-1);
        if(slots[slot] == (size_t)-1)
        {
            size_t i = (*count)++;
            slots[slot] = i;
            app_ai_pending_group*g = &groups[i];
            g->sheet = s;
            g->row = r;
            g->column = col;
            (void)snprintf(g->key, sizeof(g->key), "%s", key);
            (void)snprintf(g->reason, sizeof(g->reason), "%s", m->decision.reason);
            if(t && (t->row_label[0] || t->column_label[0]))(void)snprintf(g->title, sizeof(g->title), "%.100s / %.100s", t->row_label, t->column_label);
            else (void)snprintf(g->title, sizeof(g->title), "%s · 第 %zu 行，第 %zu 列", app->merged_sheets[s].sheet_name, r+1, col+1);
        }
        groups[slots[slot]].count++;
    }
    free(slots);
    return groups;
}

static void app_ai_next_pending(app_state*app)
{
    if(!app->merged_sheet_count)return;
    size_t first_sheet = app->selected_sheet < app->merged_sheet_count ? app->selected_sheet : 0;
    const xls_merged_sheet *selected = &app->merged_sheets[first_sheet];
    size_t first_cell = app->has_selection && app->selected_row < selected->row_count
        && app->selected_column < selected->column_count
        ? app->selected_row * selected->column_count + app->selected_column + 1 : 0;
    for(size_t offset = 0; offset <= app->merged_sheet_count; ++offset) {
        size_t index = (first_sheet + offset) % app->merged_sheet_count;
        const xls_merged_sheet *sheet = &app->merged_sheets[index];
        size_t start = offset == 0 ? first_cell : 0;
        size_t end = offset == app->merged_sheet_count ? first_cell : sheet->row_count * sheet->column_count;
        for(size_t pos = start; pos < end; ++pos) {
            if(!sheet->cells[pos].requires_review)continue;
            if(app->selected_sheet != index)app->first_visible_column = 0;
            app->selected_sheet = index;
            app->first_visible_sheet = index;
            app->selected_row = pos / sheet->column_count;
            app->selected_column = pos % sheet->column_count;
            app->has_selection = 1;
            app->first_visible_row = app->selected_row ? app->selected_row - 1 : 0;
            app->reveal_grid_column = 1;
            app->dialog = APP_DIALOG_NONE;
            return;
        }
    }
}

static void app_ai_next_pending_current(app_state *app)
{
    if(app->selected_sheet >= app->merged_sheet_count)return;
    const xls_merged_sheet *sheet = &app->merged_sheets[app->selected_sheet];
    size_t count = sheet->row_count * sheet->column_count;
    size_t start = app->has_selection && app->selected_row < sheet->row_count
        && app->selected_column < sheet->column_count
        ? app->selected_row * sheet->column_count + app->selected_column + 1 : 0;
    for(size_t i = 0; i < count; ++i) {
        size_t index = (start+i) % count;
        if(!sheet->cells[index].requires_review)continue;
        app->selected_row = index / sheet->column_count;
        app->selected_column = index % sheet->column_count;
        app->has_selection = 1;
        app->first_visible_row = app->selected_row ? app->selected_row-1 : 0;
        app->reveal_grid_column = 1;
        return;
    }
}

static int app_ai_preview(app_state*app)
{
    app_ai_state*a = &app->ai;
    if(!a->candidate || a->preview)return 0;
    xls_merged_sheet*next = calloc(app->merged_sheet_count, sizeof(*next));
    if(!next)return 0;
    xls_error e;
    for(size_t i = 0; i<app->merged_sheet_count; i++)
    {
        if(!xls_merge_validated_sheet(app->workbooks, app->workbook_count, &app->validation, app->merged_sheets[i].sheet_name, &next[i], &e))
        {
            app_ai_free_sheets(next, app->merged_sheet_count);
            return 0;
        }
        for(size_t j = 0; j<next[i].row_count*next[i].column_count; j++)
        {
            if(!xls_merged_cell_set_kind(&next[i].cells[j], app->merged_sheets[i].cells[j].kind, &e))
            {
                app_ai_free_sheets(next, app->merged_sheet_count);
                return 0;
            }
            next[i].cells[j].is_manual = app->merged_sheets[i].cells[j].is_manual;
            next[i].cells[j].requires_review |= app->merged_sheets[i].cells[j].requires_review;
        }
    }
    const xls_ai_context *suggestions = a->candidate_context.count ? &a->candidate_context : &a->context;
    xls_ai_context preview_context = *suggestions;
    preview_context.targets = calloc(suggestions->count ? suggestions->count : 1, sizeof(*preview_context.targets));
    if (!preview_context.targets) { app_ai_free_sheets(next, app->merged_sheet_count); return 0; }
    memcpy(preview_context.targets, suggestions->targets, suggestions->count * sizeof(*preview_context.targets));
    for (size_t i = 0; i < suggestions->count; ++i) {
        xls_ai_target *target = &preview_context.targets[i];
        target->manual = 0;
        next[target->sheet].cells[target->row * next[target->sheet].column_count + target->column].is_manual = 0;
    }
    int applied = xls_ai_apply(&preview_context, a->candidate, next, app->merged_sheet_count, &e);
    free(preview_context.targets);
    if(!applied)
    {
        app_ai_free_sheets(next, app->merged_sheet_count);
        (void)snprintf(a->message, sizeof(a->message), "%s", e.message);
        return 0;
    }
    a->baseline = app->merged_sheets;
    a->baseline_count = app->merged_sheet_count;
    app->merged_sheets = next;
    a->preview = 1;
    a->context.source_ai = a->legacy == 2?2:a->legacy?0:1;
    if(suggestions->count)app->selected_sheet = suggestions->targets[0].sheet;
    app->dialog = APP_DIALOG_NONE;
    app->has_last_override = 0;
    (void)snprintf(a->message, sizeof(a->message), "正在预览 AI 建议，尚未确认。可选择字段修正，再确认方案。");
    return 1;
}

static char *app_ai_copy_text(const char *text)
{
    if(!text)text = "";
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if(copy)memcpy(copy, text, size);
    return copy;
}

static int app_ai_stage_cell(app_ai_cell_undo *entry, const xls_merged_cell *cell, const xls_ai_decision *decision)
{
    entry->active = 1;
    entry->cell = *cell;
    entry->cell.display_value = NULL;
    entry->cell.single_value = NULL;
    entry->cell.decision.reason = app_ai_copy_text(decision->reason);
    if(!entry->cell.decision.reason)return 0;

    if(decision->pending) {
        entry->cell.display_value = app_ai_copy_text(cell->display_value);
        entry->cell.single_value = app_ai_copy_text(cell->single_value);
        entry->cell.requires_review = 1;
        return entry->cell.display_value && entry->cell.single_value;
    }
    xls_error error;
    if(!xls_merged_cell_set_kind(&entry->cell, decision->operation, &error))return 0;
    if(cell->kind != decision->operation)entry->cell.is_manual = 0;
    return 1;
}

static void app_ai_finish_inline(app_state *app)
{
    app_ai_state *ai = &app->ai;
    const xls_ai_context *context = &ai->candidate_context;
    size_t sheet_index = context->count ? context->targets[0].sheet : app->merged_sheet_count;
    app_ai_sheet_undo changes = {0};
    if(sheet_index >= app->merged_sheet_count)goto failed;
    xls_merged_sheet *sheet = &app->merged_sheets[sheet_index];
    changes.entries = calloc(context->count, sizeof(*changes.entries));
    if(!changes.entries)goto failed;
    for(size_t i = 0; i < context->count; ++i) {
        const xls_ai_target *target = &context->targets[i];
        const xls_ai_decision *decision = &ai->candidate[i];
        xls_merged_cell *cell = xls_merged_sheet_cell_mutable(sheet, target->row, target->column);
        if(target->sheet != sheet_index || !cell)goto failed;
        if(decision->pending ? cell->requires_review : (!cell->requires_review && cell->kind == decision->operation))continue;
        app_ai_cell_undo *entry = &changes.entries[changes.count++];
        entry->index = target->row * sheet->column_count + target->column;
        if(!app_ai_stage_cell(entry, cell, decision))goto failed;
    }

    if(!ai->undo) {
        ai->undo = calloc(app->merged_sheet_count, sizeof(*ai->undo));
        if(!ai->undo)goto failed;
        ai->undo_count = app->merged_sheet_count;
    }
    size_t applied_count = changes.count;
    if(changes.count) {
        /* Publish only after every changed cell and its undo entry are ready. */
        for(size_t i = 0; i < changes.count; ++i) {
            app_ai_cell_undo *entry = &changes.entries[i];
            xls_merged_cell *cell = &sheet->cells[entry->index];
            xls_merged_cell before = *cell;
            *cell = entry->cell;
            entry->cell = before;
            if(app->has_last_override && app->last_override_sheet == sheet_index
                && app->last_override_row == entry->index / sheet->column_count
                && app->last_override_column == entry->index % sheet->column_count)
                app->has_last_override = 0;
        }
        app_ai_free_sheet_undo(&ai->undo[sheet_index]);
        changes.remaining = changes.count;
        ai->undo[sheet_index] = changes;
        changes = (app_ai_sheet_undo){0};
        ai->context.source_ai = 1;
        (void)snprintf(ai->message, sizeof(ai->message), "已更新 %zu 个字段 · %.170s",
            ai->undo[sheet_index].count, sheet->sheet_name);
    } else {
        (void)snprintf(ai->message, sizeof(ai->message), "AI 判断与当前处理方式一致");
    }
    ai->undo[sheet_index].changed = applied_count;
    ai->undo[sheet_index].has_result = 1;
    goto done;
failed:
    ai->retry_needed = 1;
    (void)snprintf(ai->message, sizeof(ai->message), "未能应用 AI 判断，当前处理结果已保留");
done:
    app_ai_free_sheet_undo(&changes);
    free(ai->candidate);
    ai->candidate = NULL;
    xls_ai_context_free(&ai->candidate_context);
    app_set_interaction_feedback(app, ai->message);
}

static int app_ai_save_recipe(app_state*app)
{
    app_ai_state*a = &app->ai;
    xls_error e;
    char*json = xls_ai_recipe_encode(&a->context, app->merged_sheets, app->merged_sheet_count, &e);
    if(!json)
    {
        (void)snprintf(a->message, sizeof(a->message), "%s", e.message);
        return 0;
    }
    cJSON*recipe = cJSON_Parse(json);
    free(json);
    if(!recipe)return 0;
    cJSON*list = app_ai_recipe_list();
    for(int i = cJSON_GetArraySize(list)-1; i >= 0; i--)
    {
        cJSON*d = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(list, i), "descriptor");
        if(cJSON_IsString(d) && xls_ai_context_matches(&a->context, d->valuestring))
        {
            cJSON*old_revision = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(list, i), "revision");
            cJSON*new_revision = cJSON_GetObjectItemCaseSensitive(recipe, "revision");
            if(cJSON_IsNumber(old_revision) && cJSON_IsNumber(new_revision) && old_revision->valuedouble<1000000000)cJSON_SetNumberValue(new_revision, old_revision->valuedouble+1);
            cJSON*history = app_ai_recipe_document(2);
            cJSON*old = cJSON_Duplicate(cJSON_GetArrayItem(list, i), 1);
            if(!old)
            {
                cJSON_Delete(history);
                cJSON_Delete(recipe);
                cJSON_Delete(list);
                return 0;
            }
            cJSON_AddItemToArray(history, old);
            while(cJSON_GetArraySize(history)>20)cJSON_DeleteItemFromArray(history, 0);
            char*h = cJSON_PrintUnformatted(history);
            while (h && strlen(h) > XLS_AI_DOCUMENT_LIMIT && cJSON_GetArraySize(history) > 1) {
                free(h); cJSON_DeleteItemFromArray(history, 0); h = cJSON_PrintUnformatted(history);
            }
            int saved = h && xls_platform_write_ai_document(2, h);
            free(h);
            cJSON_Delete(history);
            if(!saved)
            {
                cJSON_Delete(recipe);
                cJSON_Delete(list);
                return 0;
            }
            cJSON_DeleteItemFromArray(list, i);
        }
    }
    cJSON_AddItemToArray(list, recipe);
    char*contents = cJSON_PrintUnformatted(list);
    int ok = contents && xls_platform_write_ai_document(1, contents);
    free(contents);
    cJSON_Delete(list);
    return ok;
}

static void app_ai_previous_recipe(app_state*app)
{
    app_ai_state*a = &app->ai;
    if(!a->context.descriptor || a->worker || a->preview)return;
    cJSON*history = app_ai_recipe_document(2);
    char*json = NULL;
    for(int i = cJSON_GetArraySize(history)-1; i >= 0; i--)
    {
        cJSON*item = cJSON_GetArrayItem(history, i);
        cJSON*d = cJSON_GetObjectItemCaseSensitive(item, "descriptor");
        if(cJSON_IsString(d) && xls_ai_context_matches(&a->context, d->valuestring))
        {
            json = cJSON_PrintUnformatted(item);
            break;
        }
    }
    cJSON_Delete(history);
    if(!json)
    {
        (void)snprintf(a->message, sizeof(a->message), "此模板暂无可恢复的上一版方案");
        return;
    }
    xls_error e;
    xls_merged_sheet*next = calloc(app->merged_sheet_count, sizeof(*next));
    if(!next)
    {
        free(json);
        return;
    }
    int ok = 1;
    for(size_t si = 0; si<app->merged_sheet_count; si++)if(!xls_merge_validated_sheet(app->workbooks, app->workbook_count, &app->validation, app->merged_sheets[si].sheet_name, &next[si], &e))
    {
        ok = 0;
        break;
    }
    if(ok)ok = xls_ai_recipe_apply(json, &a->context, next, app->merged_sheet_count, &e);
    free(json);
    xls_ai_context context =
    {
        0
    };
    if(ok)ok = xls_ai_context_build(next, app->merged_sheet_count, &context, &e);
    if(ok)
    {
        xls_ai_decision*d = calloc(context.count?context.count:1, sizeof(*d));
        if(d)
        {
            for(size_t i = 0; i<context.count; i++)
            {
                xls_ai_target*t = &context.targets[i];
                const xls_merged_cell*m = xls_merged_sheet_cell(&next[t->sheet], t->row, t->column);
                d[i].operation = m->kind;
                d[i].pending = m->requires_review;
                (void)snprintf(d[i].reason, sizeof(d[i].reason), "上一版已保存方案，请预览并确认恢复");
            }
            app_ai_invalidate(app, 0);
            xls_ai_context_free(&a->context);
            a->context = context;
            a->candidate = d;
            a->legacy = 2;
            (void)snprintf(a->message, sizeof(a->message), "上一版方案已准备好，预览后确认恢复；本批手动修改仍优先");
        }
        else xls_ai_context_free(&context);
    }
    else (void)snprintf(a->message, sizeof(a->message), "%s", e.message);
    app_ai_free_sheets(next, app->merged_sheet_count);
}

static void app_ai_accept(app_state*app)
{
    app_ai_state*a = &app->ai;
    if(a->worker || (!a->preview && a->candidate))
    {
        (void)snprintf(a->message, sizeof(a->message), "请先预览建议，或选择使用当前规则结果");
        return;
    }
    if(app_ai_pending(app))
    {
        (void)snprintf(a->message, sizeof(a->message), "仍有待确认字段，请选择求和、平均或标签后再确认");
        app_ai_next_pending(app);
        return;
    }
    if(a->context_error || !a->context.descriptor)
    {
        (void)snprintf(a->message, sizeof(a->message), "模板存在冲突，请先核对文件");
        return;
    }
    int saved = !a->remember || app_ai_save_recipe(app);
    if(a->preview)app_ai_clear_undo(a);
    app_ai_free_sheets(a->baseline, a->baseline_count);
    a->baseline = NULL;
    a->baseline_count = 0;
    a->preview = 0;
    free(a->candidate);
    a->candidate = NULL;
    xls_ai_context_free(&a->candidate_context);
    a->accepted = 1;
    a->legacy = 0;
    app->dialog = APP_DIALOG_NONE;
    (void)snprintf(a->message, sizeof(a->message), "%s", !saved?"本次已采用，未能记住。请检查配置目录；仍可导出本批结果":a->remember?"方案已确认并记忆，同模板后续自动复用":"方案已确认，仅用于本批次");
    if(a->export_pending)
    {
        a->export_pending = 0;
        app_export(app);
    }
}

static int app_ai_export_ready(app_state*app)
{
    app_ai_state*a = &app->ai;
    if(a->worker && a->worker->inline_result) {
        app_set_interaction_feedback(app, "AI 判断进行中，完成或取消后可导出");
        return 0;
    }
    int template_error = a->context_error && a->context_error != XLS_ERROR_UNSUPPORTED;
    if(template_error || app_ai_pending(app))
    {
        app_set_interaction_feedback(app, template_error?a->context_message:"还有待确认单元格，已定位到下一处");
        if(app_ai_pending(app))app_ai_next_pending(app);
        return 0;
    }
    if(a->preview)
    {
        a->export_pending = 1;
        app_plan_show(app);
        (void)snprintf(a->message, sizeof(a->message), "请先确认当前显示的方案，再导出");
        return 0;
    }
    return 1;
}

static void app_ai_shutdown(app_state*app)
{
    app_ai_state*a = &app->ai;
    if(a->worker)
    {
        SDL_AtomicSet(&a->worker->cancelled, 1);
        app_ai_worker_free(a->worker);
        a->worker = NULL;
    }
    app_ai_invalidate(app, 1);
    app_ai_clear_undo(a);
    xls_ai_context_free(&a->context);
    xls_ai_secret_clear(&a->config, sizeof(a->config));
    xls_ai_secret_clear(&a->edit, sizeof(a->edit));
    xls_ai_connection_cleanup();
}

/* Retain operations across a same-template batch change, never old sums/counts. */
typedef struct app_ai_batch_operation
{
    xls_cell_kind kind;
    unsigned manual;
} app_ai_batch_operation;
typedef struct app_ai_batch_snapshot
{
    char *descriptor;
    app_ai_batch_operation *operations;
    size_t count;
    int accepted;
} app_ai_batch_snapshot;
static app_ai_batch_snapshot app_ai_batch_capture(const app_state*app)
{
    app_ai_batch_snapshot result =
    {
        0
    };
    if(!app->ai.context.descriptor)return result;
    result.descriptor = SDL_strdup(xls_ai_context_key(&app->ai.context));
    result.accepted = app->ai.accepted;
    for(size_t si = 0; si<app->merged_sheet_count; si++)result.count += app->merged_sheets[si].row_count*app->merged_sheets[si].column_count;
    result.operations = calloc(result.count?result.count:1, sizeof(*result.operations));
    if(!result.operations)
    {
        SDL_free(result.descriptor);
        result.descriptor = NULL;
        return result;
    }
    size_t n = 0;
    for(size_t si = 0; si<app->merged_sheet_count; si++)for(size_t i = 0; i<app->merged_sheets[si].row_count*app->merged_sheets[si].column_count; i++, n++)
    {
        const xls_merged_cell*m = &app->merged_sheets[si].cells[i];
        result.operations[n].kind = m->kind;
        result.operations[n].manual = m->is_manual;
    }
    return result;
}

static void app_ai_batch_free(app_ai_batch_snapshot*s)
{
    SDL_free(s->descriptor);
    free(s->operations);
}

static void app_ai_batch_restore(app_state*app, const app_ai_batch_snapshot*old)
{
    if(!old->descriptor || !app->ai.context.descriptor || !xls_ai_context_matches(&app->ai.context, old->descriptor) || app->ai.context_error)return;
    size_t total = 0;
    for(size_t si = 0; si<app->merged_sheet_count; si++)total += app->merged_sheets[si].row_count*app->merged_sheets[si].column_count;
    if(total != old->count)return;
    size_t index = 0;
    xls_error e;
    for(size_t si = 0; si<app->merged_sheet_count; si++)for(size_t i = 0; i<app->merged_sheets[si].row_count*app->merged_sheets[si].column_count; i++, index++)
    {
        const app_ai_batch_operation*op = &old->operations[index];
        if(old->accepted || op->manual)
        {
            xls_merged_cell*m = &app->merged_sheets[si].cells[i];
            xls_field_evidence evidence = xls_field_measure(m);
            if (op->kind == XLS_CELL_LABEL && m->requires_review && (evidence.numeric || evidence.dates)
                && xls_field_source_issue(m->field_flags, &evidence)) continue;
            if(xls_merged_cell_set_kind(m, op->kind, &e))m->is_manual = op->manual;
        }
    }
    if(old->accepted)
    {
        free(app->ai.candidate);
        app->ai.candidate = NULL;
        app->ai.accepted = 1;
        (void)snprintf(app->ai.message, sizeof(app->ai.message), "已沿用本批次确认方案，按当前来源重新计算");
    }
}
