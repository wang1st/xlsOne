/* Exercise the real desktop state machine with injected transport/snapshots. */
#include <SDL.h>
#undef main
#define main xlsone_desktop_main
#define xls_platform_save_file xls_test_save_file
#include "../app/main.c"
#undef xls_platform_save_file
#undef main
/* Tests exercise the export gate without opening the host's native save dialog. */
int xls_test_save_file(char **path) { *path = NULL; return 0; }
#define CHECK(x) do{if(!(x)){fprintf(stderr,"workspace line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void fixture(app_state *app)
{
    memset(app, 0, sizeof(*app));
    xls_ai_config_default(&app->ai.config);
    app->ai.remember = 1;
    app->workbooks = calloc(2, sizeof(*app->workbooks));
    app->workbook_count = 2;
    xls_error e;
    for(size_t i = 0; i<2; i++)
    {
        xls_workbook*b = &app->workbooks[i];
        b->filename = SDL_strdup(i?"b.xlsx":"a.xlsx");
        b->filepath = SDL_strdup(i?"/private/b.xlsx":"/private/a.xlsx");
        b->sheets = calloc(1, sizeof(*b->sheets));
        b->sheet_count = 1;
        CHECK(xls_sheet_init(b->sheets, "Report", 2, 2, &e));
        double n = i?20:10;
        CHECK(xls_cell_set(xls_sheet_cell(b->sheets, 0, 0), "项目", NULL, NULL, NULL, 0, &e));
        CHECK(xls_cell_set(xls_sheet_cell(b->sheets, 0, 1), "万元", NULL, NULL, NULL, 0, &e));
        CHECK(xls_cell_set(xls_sheet_cell(b->sheets, 1, 0), "收入", NULL, NULL, NULL, 0, &e));
        CHECK(xls_cell_set(xls_sheet_cell(b->sheets, 1, 1), i?"20":"10", NULL, &n, NULL, 0, &e));
    }
    CHECK(app_recompute(app));
    CHECK(app->ai.context.count == 1);
}

static void candidate(app_state *app)
{
    free(app->ai.candidate);
    app->ai.candidate = calloc(app->ai.context.count, sizeof(*app->ai.candidate));
    app->ai.candidate[0].operation = XLS_CELL_AVERAGE;
    strcpy(app->ai.candidate[0].reason, "fixture average");
}

static int fake_requests;
static const char *fake_operation = "average";
static int fake_pending;
static int fake_failure;
static CURLcode fake_model(const char*url, const struct curl_slist*headers, const char*body, size_t(*write)(char*, size_t, size_t, void*), void*userdata, long*status)
{
    if(fake_failure) {
        *status = fake_failure == 1 ? 503 : fake_failure;
        return fake_failure == 1 ? CURLE_COULDNT_CONNECT : CURLE_OK;
    }
    CHECK(strstr(url, "/v1/chat/completions"));
    int auth = 0;
    for(const struct curl_slist*p = headers; p; p = p->next)if(!strcmp(p->data, "Authorization: Bearer test-secret"))auth = 1;
    CHECK(auth);
    CHECK(!strstr(body, "never-upload"));
    CHECK(!strstr(body, "test-secret"));
    fake_requests++;
    cJSON*j = cJSON_Parse(body);
    cJSON*messages = cJSON_GetObjectItemCaseSensitive(j, "messages");
    cJSON*user = cJSON_GetArrayItem(messages, 1);
    cJSON*content = cJSON_GetObjectItemCaseSensitive(user, "content");
    CHECK(cJSON_IsString(content));
    cJSON*context = cJSON_Parse(content->valuestring);
    cJSON*targets = cJSON_GetObjectItemCaseSensitive(context, "targets");
    cJSON*response = cJSON_CreateObject();
    cJSON*choices = cJSON_AddArrayToObject(response, "choices");
    cJSON*choice = cJSON_CreateObject();
    cJSON_AddItemToArray(choices, choice);
    cJSON_AddStringToObject(choice, "finish_reason", "stop");
    cJSON*message = cJSON_AddObjectToObject(choice, "message");
    cJSON*decisions = cJSON_CreateObject();
    cJSON_AddNumberToObject(decisions, "schema_version", 1);
    cJSON*array = cJSON_AddArrayToObject(decisions, "decisions");
    cJSON*t;
    cJSON_ArrayForEach(t, targets)
    {
        cJSON*id = cJSON_GetObjectItemCaseSensitive(t, "target_id");
        cJSON*d = cJSON_CreateObject();
        cJSON_AddItemToArray(array, d);
        cJSON_AddStringToObject(d, "target_id", id->valuestring);
        cJSON_AddStringToObject(d, "status", fake_pending ? "needs_review" : "suggested");
        if(fake_pending)cJSON_AddNullToObject(d, "operation");
        else cJSON_AddStringToObject(d, "operation", fake_operation);
        cJSON*evidence = cJSON_AddArrayToObject(d, "evidence_ids");
        cJSON_AddItemToArray(evidence, cJSON_CreateString(id->valuestring));
        cJSON_AddStringToObject(d, "reason", "mock average");
    }
    char*decision_json = cJSON_PrintUnformatted(decisions);
    cJSON_AddStringToObject(message, "content", decision_json);
    free(decision_json);
    cJSON_Delete(decisions);
    char*out = cJSON_PrintUnformatted(response);
    size_t size = strlen(out);
    size_t written = write(out, 1, size, userdata);
    free(out);
    cJSON_Delete(response);
    cJSON_Delete(context);
    cJSON_Delete(j);
    *status = 200;
    return written == size?CURLE_OK:CURLE_WRITE_ERROR;
}

