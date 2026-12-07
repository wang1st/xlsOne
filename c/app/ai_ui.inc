static void app_ai_save_settings(app_state*app)
{
    app_ai_state*a = &app->ai;
    xls_error e;
    if(strcmp(a->edit.base_url, a->config.base_url) && a->edit.api_key[0] && !a->key_edited)
    {
        xls_ai_secret_clear(a->edit.api_key, sizeof(a->edit.api_key));
        (void)snprintf(a->service_message, sizeof(a->service_message), "服务地址已变化，请重新填入该服务的密钥");
        return;
    }
    a->edit.enabled = 1;
    if(!a->edit.local && !a->key_edited && !a->edit.api_key[0])
        (void)xls_ai_key_get(&a->edit, a->edit.api_key, sizeof(a->edit.api_key));
    if(!xls_ai_config_validate(&a->edit, &e))
    {
        (void)snprintf(a->service_message, sizeof(a->service_message), "%s", e.message);
        return;
    }
    /* Service preferences do not change the displayed or confirmed scheme. */
    if(a->worker)SDL_AtomicSet(&a->worker->cancelled, 1);
    a->restart_pending = 0;
    a->revision.config++;
    a->config = a->edit;
    a->config_required = 0;
    a->config_message[0] = 0;
    a->retry_needed = 0;
    int secure = !a->key_edited
        || xls_ai_key_set(&a->config, a->config.api_key);
    if(secure)a->key_edited = 0;
    char*json = xls_ai_config_encode(&a->config);
    int stored = json && xls_platform_write_ai_document(0, json);
    free(json);
    (void)snprintf(a->service_message, sizeof(a->service_message), "%s",
        !stored ? "设置未能保存，当前仅在本次会话生效" :
        !secure && a->config.api_key[0] ? "设置已保存，密钥仅本次有效" :
        !xls_ai_consent_valid(&a->config) ? "设置已保存，请允许发送字段摘要后再使用 AI" :
        "设置已保存，可回到表格使用 AI 判断");
    (void)snprintf(a->message, sizeof(a->message), "AI 设置已更新");
}

static int app_ai_input(app_state*app, const SDL_Event*event)
{
    if(app->dialog != APP_DIALOG_AI || (app->ai.inspect || app->ai.files || app->ai.providers))return 0;
    app_ai_state*a = &app->ai;
    char*target = a->field == 0?a->edit.base_url:a->field == 1?a->edit.model:a->edit.api_key;
    size_t cap = a->field == 0?sizeof(a->edit.base_url):a->field == 1?sizeof(a->edit.model):sizeof(a->edit.api_key);
    const char*input = NULL;
    char*clipboard = NULL;
    if(event->type == SDL_TEXTINPUT)input = event->text.text;
    else if(event->type == SDL_KEYDOWN)
    {
        SDL_Keycode k = event->key.keysym.sym;
        int command = (event->key.keysym.mod&(KMOD_CTRL|KMOD_GUI)) != 0;
        if(k == SDLK_TAB)
        {
            a->field = !a->advanced && !a->edit.local && a->edit.base_url[0]
                ? (a->field == 1 ? 2 : 1) : (a->field+1)%3;
            a->replace_text = 0;
            return 1;
        }
        if(command && k == SDLK_a)
        {
            a->replace_text = 1;
            return 1;
        }
        if(k == SDLK_BACKSPACE)
        {
            if (a->worker && a->worker->connection_test) { app_ai_invalidate(app, 0); a->revision.config++; }
            a->service_message[0] = 0;
            size_t n = strlen(target);
            if(a->replace_text)target[0] = 0;
            else if(n)
            {
                do
                {
                    n--;
                }
                while(n && ((unsigned char)target[n]&0xc0u) == 0x80u);
                target[n] = 0;
            }
            a->replace_text = 0;
            if(a->field == 0)a->edit.consent = 0;
            if(a->field == 0)
            {
                xls_ai_secret_clear(a->edit.api_key, sizeof(a->edit.api_key));
                a->key_edited = 0;
            }
            else if(a->field == 2)a->key_edited = 1;
            return 1;
        }
        if(command && k == SDLK_v)
        {
            clipboard = SDL_GetClipboardText();
            input = clipboard;
        }
        else return 0;
    }
    else return 0;
    if(input)
    {
        if (a->worker && a->worker->connection_test) { app_ai_invalidate(app, 0); a->revision.config++; }
        a->service_message[0] = 0;
        size_t n = a->replace_text?0:strlen(target);
        if(a->replace_text)target[0] = 0;
        for(const unsigned char*p = (const unsigned char*)input; *p && n+1<cap; p++)if(*p >= 32u && *p != 127u)target[n++] = (char)*p;
        target[n] = 0;
        a->replace_text = 0;
        if(a->field == 0)a->edit.consent = 0;
        if(a->field == 0)
        {
            xls_ai_secret_clear(a->edit.api_key, sizeof(a->edit.api_key));
            a->key_edited = 0;
        }
        else if(a->field == 2)a->key_edited = 1;
    }
    if(clipboard)
    {
        xls_ai_secret_clear(clipboard, strlen(clipboard));
        SDL_free(clipboard);
    }
    return 1;
}

static void app_ai_focus_field(app_state *app, int field)
{
    app->ai.field = field;
    app->ai.replace_text = 0;
    SDL_StartTextInput();
}

static void app_ai_key_text(const app_state *app, char *display, size_t capacity)
{
    if (!capacity) return;
    if (app->ai.key_visible) {
        (void)snprintf(display, capacity, "%s", app->ai.edit.api_key);
        return;
    }
    size_t length = strlen(app->ai.edit.api_key);
    if (length >= capacity) length = capacity - 1;
    memset(display, '*', length); display[length] = 0;
}

static void app_ai_paste_key(app_state *app)
{
    app_ai_focus_field(app, 2);
    app->ai.replace_text = 1;
    SDL_Event event = {0};
    event.type = SDL_KEYDOWN; event.key.keysym.sym = SDLK_v;
    event.key.keysym.mod = KMOD_CTRL;
    (void)app_ai_input(app, &event);
}

static int ai_button(struct nk_context*c, struct nk_command_buffer*b, const ui_fonts*f, struct nk_rect r, const char*t, int primary)
{
    return ui_draw_button(c, b, r, t, f->body, UI_ICON_NONE, primary);
}

static void ai_line(struct nk_command_buffer*b, const ui_fonts*f, float x, float y, float w, const char*t)
{
    ui_draw_text_elided(b, nk_rect(x, y, w, 22), t, f->body, UI_TEXT, NK_TEXT_LEFT);
}

static int ai_link(struct nk_context *context, struct nk_command_buffer *canvas,
    const ui_fonts *fonts, struct nk_rect rect, const char *text)
{
    ui_draw_text(canvas, rect, text, fonts->body, UI_ACCENT, NK_TEXT_LEFT);
    return ui_clicked(context, rect);
}

static int ai_checkbox(struct nk_context *context, struct nk_command_buffer *canvas,
    const ui_fonts *fonts, struct nk_rect rect, const char *text, int checked)
{
    struct nk_rect box = nk_rect(rect.x, rect.y+5, 18, 18);
    nk_fill_rect(canvas, box, 4, checked ? UI_ACCENT : UI_BG1);
    nk_stroke_rect(canvas, box, 4, 1, checked ? UI_ACCENT : UI_BORDER);
    if(checked) {
        nk_stroke_line(canvas, box.x+4, box.y+9, box.x+8, box.y+13, 2, nk_rgb(255,255,255));
        nk_stroke_line(canvas, box.x+8, box.y+13, box.x+14, box.y+5, 2, nk_rgb(255,255,255));
    }
    ui_draw_text_elided(canvas, nk_rect(rect.x+28, rect.y, rect.w-28, rect.h), text, fonts->body, UI_TEXT, NK_TEXT_LEFT);
    return ui_clicked(context, rect);
}

typedef struct app_ai_service_preset {
    const char *name, *url, *model;
    int local;
} app_ai_service_preset;

static const app_ai_service_preset app_ai_services[] = {
    {"DeepSeek", "https://api.deepseek.com", "deepseek-flash", 0},
    {"通义千问 / 阿里云百炼", "https://dashscope.aliyuncs.com/compatible-mode/v1", "", 0},
    {"Kimi / 月之暗面", "https://api.moonshot.cn/v1", "", 0},
    {"智谱 GLM", "https://open.bigmodel.cn/api/paas/v4", "", 0},
    {"OpenAI / Chat Completions", "https://api.openai.com/v1", "", 0},
    {"本地模型 / Ollama", "http://127.0.0.1:11434/v1", "", 1},
    {"自定义 OpenAI 兼容服务", "", "", 0}
};