static int mock_roundtrip(const char*url)
{
    app_state app;
    memset(&app, 0, sizeof(app));
    xls_ai_config_default(&app.ai.config);
    app.ai.config.enabled = 1;
    app.ai.config.local = 1;
    (void)snprintf(app.ai.config.base_url, sizeof(app.ai.config.base_url), "%s", url);
    strcpy(app.ai.config.api_key, "test-secret");
    app.ai.config.consent = 1;
    xls_ai_consent_scope(&app.ai.config, app.ai.config.consent_scope, sizeof(app.ai.config.consent_scope));
    app.ai.remember = 1;
    app.workbook_count = 100;
    app.workbooks = calloc(100, sizeof(*app.workbooks));
    xls_error e;
    for(size_t i = 0; i<100; i++)
    {
        xls_workbook*b = &app.workbooks[i];
        b->filename = SDL_strdup("never-upload-source.xlsx");
        b->filepath = SDL_strdup("/never-upload/source.xlsx");
        b->sheet_count = 10;
        b->sheets = calloc(10, sizeof(*b->sheets));
        for(size_t j = 0; j<10; j++)
        {
            char name[32];
            snprintf(name, sizeof(name), "Sheet%zu", j);
            CHECK(xls_sheet_init(&b->sheets[j], name, 2, 2, &e));
            CHECK(xls_cell_set(&b->sheets[j].cells[0], "项目", NULL, NULL, NULL, 0, &e));
            CHECK(xls_cell_set(&b->sheets[j].cells[1], "万元", NULL, NULL, NULL, 0, &e));
            CHECK(xls_cell_set(&b->sheets[j].cells[2], "收入", NULL, NULL, NULL, 0, &e));
            double n = (double)i;
            char value[32];
            snprintf(value, sizeof(value), "%zu", i);
            CHECK(xls_cell_set(&b->sheets[j].cells[3], value, NULL, &n, NULL, 0, &e));
        }
    }
    CHECK(app_recompute(&app));
    CHECK(!app.ai.worker && !app.ai.candidate);
    for(size_t sheet = 0; sheet < 10; ++sheet) {
        app.selected_sheet = sheet; app_ai_start(&app);
        CHECK(app.ai.worker && app.ai.worker->context.count == 1);
        for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
        CHECK(!app.ai.worker && app.ai.candidate);
        CHECK(app.merged_sheets[sheet].cells[3].sum == 4950);
        CHECK(app_ai_preview(&app));
        CHECK(app.merged_sheets[sheet].cells[3].sum == 49.5);
        CHECK(app.merged_sheets[sheet].cells[3].valid_numeric_count == 100);
        app_ai_accept(&app);
        CHECK(app.ai.accepted && app_ai_export_ready(&app));
    }
    // Recompute from files must re-use the confirmed plan without another worker.
    CHECK(app_recompute(&app));
    CHECK(app.ai.recipe_hit && !app.ai.worker);
    CHECK(app.merged_sheets[0].cells[3].sum == 49.5);
    CHECK(app_ai_export_ready(&app));
    app_ai_shutdown(&app);
    app_clear(&app);
    return 0;
}

/* Explicit developer-only integration command. Key enters through stdin only. */
static void test_optional_current_sheet(void)
{
    app_state app; fixture(&app); xls_error e;
    CHECK(xls_platform_write_ai_document(1, "[]"));
    for(size_t i = 0; i < 2; ++i) {
        xls_workbook *b = &app.workbooks[i];
        b->sheets = realloc(b->sheets, 2*sizeof(*b->sheets));
        memset(&b->sheets[1], 0, sizeof(*b->sheets)); b->sheet_count = 2;
        CHECK(xls_sheet_init(&b->sheets[1], "Other", 2, 2, &e));
        for(size_t j = 0; j < 4; ++j) {
            const xls_cell *v = &b->sheets[0].cells[j];
            CHECK(xls_cell_set(&b->sheets[1].cells[j], v->value, NULL,
                v->flags & XLS_CELL_HAS_NUMERIC_VALUE ? &v->numeric_value : NULL, NULL, 0, &e));
        }
    }
    app.ai.config.enabled = 1; app.ai.config.local = 1;
    strcpy(app.ai.config.base_url, "http://127.0.0.1:1/v1");
    strcpy(app.ai.config.api_key, "test-secret");
    app.ai.config.consent = 1;
    xls_ai_consent_scope(&app.ai.config, app.ai.config.consent_scope, sizeof(app.ai.config.consent_scope));
    xls_ai_test_transport = fake_model;
    int before = fake_requests;
    CHECK(app_recompute(&app));
    CHECK(!app.ai.worker && !app.ai.candidate && fake_requests == before);
    CHECK(app_ai_export_ready(&app)); /* AI availability never mandates AI adoption. */
    CHECK(xls_merged_cell_set_kind(&app.merged_sheets[1].cells[3], XLS_CELL_AVERAGE, &e));
    app.selected_sheet = 0;
    app_ai_start(&app);
    CHECK(app.ai.worker && app.ai.worker->context.count == 1);
    CHECK(app.ai.worker->context.targets[0].sheet == 0);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.ai.candidate && fake_requests == before+1);
    CHECK(app.merged_sheets[0].cells[3].sum == 30);
    CHECK(app_ai_export_ready(&app)); /* An unadopted suggestion does not alter export. */
    CHECK(app_ai_preview(&app));
    CHECK(app.merged_sheets[0].cells[3].sum == 15);
    CHECK(app.merged_sheets[1].cells[3].sum == 15); /* Existing scheme on other sheet survives. */
    app_ai_restore(&app);
    CHECK(app.merged_sheets[0].cells[3].sum == 30 && app.merged_sheets[1].cells[3].sum == 15);
    CHECK(app_ai_preview(&app)); app.ai.remember = 0; app_ai_accept(&app);
    CHECK(app.merged_sheets[0].cells[3].sum == 15 && app.merged_sheets[1].cells[3].sum == 15);
    app.selected_sheet = 1; app_ai_start(&app);
    CHECK(app.ai.worker && app.ai.worker->context.count == 1 && app.ai.worker->context.targets[0].sheet == 1);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(!app.ai.candidate && fake_requests == before+2);
    CHECK(strstr(app.ai.message, "建议与当前处理一致"));
    CHECK(app.selected_sheet == 1 && app.merged_sheets[0].cells[3].sum == 15);
    app_ai_invalidate(&app, 1);
    CHECK(!app.ai.candidate && !app.ai.preview && app.merged_sheets[0].cells[3].sum == 15);
    // Selecting a model service clears only its draft credentials and permission.
    app_ai_show(&app); app.ai.accepted = 1;
    strcpy(app.ai.edit.api_key, "old-provider-key"); app.ai.edit.consent = 1;
    app_ai_choose_service(&app, 2);
    CHECK(!app.ai.edit.api_key[0] && !app.ai.edit.consent);
    CHECK(!strcmp(app.ai.edit.base_url, "https://api.moonshot.cn/v1"));
    CHECK(app.ai.accepted && !strcmp(app.ai.config.base_url, "http://127.0.0.1:1/v1"));
    app_ai_choose_service(&app, 5);
    strcpy(app.ai.edit.model, "local-model");
    CHECK(app.ai.edit.local && xls_ai_config_validate(&app.ai.edit, &e));
    app_ai_shutdown(&app); app_clear(&app); xls_ai_test_transport = NULL;
}