static void app_ai_choose_service(app_state *app, size_t index)
{
    if(index >= sizeof(app_ai_services)/sizeof(app_ai_services[0]))return;
    const app_ai_service_preset *p = &app_ai_services[index];
    /* Never carry credentials or a sending permission into another provider. */
    int enabled = app->ai.edit.enabled;
    xls_ai_secret_clear(&app->ai.edit, sizeof(app->ai.edit));
    app->ai.edit.enabled = enabled;
    app->ai.edit.local = p->local;
    (void)snprintf(app->ai.edit.base_url, sizeof(app->ai.edit.base_url), "%s", p->url);
    (void)snprintf(app->ai.edit.model, sizeof(app->ai.edit.model), "%s", p->model);
    app->ai.key_edited = 1; app->ai.key_visible = 0; app->ai.providers = 0;
    app_ai_focus_field(app, p->url[0] ? 1 : 0);
    (void)snprintf(app->ai.service_message, sizeof(app->ai.service_message), "已选择 %s，请填写该服务的模型名称和密钥；尚未保存。", p->name);
}

static void render_validation_dialog(struct nk_context *c, struct nk_command_buffer *b,
    app_state *app, const ui_fonts *f, float width, float height)
{
    float cw = width > 850 ? 790 : width-40;
    float ch = height > 650 ? 590 : height-40;
    struct nk_rect card = nk_rect((width-cw)*.5f, (height-ch)*.5f, cw, ch);
    float x = card.x+24, y = card.y+18, w = cw-48;
    render_dialog_backdrop(b, width, height);
    nk_fill_rect(b, card, 13, UI_BG1); nk_stroke_rect(b, card, 13, 1, UI_BORDER);
    ai_line(b, f, x, y, w, "汇总异常明细");
    if(render_dialog_close(c, b, card)) { app_close_dialog(app); return; }
    y += 35;
    char summary[200];
    (void)snprintf(summary, sizeof(summary), "%zu 张已汇总 · %zu 张未汇总 · %zu 项异常", app->validation.common_sheet_count,
        app->validation.skipped_sheet_count, app->validation.issue_count);
    ai_line(b, f, x, y, w, summary); y += 29;
    ai_line(b, f, x, y, w, "部分汇总只使用一致来源；未汇总表保留原因，Excel 附完整异常说明。"); y += 34;
    size_t per_page = (size_t)((ch-190)/78); if(!per_page)per_page = 1;
    size_t start = app->ai.inspect_page;
    if(start >= app->validation.issue_count)start = 0;
    if(!app->validation.issue_count)ai_line(b, f, x, y, w, "本批未发现结构异常。");
    for(size_t i = start; i < app->validation.issue_count && i < start+per_page; ++i) {
        const xls_validation_issue *issue = &app->validation.issues[i];
        (void)snprintf(summary, sizeof(summary), "来源未参与 · %s", issue->sheet_name[0] ? issue->sheet_name : "空工作簿");
        ai_line(b, f, x, y, w, summary);
        ai_line(b, f, x, y+22, w, issue->filename);
        ai_line(b, f, x, y+44, w, issue->message); y += 78;
    }
    y = card.y+ch-50;
    if(ai_button(c, b, f, nk_rect(x, y, 100, 30), "返回汇总", 0))app_close_dialog(app);
    if(start && ai_button(c, b, f, nk_rect(x+115, y, 85, 30), "上一页", 0))app->ai.inspect_page = start >= per_page ? start-per_page : 0;
    if(start+per_page < app->validation.issue_count && ai_button(c, b, f, nk_rect(x+213, y, 85, 30), "下一页", 0))app->ai.inspect_page = start+per_page;
}