static void test_manual_ai_review(void)
{
    app_state app; fixture(&app);
    CHECK(xls_platform_write_ai_document(1, "[]"));
    app.has_selection = 1; app.selected_row = 1; app.selected_column = 1;
    app_set_selected_kind(&app, XLS_CELL_LABEL);
    CHECK(app.merged_sheets[0].cells[3].is_manual);
    app.ai.config.enabled = 1; app.ai.config.local = 1;
    strcpy(app.ai.config.base_url, "http://127.0.0.1:1/v1");
    strcpy(app.ai.config.api_key, "test-secret");
    app.ai.config.consent = 1;
    xls_ai_consent_scope(&app.ai.config, app.ai.config.consent_scope, sizeof(app.ai.config.consent_scope));
    xls_ai_test_transport = fake_model; fake_operation = "sum";
    app_ai_start(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.ai.candidate && app.ai.candidate[0].operation == XLS_CELL_SUM);
    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_LABEL);
    CHECK(app_ai_preview(&app));
    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_SUM);
    CHECK(app.merged_sheets[0].cells[3].sum == 30);
    app_ai_restore(&app);
    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_LABEL && app.merged_sheets[0].cells[3].is_manual);
    CHECK(app_ai_preview(&app)); app_ai_accept(&app);
    CHECK(app.ai.accepted && app.merged_sheets[0].cells[3].kind == XLS_CELL_SUM);
    CHECK(app_recompute(&app));
    CHECK(app.ai.recipe_hit && app.merged_sheets[0].cells[3].sum == 30);
    for (size_t i = 0; i < app.workbook_count; ++i) {
        xls_cell *header = xls_sheet_cell(app.workbooks[i].sheets, 0, 1);
        xls_error error;
        CHECK(xls_cell_set(header, "数值", NULL, NULL, NULL, 0, &error));
    }
    CHECK(app_recompute(&app));
    app.has_selection = 1; app.selected_row = 1; app.selected_column = 1;
    app_set_selected_kind(&app, XLS_CELL_LABEL);
    fake_pending = 1; app_ai_start(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.ai.candidate && app.ai.candidate[0].pending);
    CHECK(app_ai_preview(&app));
    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_LABEL);
    CHECK(app_ai_pending(&app) == 1);
    app_ai_invalidate(&app, 1);
    CHECK(!app_ai_pending(&app) && app.merged_sheets[0].cells[3].is_manual);
    app_ai_shutdown(&app); app_clear(&app);
    xls_ai_test_transport = NULL; fake_operation = "average"; fake_pending = 0;
}

static void test_inline_ai_identification(void)
{
    app_state app; fixture(&app);
    CHECK(xls_platform_write_ai_document(1, "[]"));
    xls_error error;
    for(size_t i = 0; i < 2; ++i) {
        xls_workbook *book = &app.workbooks[i];
        book->sheets = realloc(book->sheets, 2*sizeof(*book->sheets));
        memset(&book->sheets[1], 0, sizeof(*book->sheets)); book->sheet_count = 2;
        CHECK(xls_sheet_init(&book->sheets[1], "Other", 2, 2, &error));
        for(size_t j = 0; j < 4; ++j) {
            const xls_cell *cell = &book->sheets[0].cells[j];
            double number = i ? 200 : 100;
            CHECK(xls_cell_set(&book->sheets[1].cells[j], j == 3 ? (i ? "200" : "100") : cell->value,
                NULL, j == 3 ? &number : NULL, NULL, 0, &error));
        }
    }
    CHECK(app_recompute(&app));

    app.selected_sheet = 0; app.has_selection = 1; app.selected_row = 1; app.selected_column = 1;
    CHECK(!app_ai_can_undo(&app) && app_ai_panel_control(&app) == AI_CONTROL_SETTINGS);
    app_ai_identify_current(&app);
    CHECK(app.dialog == APP_DIALOG_AI && !app.ai.worker && app_ai_export_ready(&app));
    app_close_dialog(&app);
    app.ai.network_unavailable = 1;
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_UNAVAILABLE && app_ai_export_ready(&app));
    app.ai.network_unavailable = 0;
    app_set_selected_kind(&app, XLS_CELL_LABEL);
    app.ai.config.enabled = 1; app.ai.config.local = 1;
    strcpy(app.ai.config.base_url, "http://127.0.0.1:1/v1");
    strcpy(app.ai.config.api_key, "test-secret");
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_SETTINGS);
    app.ai.config.consent = 1;
    xls_ai_consent_scope(&app.ai.config, app.ai.config.consent_scope, sizeof(app.ai.config.consent_scope));
    xls_ai_test_transport = fake_model; fake_operation = "sum";
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_RUN);
    app_ai_identify_current(&app);
    CHECK(app.ai.worker && app.dialog == APP_DIALOG_NONE);
    CHECK(!app_ai_can_undo(&app) && app_ai_panel_control(&app) == AI_CONTROL_CANCEL);
    CHECK(!app_action_enabled(&app, APP_ACTION_EXPORT) && !app_ai_export_ready(&app));
    CHECK(app.ai.worker->context.count == 1 && app.ai.worker->context.targets[0].sheet == 0);
    app.selected_sheet = 1;

    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.dialog == APP_DIALOG_NONE && !app.ai.preview && !app.ai.candidate);
    CHECK(app.selected_sheet == 1 && app.merged_sheets[1].cells[3].sum == 300);
    CHECK(!app_ai_can_undo(&app));

    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_SUM && app.merged_sheets[0].cells[3].sum == 30);
    CHECK(app_ai_export_ready(&app));
    app.selected_sheet = 0; app.has_selection = 1; app.selected_row = 1; app.selected_column = 1;
    CHECK(app_ai_can_undo(&app));
    CHECK(app.ai.undo[0].has_result && app.ai.undo[0].changed == 1);
    app_ai_identify_current(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app_ai_can_undo(&app)); /* Same answer keeps the preceding undo. */
    CHECK(app.ai.undo[0].has_result && app.ai.undo[0].changed == 0);
    fake_failure = 1;
    app_ai_identify_current(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_RETRY && app_ai_can_undo(&app));
    app_ai_undo_current(&app);
    CHECK(!app_ai_can_undo(&app) && app.merged_sheets[0].cells[3].kind == XLS_CELL_LABEL);
    CHECK(!app.ai.undo[0].has_result);
    CHECK(app.merged_sheets[0].cells[3].is_manual && app.merged_sheets[1].cells[3].sum == 300);
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_RETRY);
    fake_failure = 401;
    app_ai_identify_current(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_SETTINGS && strstr(app.ai.message, "认证失败"));
    app_ai_identify_current(&app);
    CHECK(app.dialog == APP_DIALOG_AI && !app.ai.worker && strstr(app.ai.service_message, "认证失败"));
    app_ai_save_settings(&app);
    app_close_dialog(&app);
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_RUN);
    fake_failure = 0;
    app_ai_identify_current(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app_ai_can_undo(&app));
    app_set_selected_kind(&app, XLS_CELL_AVERAGE);
    CHECK(!app_ai_can_undo(&app));
    CHECK(app.merged_sheets[0].cells[3].sum == 15);
    app_ai_accept(&app);
    CHECK(app_recompute(&app));
    CHECK(app.ai.recipe_hit && app.merged_sheets[0].cells[3].sum == 15);
    fake_pending = 1; app_ai_identify_current(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.dialog == APP_DIALOG_NONE && app_ai_pending(&app) == 1);
    CHECK(app_ai_can_undo(&app));
    CHECK(!app_ai_export_ready(&app) && app.dialog == APP_DIALOG_NONE);
    app.merged_sheets[1].cells[3].requires_review = 1;
    app_ai_next_pending_current(&app);
    CHECK(app.selected_sheet == 0 && app.selected_row == 1 && app.selected_column == 1);
    app_ai_next_pending_current(&app);
    CHECK(app.selected_sheet == 0); /* Wrap within this sheet, even if others need review. */
    app.merged_sheets[1].cells[3].requires_review = 0;
    app.selected_sheet = 0; app.has_selection = 1; app.selected_row = 1; app.selected_column = 1;
    app_set_selected_kind(&app, XLS_CELL_LABEL);
    CHECK(app_ai_export_ready(&app));
    fake_pending = 0; fake_failure = 1;
    app_ai_identify_current(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.dialog == APP_DIALOG_NONE && app.merged_sheets[0].cells[3].kind == XLS_CELL_LABEL);
    CHECK(strstr(app.status, "连接失败"));
    fake_failure = 0;
    app_ai_identify_current(&app);
    app_ai_invalidate(&app, 0);
    CHECK(app_ai_panel_control(&app) == AI_CONTROL_CANCELLING);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.dialog == APP_DIALOG_NONE && app.merged_sheets[0].cells[3].kind == XLS_CELL_LABEL);
    CHECK(strstr(app.ai.message, "已取消"));
    app_ai_shutdown(&app); app_clear(&app);
    fake_operation = "average"; fake_pending = 0; xls_ai_test_transport = NULL;
}