static void render_ai_dialog(struct nk_context*c, struct nk_command_buffer*b, app_state*app, const ui_fonts*f, float width, float height)
{
    app_ai_state*a = &app->ai;
    float preferred_width = app->dialog == APP_DIALOG_AI ? 520.0f : 680.0f;
    float cw = width > preferred_width+40 ? preferred_width : width-40;
    float desired = app->dialog == APP_DIALOG_AI ? (a->advanced ? 650.0f : a->edit.local || !a->edit.base_url[0] ? 600.0f : 520.0f) : (a->inspect || a->files) ? 590.0f : 360.0f;
    float ch = height > desired+40 ? desired : height-40;
    struct nk_rect card = nk_rect((width-cw)*.5f, (height-ch)*.5f, cw, ch);
    float x = card.x+24,
    y = card.y+18,
    w = card.w-48;
    render_dialog_backdrop(b, width, height);
    nk_fill_rect(b, card, 13, UI_BG1);
    nk_stroke_rect(b, card, 13, 1, UI_BORDER);
    ai_line(b, f, x, y, w, app->dialog == APP_DIALOG_AI ? "AI 服务设置" : "当前表处理方式核对");
    if(render_dialog_close(c, b, card))
    {
        app_close_dialog(app);
        xls_ai_secret_clear(a->edit.api_key, sizeof(a->edit.api_key));
        return;
    }
    y += 35;
    if(app->dialog == APP_DIALOG_AI && a->providers) {
        ai_line(b, f, x, y, w, "选择模型服务，之后可自行修改地址、模型名称和 API Key。"); y += 36;
        for(size_t i = 0; i < sizeof(app_ai_services)/sizeof(app_ai_services[0]); ++i) {
            if(ai_link(c, b, f, nk_rect(x+10, y, w-20, 40), app_ai_services[i].name))app_ai_choose_service(app, i);
            y += 44;
        }
        ai_line(b, f, x, y+4, w, "当前支持 OpenAI Chat Completions 兼容接口；模型需支持文本对话。");
        if(ai_button(c, b, f, nk_rect(x, card.y+ch-48, 100, 30), "返回配置", 0))a->providers = 0;
        return;
    }
    if(a->inspect == 2)
    {
        size_t count = 0;
        app_ai_pending_group*groups = app_ai_pending_groups(app, &count);
        char header[128];
        (void)snprintf(header, sizeof(header), "按业务字段和原因归组：%zu 组，%zu 个待确认字段", count, app_ai_pending(app));
        ai_line(b, f, x, y, w, header);
        y += 30;
        size_t rows = (size_t)((ch-165)/55);
        if(!rows)rows = 1;
        size_t start = a->inspect_start;
        if(start >= count)start = 0;
        for(size_t i = start; i<count && i<start+rows; i++)
        {
            app_ai_pending_group*g = &groups[i];
            ai_line(b, f, x, y, w-115, g->title);
            ai_line(b, f, x, y+22, w-115, g->reason);
            char title[80];
            (void)snprintf(title, sizeof(title), "查看 %zu 处", g->count);
            if(ai_button(c, b, f, nk_rect(x+w-105, y+8, 105, 28), title, 0))
            {
                app->selected_sheet = g->sheet;
                app->first_visible_sheet = g->sheet;
                app->selected_row = g->row;
                app->selected_column = g->column;
                app->first_visible_row = g->row?g->row-1:0;
                app->reveal_grid_column = 1;
                app->has_selection = 1;
                app->dialog = APP_DIALOG_NONE;
                free(groups);
                return;
            }
            y += 55;
        }
        float by = card.y+ch-52;
        if(ai_button(c, b, f, nk_rect(x, by, 85, 30), "返回方案", 0))a->inspect = 0;
        if(start && ai_button(c, b, f, nk_rect(x+100, by, 75, 30), "上一页", 0))a->inspect_start = start>rows?start-rows:0;
        if(start+rows<count && ai_button(c, b, f, nk_rect(x+187, by, 75, 30), "下一页", 0))a->inspect_start = start+rows;
        if(ai_button(c, b, f, nk_rect(x+w-150, by, 150, 30), "定位下一待确认", 0))app_ai_next_pending(app);
        free(groups);
        return;
    }
    if(a->files)
    {
        ai_line(b, f, x, y, w, "排除影响该文件的全部工作表，仅本批次有效，随时可撤销。");
        y += 30;
        size_t start = a->file_page*8;
        if(start >= app->workbook_count)
        {
            a->file_page = 0;
            start = 0;
        }
        for(size_t i = start; i<app->workbook_count && i<start+8; i++)
        {
            char line[512];
            (void)snprintf(line, sizeof(line), "%zu. %s · %zu 张表", i+1, app->workbooks[i].filename, app->workbooks[i].sheet_count);
            ai_line(b, f, x, y, w-105, line);
            if(ai_button(c, b, f, nk_rect(x+w-95, y, 95, 26), "排除整份", 0))
            {
                char*path = SDL_strdup(app->workbooks[i].filepath);
                app_ai_exclude(app, path);
                SDL_free(path);
                return;
            }
            y += 30;
            for(size_t j = 0; j<app->validation.issue_count; j++)if(app->validation.issues[j].workbook_index == i)
            {
                ai_line(b, f, x+12, y, w-24, app->validation.issues[j].message);
                y += 23;
                break;
            }
        }
        float by = card.y+ch-52;
        if(ai_button(c, b, f, nk_rect(x, by, 85, 30), "返回方案", 0))a->files = 0;
        if(a->file_page && ai_button(c, b, f, nk_rect(x+96, by, 70, 30), "上一页", 0))a->file_page--;
        if(start+8<app->workbook_count && ai_button(c, b, f, nk_rect(x+176, by, 70, 30), "下一页", 0))a->file_page++;
        if(app->excluded_count && ai_button(c, b, f, nk_rect(x+w-180, by, 180, 30), "撤销最近文件排除", 0))app_ai_undo_exclusion(app);
        return;
    }
    if(a->inspect == 3 && a->candidate)
    {
        const xls_ai_context *context = a->candidate_context.count ? &a->candidate_context : &a->context;
        ai_line(b, f, x, y, w, "AI 识别建议 · 尚未采用，原汇总结果保持不变"); y += 30;
        size_t rows = (size_t)((ch-170)/68); if(!rows)rows = 1;
        size_t *visible = calloc(context->count ? context->count : 1, sizeof(*visible));
        if (!visible) return;
        size_t count = 0;
        for (size_t i = 0; i < context->count; ++i) {
            const xls_ai_target *target = &context->targets[i];
            const xls_merged_cell *cell = xls_merged_sheet_cell(&app->merged_sheets[target->sheet], target->row, target->column);
            if (a->candidate[i].pending || cell->kind != a->candidate[i].operation) visible[count++] = i;
        }
        if (!count) ai_line(b, f, x, y, w, "核对完成，本次建议与当前处理一致。");
        size_t start = a->inspect_start; if(start >= count)start = 0;
        for(size_t item = start; item < count && item < start+rows; ++item) {
            size_t i = visible[item];
            const xls_ai_target *t = &context->targets[i];
            const xls_merged_cell *m = xls_merged_sheet_cell(&app->merged_sheets[t->sheet], t->row, t->column);
            char line[256];
            (void)snprintf(line, sizeof(line), "%s · 第%zu行 第%zu列 · %s → %s%s",
                app->merged_sheets[t->sheet].sheet_name, t->row+1, t->column+1,
                xls_cell_kind_name(m->kind), a->candidate[i].pending ? "待确认" : xls_cell_kind_name(a->candidate[i].operation),
                m->is_manual ? "（与手工选择不同）" : "");
            ai_line(b, f, x, y, w, line);
            ai_line(b, f, x, y+24, w, a->candidate[i].reason); y += 68;
        }
        float by = card.y+ch-50;
        if(ai_button(c, b, f, nk_rect(x, by, 108, 40), "保留当前方案", 0)) { app_ai_invalidate(app, 0); a->inspect = 0; }
        if(start && ai_button(c, b, f, nk_rect(x+103, by, 75, 30), "上一页", 0))a->inspect_start = start >= rows ? start-rows : 0;
        if(start+rows < count && ai_button(c, b, f, nk_rect(x+190, by, 75, 30), "下一页", 0))a->inspect_start = start+rows;
        free(visible);
        if(count && ai_button(c, b, f, nk_rect(x+w-150, by, 150, 40), "预览调整效果", 1)) { a->inspect = 0; (void)app_ai_preview(app); }
        return;
    }
    if(a->inspect == 1)
    {
        xls_ai_context current;
        xls_error e;
        if (!xls_ai_context_for_sheet(&a->context, app->selected_sheet, &current, &e)) {
            ai_line(b, f, x, y, w, e.message);
            return;
        }
        size_t start = a->inspect_start;
        size_t n = current.count>start?current.count-start:0;
        if(n>XLS_AI_CHUNK)n = XLS_AI_CHUNK;
        char*payload = n ? xls_ai_request_json(&current, start, n, a->config.model, &e) : NULL;
        if (payload) { char *prepared = xls_ai_service_options(&a->config, payload, &e); free(payload); payload = prepared; }
        ai_line(b, f, x, y, w, "实际发送内容（不含认证请求头）。字段值来自结构摘要，非原始明细。");
        y += 27;
        if(payload)
        {
            size_t len = strlen(payload),
            pos = a->inspect_page;
            int lines = (int)((ch-170)/19);
            if(pos>len)pos = 0;
            for(int i = 0; i<lines && pos<len; i++)
            {
                size_t count = w>600?84:64;
                if(count>len-pos)count = len-pos;
                while(count && pos+count<len && ((unsigned char)payload[pos+count]&0xc0u) == 0x80u)count--;
                char line[256];
                memcpy(line, payload+pos, count);
                line[count] = 0;
                ai_line(b, f, x, y, w, line);
                y += 19;
                pos += count;
            }
            if(ai_button(c, b, f, nk_rect(x, card.y+ch-50, 82, 30), "返回方案", 0))a->inspect = 0;
            if(ai_button(c, b, f, nk_rect(x+95, card.y+ch-50, 82, 30), "从头查看", 0))a->inspect_page = 0;
            if(pos<len && ai_button(c, b, f, nk_rect(x+190, card.y+ch-50, 82, 30), "下一页", 0))a->inspect_page = pos;
            if(start+n<current.count && ai_button(c, b, f, nk_rect(x+285, card.y+ch-50, 98, 30), "下一批字段", 0))
            {
                a->inspect_start = start+n;
                a->inspect_page = 0;
            }
            free(payload);
        }
        else {
            ai_line(b, f, x, y, w, "当前表没有可识别字段；不会发起识别请求。");
            if(ai_button(c, b, f, nk_rect(x, card.y+ch-50, 100, 30), "返回方案", 0))a->inspect = 0;
        }
        xls_ai_context_free(&current);
        return;
    }
    if(app->dialog == APP_DIALOG_AI)
    {
        const char *provider = "自定义兼容服务";
        for(size_t i = 0; i+1 < sizeof(app_ai_services)/sizeof(app_ai_services[0]); ++i) {
            size_t length = strlen(app_ai_services[i].url);
            if(!strncmp(a->edit.base_url, app_ai_services[i].url, length)
                && (!a->edit.base_url[length] || a->edit.base_url[length] == '/')) {
                provider = app_ai_services[i].name;
                break;
            }
        }
        ai_line(b, f, x, y, w, "模型服务");
        y += 25;
        struct nk_rect provider_field = nk_rect(x, y, w, 40);
        nk_fill_rect(b, provider_field, 7, UI_BG2);
        nk_stroke_rect(b, provider_field, 7, 1, UI_BORDER);
        ai_line(b, f, x+12, y+9, w-50, provider);
        nk_stroke_line(b, x+w-25, y+17, x+w-20, y+22, 1.5f, UI_MUTED);
        nk_stroke_line(b, x+w-20, y+22, x+w-15, y+17, 1.5f, UI_MUTED);
        if(ui_clicked(c, provider_field))a->providers = 1;
        y += 56;
        const char *names[] = {"服务地址", "模型名称", "API Key"};
        const char *values[] = {a->edit.base_url, a->edit.model, a->edit.api_key};
        for(int i = 0; i < 3; ++i) {
            if(i == 0 && !a->advanced && !a->edit.local && a->edit.base_url[0])continue;
            ai_line(b, f, x, y, w, names[i]);
            if(i == 2) {
                char count[32];
                (void)snprintf(count, sizeof(count), "%zu 字符", strlen(a->edit.api_key));
                ui_draw_text(b, nk_rect(x+w-85, y, 85, 22), count, f->body, UI_MUTED, NK_TEXT_RIGHT);
            }
            y += 25;
            struct nk_rect field = nk_rect(x, y, w, 40);
            nk_fill_rect(b, field, 7, UI_BG2);
            nk_stroke_rect(b, field, 7, 1, a->field == i ? UI_ACCENT : UI_BORDER);
            char key_display[512];
            app_ai_key_text(app, key_display, sizeof(key_display));
            const char *value = i == 2 ? (values[i][0] ? key_display : a->edit.local ? "无认证的本地模型可留空" : "输入或粘贴 API Key") : values[i];
            struct nk_rect input = nk_rect(x+12, y, w-(i == 2 ? 124.0f : 24.0f), 40);
            ui_draw_text_elided(b, input, value, f->body, UI_TEXT, NK_TEXT_LEFT);
            if(i == 2) {
                if(ai_link(c, b, f, nk_rect(x+w-104, y+4, 44, 32), a->key_visible ? "隐藏" : "显示")) {
                    a->key_visible = !a->key_visible;
                    app_ai_focus_field(app, 2);
                }
                if(ai_link(c, b, f, nk_rect(x+w-52, y+4, 44, 32), "粘贴"))app_ai_paste_key(app);
            }
            if(ui_clicked(c, input)) {
                app_ai_focus_field(app, i);
                SDL_Rect text_rect = {(int)input.x, (int)input.y, (int)input.w, (int)input.h};
                SDL_SetTextInputRect(&text_rect);
            }
            xls_ai_secret_clear(key_display, sizeof(key_display));
            y += 53;
        }
        if(ai_checkbox(c, b, f, nk_rect(x, y, w, 28), "允许向此服务发送多张表的字段结构摘要", xls_ai_consent_valid(&a->edit))) {
            a->edit.consent = !xls_ai_consent_valid(&a->edit);
            if(a->edit.consent)xls_ai_consent_scope(&a->edit, a->edit.consent_scope, sizeof(a->edit.consent_scope));
        }
        y += 36;
        if(ai_link(c, b, f, nk_rect(x, y, 110, 30), a->advanced ? "收起高级设置" : "高级设置"))a->advanced = !a->advanced;
        y += 34;
        if(a->advanced) {
            if(ai_checkbox(c, b, f, nk_rect(x, y, w, 28), "本地或内网模型服务", a->edit.local)) {
                a->edit.local = !a->edit.local;
                a->edit.consent = 0;
                a->service_message[0] = 0;
            }
            y += 32;
            if(ai_link(c, b, f, nk_rect(x, y, 110, 30), "载入已存密钥")) {
                a->key_visible = 0;
                a->key_edited = xls_ai_key_get(&a->edit, a->edit.api_key, sizeof(a->edit.api_key));
                (void)snprintf(a->service_message, sizeof(a->service_message), "%s", a->key_edited ? "已载入密钥" : "未能读取，请输入或粘贴密钥");
            }
            if(ai_link(c, b, f, nk_rect(x+126, y, 80, 30), "清除密钥")) {
                int deleted = xls_ai_key_delete(&a->edit);
                xls_ai_secret_clear(a->edit.api_key, sizeof(a->edit.api_key));
                a->key_edited = 1;
                if(!strcmp(a->edit.base_url, a->config.base_url) && !strcmp(a->edit.model, a->config.model)) {
                    xls_ai_secret_clear(a->config.api_key, sizeof(a->config.api_key));
                    a->config_required = !a->config.local;
                    (void)snprintf(a->config_message, sizeof(a->config_message), "密钥已清除，请重新配置 AI");
                    if(a->worker)SDL_AtomicSet(&a->worker->cancelled, 1);
                    a->restart_pending = 0;
                    a->revision.config++;
                }
                (void)snprintf(a->service_message, sizeof(a->service_message), "%s", deleted ? "密钥已清除" : "会话密钥已清除，请检查系统凭据库");
            }
            if(ai_link(c, b, f, nk_rect(x+222, y, 110, 30), "查看发送内容")) {
                app_plan_show(app); a->inspect = 1; a->inspect_start = 0; a->inspect_page = 0;
            }
            y += 34;
        }
        ai_line(b, f, x, y, w, "保存后回到表格，按需使用大模型。");
        y += 28;
        ai_line(b, f, x, y, w, a->worker && a->worker->connection_test ? "正在测试连接…" : a->service_message);
        float footer = card.y+card.h-62;
        if(a->worker || a->network_unavailable) {
            nk_fill_rect(b, nk_rect(x+w-248, footer, 112, 40), 8, UI_BG2);
            const char *test_state = a->network_unavailable ? "连接不可用" :
                a->worker->connection_test ? "测试中…" : "判断进行中";
            ui_draw_text(b, nk_rect(x+w-248, footer, 112, 40), test_state, f->body, UI_DISABLED, NK_TEXT_CENTERED);
        } else if(ai_button(c, b, f, nk_rect(x+w-248, footer, 112, 40), "测试连接", 0))app_ai_test_connection(app);
        if(ai_button(c, b, f, nk_rect(x+w-124, footer, 124, 40), "保存设置", 1))app_ai_save_settings(app);
        return;
    }
    char overview[192];
    (void)snprintf(overview, sizeof(overview), "当前表：%.100s · %zu 个来源文件", app->selected_sheet < app->merged_sheet_count ? app->merged_sheets[app->selected_sheet].sheet_name : "尚未导入", app->selected_sheet < app->merged_sheet_count ? app->merged_sheets[app->selected_sheet].source_file_count : 0);
    ai_line(b, f, x, y, w, overview);
    y += 34;
    if(ai_link(c, b, f, nk_rect(x, y, 120, 30), a->advanced ? "收起更多选项" : "更多选项"))a->advanced = !a->advanced;
    y += 34;
    if(a->advanced) {
        if(ai_button(c, b, f, nk_rect(x, y, 145, 29), "来源文件 / 排除", 0)) { a->files = 1; a->file_page = 0; }
        if(ai_button(c, b, f, nk_rect(x+158, y, 145, 29), "查看发送内容", 0)) { a->inspect = 1; a->inspect_start = 0; a->inspect_page = 0; }
        if(ai_button(c, b, f, nk_rect(x+316, y, 130, 29), "上一版方案", 0))app_ai_previous_recipe(app);
        y += 38;
    }
    char status[512];
    size_t pending = app_ai_pending(app);
    if(a->worker && a->worker->connection_test)(void)snprintf(status, sizeof(status), "正在测试连接，不含报表数据");
    else if(a->worker)(void)snprintf(status, sizeof(status), "后台识别 %d / %zu 字段 · 关闭窗口后继续处理", SDL_AtomicGet(&a->worker->progress), a->worker->context.count);
    else (void)snprintf(status, sizeof(status), "%s", a->message);
    ai_line(b, f, x, y, w, status);
    y += 28;
    if(pending)
    {
        char t[128];
        (void)snprintf(t, sizeof(t), "核对 %zu 个待确认字段", pending);
        if(ai_button(c, b, f, nk_rect(x, y, 210, 29), t, 0))
        {
            a->inspect = 2;
            a->inspect_start = 0;
        }
    }
    else if(ai_checkbox(c, b, f, nk_rect(x, y, w, 28), "采用后记住本表处理方式", a->remember))a->remember = !a->remember;
    if(app->excluded_count && ai_button(c, b, f, nk_rect(x+245, y, 180, 29), "撤销最近一次文件排除", 0))app_ai_undo_exclusion(app);
    y += 38;
    if(a->preview)
    {
        if(ai_button(c, b, f, nk_rect(x, y, 120, 40), "取消预览", 0))
        {
            app_ai_invalidate(app, 1);
            app->dialog = APP_DIALOG_NONE;
        }
        if(ai_button(c, b, f, nk_rect(x+w-160, y, 160, 40), a->export_pending?"采用并导出":"采用本表预览方案", 1))app_ai_accept(app);
    }
    else if(a->candidate)
    {
        if(ai_button(c, b, f, nk_rect(x, y, 170, 31), "放弃建议", 0))
        {
            app_ai_invalidate(app, 1);
            (void)snprintf(a->message, sizeof(a->message), "已放弃建议，继续使用当前结果");
        }
        if(ai_button(c, b, f, nk_rect(x+w-160, y, 160, 40), "查看 AI 识别建议", 1)) { a->inspect = 3; a->inspect_start = 0; }
    }
    else if(a->worker)
    {
        if(ai_button(c, b, f, nk_rect(x, y, 200, 31), "停止并保留规则结果", 0))
        {
            app_ai_invalidate(app, 1);
            (void)snprintf(a->message, sizeof(a->message), "正在停止。停止后可确认当前规则方案。");
        }
    }
    else
    {
        if(ai_button(c, b, f, nk_rect(x, y, 148, 40), a->config.enabled?"使用大模型":"配置 AI 服务", 0))
        {
            if(!a->config.enabled)app_ai_show(app);
            else { app_close_dialog(app); app_ai_identify_current(app); }
        }


    }
}