static void test_inline_ai_partial_undo(void)
{
    app_state app; fixture(&app);
    CHECK(xls_platform_write_ai_document(1, "[]"));
    xls_error error;
    for(size_t i = 0; i < app.workbook_count; ++i) {
        xls_sheet *sheet = &app.workbooks[i].sheets[0];
        double value = i ? 6 : 2;
        CHECK(xls_sheet_resize(sheet, 3, 2, &error));
        CHECK(xls_cell_set(&sheet->cells[4], "项目支出", NULL, NULL, NULL, 0, &error));
        CHECK(xls_cell_set(&sheet->cells[5], i ? "6" : "2", NULL, &value, NULL, 0, &error));
    }
    CHECK(app_recompute(&app) && app.ai.context.count == 2);
    app.ai.config.enabled = 1;
    app.ai.config.local = 1;
    strcpy(app.ai.config.base_url, "http://127.0.0.1:1/v1");
    strcpy(app.ai.config.api_key, "test-secret");
    app.ai.config.consent = 1;
    xls_ai_consent_scope(&app.ai.config, app.ai.config.consent_scope, sizeof(app.ai.config.consent_scope));
    app.has_selection = 1; app.selected_row = 1; app.selected_column = 1;
    app_set_selected_kind(&app, XLS_CELL_LABEL);
    app.selected_row = 2;
    app_set_selected_kind(&app, XLS_CELL_LABEL);
    xls_ai_test_transport = fake_model; fake_operation = "sum";
    app_ai_identify_current(&app);
    for(int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
    CHECK(app.ai.undo[0].remaining == 2 && app.merged_sheets[0].cells[5].sum == 8);
    app_set_selected_kind(&app, XLS_CELL_AVERAGE);
    CHECK(app_ai_can_undo(&app) && app.ai.undo[0].remaining == 1);
    app_ai_undo_current(&app);
    CHECK(app.merged_sheets[0].cells[5].is_manual && app.merged_sheets[0].cells[5].sum == 4);
    CHECK(app.merged_sheets[0].cells[3].is_manual && app.merged_sheets[0].cells[3].kind == XLS_CELL_LABEL);
    CHECK(app.has_last_override && !app_ai_can_undo(&app));
    app_ai_shutdown(&app); app_clear(&app);
    fake_operation = "average"; xls_ai_test_transport = NULL;
}

static int live_deepseek(void)
{
    CHECK(SDL_Init(SDL_INIT_TIMER | SDL_INIT_EVENTS) == 0);
    CHECK(xls_ai_connection_init());
    app_state app; fixture(&app);
    CHECK(fgets(app.ai.config.api_key, (int)sizeof(app.ai.config.api_key), stdin));
    app.ai.config.api_key[strcspn(app.ai.config.api_key, "\r\n")] = 0;
    app_ai_worker connection = {0}; connection.config = app.ai.config; connection.connection_test = 1;
    app_ai_worker_run(&connection);
    printf("connection_test=%s\n", connection.success ? "passed" : "failed"); fflush(stdout);
    if (!connection.success) { app_ai_shutdown(&app); app_clear(&app); return 2; }
    xls_error error;
    for (size_t i = 0; i < app.workbook_count; ++i) {
        xls_sheet *s = &app.workbooks[i].sheets[0];
        CHECK(xls_sheet_resize(s, 3, 2, &error));
        double value = i ? .9 : .8;
        CHECK(xls_cell_set(&s->cells[4], "算术平均完成率", NULL, NULL, NULL, 0, &error));
        CHECK(xls_cell_set(&s->cells[5], i ? "0.9" : "0.8", NULL, &value, "0.00%", 0, &error));
    }
    CHECK(app_recompute(&app)); app_ai_start(&app);
    app.ai.config.enabled = 1; app.ai.config.consent = 1;
    xls_ai_consent_scope(&app.ai.config, app.ai.config.consent_scope, sizeof(app.ai.config.consent_scope));
    app_ai_start(&app);
    for (int i = 0; i < 6000 && app.ai.worker; ++i) { SDL_Delay(20); app_ai_poll(&app); }
    int passed = 0;
    if (app.ai.candidate && app_ai_preview(&app)) {
        const xls_merged_cell *income = &app.merged_sheets[0].cells[3];
        const xls_merged_cell *rate = &app.merged_sheets[0].cells[5];
        printf("income_operation=%s income=%.8g rate_operation=%s rate=%.8g pending=%zu\n",
            xls_cell_kind_name(income->kind), income->sum, xls_cell_kind_name(rate->kind), rate->sum, app_ai_pending(&app));
        passed = income->kind == XLS_CELL_SUM && income->sum == 30 && rate->kind == XLS_CELL_AVERAGE && fabs(rate->sum - .85) < 1e-12 && !app_ai_pending(&app);
        if (passed) { app.ai.remember = 0; app_ai_accept(&app); passed = app_ai_export_ready(&app); }
    } else puts("inference_response_rejected_or_unavailable");
    printf("assist_end_to_end=%s\n", passed ? "passed" : "failed");
    app_ai_shutdown(&app); app_clear(&app); SDL_Quit(); return passed ? 0 : 3;
}

static void test_key_editor(void)
{
    app_state app = {0};
    xls_ai_config_default(&app.ai.config); app_ai_show(&app);
    app_ai_focus_field(&app, 2);
    SDL_Event event = {0}; event.type = SDL_TEXTINPUT;
    strcpy(event.text.text, "sk-manual-fixture"); CHECK(app_ai_input(&app, &event));
    CHECK(!strcmp(app.ai.edit.api_key, "sk-manual-fixture"));
    char display[512]; app_ai_key_text(&app, display, sizeof(display));
    CHECK(!strcmp(display, "*****************"));
    app.ai.key_visible = 1; app_ai_key_text(&app, display, sizeof(display));
    CHECK(!strcmp(display, app.ai.edit.api_key));
    event.type = SDL_KEYDOWN; event.key.keysym.sym = SDLK_BACKSPACE;
    CHECK(app_ai_input(&app, &event)); CHECK(!strcmp(app.ai.edit.api_key,"sk-manual-fixtur"));
    app_ai_show(&app); CHECK(!app.ai.key_visible);
    xls_ai_secret_clear(&app.ai.edit, sizeof(app.ai.edit)); app_close_dialog(&app);
}

static int key_clipboard_smoke(void)
{
    CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) == 0);
    SDL_Window *window = SDL_CreateWindow("key editor fixture", 0, 0, 400, 200, SDL_WINDOW_HIDDEN);
    CHECK(window); app_state app = {0}; app_ai_show(&app);
    CHECK(SDL_SetClipboardText("sk-paste-fixture-123") == 0);
    app_ai_paste_key(&app);
    CHECK(!strcmp(app.ai.edit.api_key, "sk-paste-fixture-123"));
    CHECK(app.ai.field == 2 && app.ai.key_edited);
    SDL_Event event = {0}; event.type = SDL_TEXTINPUT; strcpy(event.text.text,"z");
    CHECK(app_ai_input(&app, &event)); CHECK(!strcmp(app.ai.edit.api_key,"sk-paste-fixture-123z"));
    event.type = SDL_KEYDOWN; event.key.keysym.sym = SDLK_a; event.key.keysym.mod = KMOD_CTRL;
    CHECK(app_ai_input(&app, &event));
    event.type = SDL_TEXTINPUT; strcpy(event.text.text,"sk-replaced"); CHECK(app_ai_input(&app, &event));
    CHECK(!strcmp(app.ai.edit.api_key,"sk-replaced"));
    char shown[512]; app_ai_key_text(&app, shown, sizeof(shown)); CHECK(!strcmp(shown,"***********"));
    app.ai.key_visible = 1; app_ai_key_text(&app,shown,sizeof(shown)); CHECK(!strcmp(shown,app.ai.edit.api_key));
    xls_ai_secret_clear(shown,sizeof(shown)); xls_ai_secret_clear(&app.ai,sizeof(app.ai));
    app_close_dialog(&app); SDL_DestroyWindow(window); SDL_Quit();
    puts("Key editor: clipboard paste, manual input, replace and reveal passed"); return 0;
}

static int workspace_test_main(int argc, char**argv)
{
    if (argc == 5 && !strcmp(argv[1], "--batch-evidence")) {
        CHECK(SDL_Init(SDL_INIT_TIMER | SDL_INIT_EVENTS) == 0);
        CHECK(xls_ai_connection_init());
        app_state app = {0}; xls_error error;
        xls_ai_config_default(&app.ai.config);
        app.workbook_count = 3;
        app.workbooks = calloc(app.workbook_count, sizeof(*app.workbooks));
        CHECK(app.workbooks);
        for (size_t i = 0; i < app.workbook_count; ++i)
            CHECK(xls_parse_file(argv[i+2], &app.workbooks[i], &error));
        CHECK(app_recompute(&app));
        CHECK(!app.ai.context_error);
        char *request = xls_ai_request_json(&app.ai.context, 0, 1, "fixture", &error);
        CHECK(request && strstr(request, "workbook_structure") && strstr(request, "表1") && strstr(request, "表2"));
        CHECK(strstr(request, "累计") && !strstr(request, "980000") && !strstr(request, "operations-team"));
        free(request);
        const xls_ai_target *target = app_ai_target_at(&app.ai.context, 0, 5, 4);
        CHECK(target && xls_ai_verified_operation(target) == XLS_CELL_SUM);
        char model_reply[512];
        (void)snprintf(model_reply, sizeof(model_reply),
            "{\"schema_version\":1,\"decisions\":[{\"target_id\":\"%s\",\"status\":\"needs_review\","
            "\"operation\":null,\"evidence_ids\":[\"%s\"],\"reason\":\"未判断\"}]}", target->id, target->id);
        xls_ai_decision *decision = NULL;
        CHECK(xls_ai_response_parse(&app.ai.context, (size_t)(target - app.ai.context.targets), 1,
            model_reply, &decision, &error));
        CHECK(decision[0].operation == XLS_CELL_SUM && !decision[0].pending);
        free(decision);

        const xls_merged_cell *result = xls_merged_sheet_cell(&app.merged_sheets[0], 5, 4);
        CHECK(result && result->kind == XLS_CELL_SUM && result->sum == 2480000 && !result->requires_review);
        xls_ai_target ratio = *target;
        ratio.percent = ratio.numeric;
        CHECK(xls_ai_verified_operation(&ratio) == XLS_CELL_LABEL);
        ratio = *target; ratio.invalid = 1;
        CHECK(xls_ai_verified_operation(&ratio) == XLS_CELL_LABEL);
        CHECK(grid_reveal_offset(0, 4, 8, 20) == 0);
        CHECK(grid_reveal_offset(0, 15, 8, 20) == 8);
        CHECK(grid_reveal_offset(12, 15, 8, 20) == 12);
        CHECK(grid_reveal_offset(12, 3, 8, 20) == 1);
        CHECK(grid_column_for_slot(8, 0) == 0 && grid_column_for_slot(8, 1) == 1);
        CHECK(grid_column_for_slot(8, 7) == 15);
        const xls_merged_cell *c7 = xls_merged_sheet_cell(&app.merged_sheets[0], 6, 2);
        CHECK(c7 && c7->kind == XLS_CELL_SUM && c7->sum == 245000);
        app.ai.config.enabled = 1; app.ai.config.local = 1;
        strcpy(app.ai.config.base_url, "http://127.0.0.1:1/v1");
        strcpy(app.ai.config.api_key, "test-secret");
        app.ai.config.consent = 1;
        xls_ai_consent_scope(&app.ai.config, app.ai.config.consent_scope, sizeof(app.ai.config.consent_scope));
        app.has_selection = 1; app.selected_row = 6; app.selected_column = 2;
        app_set_selected_kind(&app, XLS_CELL_LABEL);
        CHECK(c7->is_manual && c7->kind == XLS_CELL_LABEL && !app_ai_can_undo(&app));
        xls_ai_test_transport = fake_model;
        fake_operation = "label";
        for (fake_pending = 0; fake_pending < 2; ++fake_pending) {
            app_ai_identify_current(&app);
            CHECK(app.ai.worker && !app_ai_can_undo(&app));
            for (int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
            CHECK(!app.ai.worker && c7->kind == XLS_CELL_SUM && c7->sum == 245000 && !c7->requires_review);
            CHECK(!c7->is_manual && app_ai_can_undo(&app));
            app_ai_undo_current(&app);
            CHECK(c7->kind == XLS_CELL_LABEL && c7->is_manual && !app_ai_can_undo(&app));
        }
        /* The same recovery must work without the original row or column wording. */
        for (size_t i = 0; i < app.workbook_count; ++i) {
            xls_sheet *sheet = app.workbooks[i].sheets;
            CHECK(xls_cell_set(xls_sheet_cell(sheet, 4, 2), "月度目标", NULL, NULL, NULL, 0, &error));
            CHECK(xls_cell_set(xls_sheet_cell(sheet, 6, 1), "厂区通勤开支", NULL, NULL, NULL, 0, &error));
        }
        CHECK(app_recompute(&app));
        c7 = xls_merged_sheet_cell(&app.merged_sheets[0], 6, 2);
        CHECK(c7 && c7->kind == XLS_CELL_SUM);
        app.has_selection = 1; app.selected_row = 6; app.selected_column = 2;
        app_set_selected_kind(&app, XLS_CELL_LABEL);
        fake_pending = 1;
        app_ai_identify_current(&app);
        for (int i = 0; i < 500 && app.ai.worker; ++i) { SDL_Delay(10); app_ai_poll(&app); }
        CHECK(!app.ai.worker && c7->kind == XLS_CELL_SUM && c7->sum == 245000);
        app_ai_shutdown(&app); app_clear(&app);
        SDL_Quit();
        return 0;
    }
    if (argc == 7 && !strcmp(argv[1], "--operations-regression")) {
        app_state app = {0}; xls_error error;
        xls_ai_config_default(&app.ai.config);
        app.workbook_count = 4; app.workbooks = calloc(4, sizeof(*app.workbooks));
        for(size_t i = 0; i < 4; ++i) CHECK(xls_parse_file(argv[i+2], &app.workbooks[i], &error));
        CHECK(app_recompute(&app));
        CHECK(app.validation.common_sheet_count == 2 && !app.validation.skipped_sheet_count);
        CHECK(app.validation.issue_count == 1 && app.validation.issues[0].workbook_index == 3);
        for(size_t i = 0; i < app.merged_sheet_count; ++i) {
            xls_merged_sheet *sheet = &app.merged_sheets[i];
            CHECK(sheet->source_file_count == (!strcmp(sheet->sheet_name, "经营指标") ? 3u : 4u));
            char title[384]; app_sheet_title(&app, i, title, sizeof(title));
            if(!strcmp(sheet->sheet_name, "经营指标"))CHECK(strstr(title, "3/4"));
        }
        CHECK(xls_export_xlsx_report(app.workbooks[app.validation.template_workbook_index].filepath,
            app.merged_sheets, app.merged_sheet_count, &app.validation, argv[6], NULL, &error));
        app_ai_shutdown(&app); app_clear(&app); return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "--partial-export")) {
        app_state app = {0}; xls_error e;
        xls_ai_config_default(&app.ai.config);
        app.workbooks = calloc(2, sizeof(*app.workbooks)); app.workbook_count = 2;
        CHECK(xls_parse_file(argv[2], &app.workbooks[0], &e));
        CHECK(xls_parse_file(argv[3], &app.workbooks[1], &e));
        CHECK(app_recompute(&app));
        CHECK(app.merged_sheet_count == 4 && app.validation.skipped_sheet_count == 2);
        CHECK(app_ai_export_ready(&app));
        CHECK(xls_export_xlsx_report(app.workbooks[app.validation.template_workbook_index].filepath,
            app.merged_sheets, app.merged_sheet_count, &app.validation, argv[4], NULL, &e));
        app_ai_shutdown(&app); app_clear(&app); return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--key-editor-smoke")) return key_clipboard_smoke();
    if (argc == 2 && !strcmp(argv[1], "--live-deepseek")) return live_deepseek();
    if (argc == 2 && !strcmp(argv[1], "--inline-identify")) {
        CHECK(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS) == 0); CHECK(xls_ai_connection_init());
        test_inline_ai_identification(); test_inline_ai_partial_undo(); SDL_Quit(); return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--manual-review")) {
        CHECK(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS) == 0); CHECK(xls_ai_connection_init());
        test_manual_ai_review(); SDL_Quit(); return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--optional-sheet")) {
        CHECK(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS) == 0); CHECK(xls_ai_connection_init());
        test_optional_current_sheet(); SDL_Quit(); return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--ui-screenshot")) {
        xls_ai_test_transport = fake_model;
        return xlsone_desktop_main(argc - 1, argv + 1);
    }
    if(argc == 2)
    {
        CHECK(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS) == 0);
        CHECK(xls_ai_connection_init());
        int result = mock_roundtrip(argv[1]);
        SDL_Quit();
        return result;
    }
    CHECK(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS) == 0);
    CHECK(xls_ai_connection_init());
    size_t document_size = 2u * 1024u * 1024u;
    char *large_document = malloc(document_size + 1); CHECK(large_document);
    memset(large_document, ' ', document_size); large_document[document_size] = 0;
    CHECK(xls_platform_write_ai_document(1, large_document)); free(large_document);
    char *read_document = NULL; CHECK(xls_platform_read_ai_document(1, &read_document));
    CHECK(strlen(read_document) == document_size); free(read_document);
    CHECK(xls_platform_write_ai_document(1, "[]"));
    xls_ai_test_transport = fake_model;
    CHECK(!mock_roundtrip("http://127.0.0.1:1/v1"));
    CHECK(fake_requests == 10);
    xls_ai_test_transport = NULL;
    CHECK(xls_platform_write_ai_document(1, "[]"));
    test_key_editor();
    app_state empty = {0};
    CHECK(app_action_enabled(&empty, APP_ACTION_AI_SETTINGS));
    app_execute_action(&empty, APP_ACTION_AI_SETTINGS);
    CHECK(empty.dialog == APP_DIALOG_AI);
    app_close_dialog(&empty);
    app_state app;
    fixture(&app);
    CHECK(app.merged_sheets[0].cells[3].sum == 30);
    candidate(&app);
    CHECK(app.merged_sheets[0].cells[3].sum == 30);
    CHECK(app_ai_export_ready(&app));
    CHECK(app_ai_preview(&app));
    CHECK(app.ai.preview);
    CHECK(app.merged_sheets[0].cells[3].sum == 15);
    CHECK(!app_ai_export_ready(&app));
    app_ai_restore(&app);
    CHECK(app.merged_sheets[0].cells[3].sum == 30);
    CHECK(app_ai_preview(&app));
    app.ai.remember = 0;
    app_ai_accept(&app);
    CHECK(app.ai.accepted && !app.ai.preview);
    CHECK(app.merged_sheets[0].cells[3].sum == 15);
    CHECK(app_ai_export_ready(&app));
    // Replacing a template keeps a prior version, restored only through preview.
    CHECK(app_ai_save_recipe(&app));
    xls_error history_error;
    CHECK(xls_merged_cell_set_kind(&app.merged_sheets[0].cells[3], XLS_CELL_SUM, &history_error));
    CHECK(app_ai_save_recipe(&app));
    app_ai_previous_recipe(&app);
    CHECK(app.ai.candidate && app.merged_sheets[0].cells[3].kind == XLS_CELL_SUM);
    CHECK(app_ai_preview(&app));
    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_AVERAGE);
    app_ai_restore(&app);
    app_ai_invalidate(&app, 0);
    // A late worker result must never replace a manual choice.
    app_ai_worker *worker = calloc(1, sizeof(*worker));
    worker->revision = app.ai.revision;
    worker->success = 1;
    worker->decisions = calloc(1, sizeof(*worker->decisions));
    worker->decisions[0].operation = XLS_CELL_LABEL;
    SDL_AtomicSet(&worker->done, 1);
    app.ai.worker = worker;
    app.ai.config.enabled = 1;
    app.selected_sheet = 0;
    app.selected_row = 1;
    app.selected_column = 1;
    app.has_selection = 1;
    app_set_selected_kind(&app, XLS_CELL_SUM);
    CHECK(app.merged_sheets[0].cells[3].is_manual);
    app_ai_poll(&app);
    CHECK(!app.ai.candidate && app.merged_sheets[0].cells[3].kind == XLS_CELL_SUM);
    app.ai.config.enabled = 0;
    // Undo must restore the unresolved status, not invent a manual approval.
    app.merged_sheets[0].cells[3].is_manual = 0;
    candidate(&app);
    app.ai.candidate[0].pending = 1;
    CHECK(app_ai_preview(&app));
    CHECK(app.merged_sheets[0].cells[3].requires_review);
    size_t group_count = 0;
    app_ai_pending_group*groups = app_ai_pending_groups(&app, &group_count);
    CHECK(groups && group_count == 1 && groups[0].count == 1);
    free(groups);
    app_set_selected_kind(&app, XLS_CELL_LABEL);
    CHECK(!app.merged_sheets[0].cells[3].requires_review);
    app_undo_last_override(&app);
    CHECK(app.merged_sheets[0].cells[3].requires_review && !app.merged_sheets[0].cells[3].is_manual);
    app_ai_restore(&app);
    // Whole-file exclusion must retain manual operations, and undo uses both sources.
    app_set_selected_kind(&app, XLS_CELL_AVERAGE);
    app_ai_exclude(&app, "/private/b.xlsx");
    CHECK(app.workbook_count == 1 && app.excluded_count == 1);
    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_AVERAGE);
    CHECK(app.merged_sheets[0].cells[3].sum == 10);
    app_ai_undo_exclusion(&app);
    CHECK(app.workbook_count == 2 && app.excluded_count == 0);
    CHECK(app.merged_sheets[0].cells[3].kind == XLS_CELL_AVERAGE);
    CHECK(app.merged_sheets[0].cells[3].sum == 15);
    // Changing endpoint must clear the previous service key before any save/send.
    app_ai_show(&app);
    strcpy(app.ai.edit.api_key, "old-service-secret");
    app_ai_worker *test_worker = calloc(1, sizeof(*test_worker)); CHECK(test_worker);
    test_worker->revision = app.ai.revision; test_worker->connection_test = 1; test_worker->success = 1;
    SDL_AtomicSet(&test_worker->done, 1); app.ai.worker = test_worker;
    app.ai.field = 0;
    app.ai.replace_text = 1;
    SDL_Event event;
    memset(&event, 0, sizeof(event));
    event.type = SDL_TEXTINPUT;
    strcpy(event.text.text, "https://new.example.com");
    CHECK(app_ai_input(&app, &event));
    CHECK(!app.ai.edit.api_key[0]);
    app_ai_poll(&app); CHECK(!app.ai.worker); CHECK(!strstr(app.ai.message, "连接测试通过"));
    CHECK(!xls_ai_consent_valid(&app.ai.edit));
    // One incompatible sheet must not block correct sheets or their AI context.
    app.has_selection = 1; app.selected_sheet = 0; app.selected_row = 1; app.selected_column = 1;
    app_set_selected_kind(&app, XLS_CELL_SUM);
    xls_workbook*b = &app.workbooks[0];
    b->sheets = realloc(b->sheets, 2*sizeof(*b->sheets));
    memset(&b->sheets[1], 0, sizeof(*b->sheets));
    b->sheet_count = 2;
    xls_error e;
    CHECK(xls_sheet_init(&b->sheets[1], "Extra", 2, 2, &e));
    CHECK(app_recompute(&app));
    CHECK(!app.ai.context_error && app.ai.context.count == 1);
    CHECK(app.validation.skipped_sheet_count == 1);
    CHECK(app.merged_sheet_count == 2 && !app.merged_sheets[1].row_count && app.merged_sheets[0].cells[3].sum == 30);
    app.ai.config.enabled = 0;
    CHECK(app_ai_export_ready(&app));
    // Inserting a blank column in one sheet leaves the other sheet usable.
    xls_workbook *other = &app.workbooks[1];
    other->sheets = realloc(other->sheets, 2*sizeof(*other->sheets));
    memset(&other->sheets[1], 0, sizeof(*other->sheets)); other->sheet_count = 2;
    CHECK(xls_sheet_init(&other->sheets[1], "Extra", 2, 3, &e));
    double value = 100;
    CHECK(xls_cell_set(xls_sheet_cell(&b->sheets[1], 1, 1), "100", NULL, &value, NULL, 0, &e));
    CHECK(xls_cell_set(xls_sheet_cell(&other->sheets[1], 1, 2), "100", NULL, &value, NULL, 0, &e));
    CHECK(app_recompute(&app));
    CHECK(app.validation.skipped_sheet_count == 1 && app.validation.issue_count == 2);
    CHECK(app.validation.issues[0].code == XLS_ISSUE_LAYOUT_MISMATCH);
    CHECK(!app.ai.context_error && app_ai_export_ready(&app));
    // Saving the model service must not discard a draft or start identification.
    candidate(&app);
    app_ai_show(&app);
    app.ai.edit.enabled = 1; app.ai.edit.local = 1;
    strcpy(app.ai.edit.base_url, "http://127.0.0.1:1/v1");
    app.ai.edit.api_key[0] = 0;
    app.ai.edit.consent = 1;
    xls_ai_consent_scope(&app.ai.edit, app.ai.edit.consent_scope, sizeof(app.ai.edit.consent_scope));
    app_ai_save_settings(&app);
    CHECK(app.ai.candidate && !app.ai.worker);
    CHECK(app.merged_sheets[0].cells[3].sum == 30);
    app.ai.config.enabled = 0;
    app_ai_shutdown(&app);
    app_clear(&app);
    SDL_Quit();
    puts("AI desktop state contracts passed");
    return 0;
}

#if defined(_WIN32)
#include <windows.h>
int wmain(int argc, wchar_t **wide_argv)
{
    char **argv = calloc((size_t)argc+1, sizeof(*argv));
    CHECK(argv);
    for(int i = 0; i < argc; ++i) {
        int size = WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, NULL, 0, NULL, NULL);
        CHECK(size > 0);
        argv[i] = malloc((size_t)size); CHECK(argv[i]);
        CHECK(WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, argv[i], size, NULL, NULL) == size);
    }
    int result = workspace_test_main(argc, argv);
    for(int i = 0; i < argc; ++i)free(argv[i]);
    free(argv);
    return result;
}
#else
int main(int argc, char **argv) { return workspace_test_main(argc, argv); }
#endif
