#include "ai_assist.h"
#include "../src/field_rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"%d: %s\n",__LINE__,#x);return 1;} }while(0)
static void put(xls_sheet *s, size_t r, size_t c, const char*t, const double*n)
{
    xls_error e;
    if(!xls_cell_set(xls_sheet_cell(s, r, c), t, NULL, n, NULL, 0, &e))abort();
}

static int structure_regressions(void)
{
    xls_error e;
    xls_workbook b[2] =
    {
        {
            0
        }
    };
    xls_sheet sheet[2] =
    {
        {
            0
        }
    };
    xls_merged_sheet m =
    {
        0
    };
    xls_ai_context a =
    {
        0
    },
    next =
    {
        0
    };
    double period = 2026,
    number = 100;
    for(size_t i = 0; i<2; i++)
    {
        b[i].sheets = &sheet[i];
        b[i].sheet_count = 1;
        CHECK(xls_sheet_init(&sheet[i], "Report", 3, 2, &e));
        put(&sheet[i], 0, 0, "年度", NULL);
        put(&sheet[i], 0, 1, "2026", &period);
        put(&sheet[i], 1, 0, "姓名", NULL);
        put(&sheet[i], 1, 1, "张三", NULL);
        put(&sheet[i], 2, 0, "收入", NULL);
        CHECK(xls_cell_set(xls_sheet_cell(&sheet[i], 2, 1), "100", NULL, &number, "0.00", 0, &e));
    }
    CHECK(xls_merge_sheet(b, 2, "Report", &m, &e));
    CHECK(xls_ai_context_build(&m, 1, &a, &e));
    char*body = xls_ai_request_json(&a, 0, a.count, "mock", &e);
    CHECK(body && !strstr(body, "张三"));
    free(body);
    xls_merged_sheet_free(&m);
    period = 2025;
    put(&sheet[1], 0, 1, "2025", &period);
    CHECK(xls_merge_sheet(b, 2, "Report", &m, &e));
    CHECK(!xls_ai_context_build(&m, 1, &next, &e));
    xls_merged_sheet_free(&m);
    period = 2026;
    put(&sheet[1], 0, 1, "2026", &period);
    CHECK(xls_cell_set(xls_sheet_cell(&sheet[1], 2, 1), "100", NULL, &number, "0%", 0, &e));
    CHECK(xls_merge_sheet(b, 2, "Report", &m, &e));
    CHECK(m.cells[5].requires_review);
    CHECK(xls_ai_context_build(&m, 1, &next, &e));
    xls_ai_context_free(&next);
    xls_merged_sheet_free(&m);
    // New consistent period can reuse structural identity, changed static label cannot.
    for(size_t i = 0; i<2; i++)
    {
        period = 2027;
        put(&sheet[i], 0, 1, "2027", &period);
        CHECK(xls_cell_set(xls_sheet_cell(&sheet[i], 2, 1), "100", NULL, &number, "0.00", 0, &e));
    }
    CHECK(xls_merge_sheet(b, 2, "Report", &m, &e));
    CHECK(xls_ai_context_build(&m, 1, &next, &e));
    CHECK(!strcmp(a.descriptor, next.descriptor));
    xls_ai_context_free(&next);
    xls_merged_sheet_free(&m);
    put(&sheet[1], 0, 0, "月份", NULL);
    CHECK(xls_merge_sheet(b, 2, "Report", &m, &e));
    CHECK(!xls_ai_context_build(&m, 1, &next, &e));
    xls_ai_context_free(&a);
    xls_ai_context_free(&next);
    xls_merged_sheet_free(&m);
    for(size_t i = 0; i<2; i++)xls_sheet_free(&sheet[i]);
    return 0;
}

static int header_and_period_regressions(void)
{
    xls_error e; xls_workbook b[2] = {{0}}; xls_sheet sheets[2] = {{0}};
    xls_merged_sheet merged = {0}; xls_ai_context context = {0};
    for (size_t i = 0; i < 2; ++i) {
        b[i].sheets = &sheets[i]; b[i].sheet_count = 1;
        CHECK(xls_sheet_init(&sheets[i], "Report", 2, 2, &e));
        put(&sheets[i], 0, 0, "项目", NULL);
        put(&sheets[i], 0, 1, i ? "万元" : "元", NULL);
        put(&sheets[i], 1, 0, "收入", NULL);
        double value = i ? 200 : 100;
        put(&sheets[i], 1, 1, i ? "200" : "100", &value);
    }
    CHECK(xls_merge_sheet(b, 2, "Report", &merged, &e));
    CHECK(!xls_ai_context_build(&merged, 1, &context, &e));
    xls_merged_sheet_free(&merged);
    put(&sheets[0], 0, 1, "万元", NULL);
    for (size_t i = 0; i < 2; ++i) put(&sheets[i], 1, 0, "年度收入", NULL);
    CHECK(xls_merge_sheet(b, 2, "Report", &merged, &e));
    CHECK(xls_ai_context_build(&merged, 1, &context, &e));
    CHECK(context.count == 1);
    xls_ai_context_free(&context); xls_merged_sheet_free(&merged);
    /* Different text labels remain valid data when a column is explicitly units. */
    for(size_t i = 0; i < 2; ++i) {
        put(&sheets[i], 0, 0, "单位名称", NULL);
        put(&sheets[i], 1, 0, i ? "乙单位" : "甲单位", NULL);
    }
    CHECK(xls_merge_sheet(b, 2, "Report", &merged, &e));
    CHECK(xls_ai_context_build(&merged, 1, &context, &e));
    xls_ai_context_free(&context); xls_merged_sheet_free(&merged);
    for (size_t i = 0; i < 2; ++i) xls_sheet_free(&sheets[i]);
    return 0;
}

static int large_recipe_regression(void)
{
    xls_error e; xls_sheet sheet = {0}; xls_workbook book = {0};
    xls_merged_sheet merged = {0}; xls_ai_context context = {0};
    CHECK(xls_sheet_init(&sheet, "Large", 300, 300, &e));
    book.sheets = &sheet; book.sheet_count = 1;
    double value = 10; put(&sheet, 0, 0, "项目", NULL);
    put(&sheet, 299, 298, "收入", NULL); put(&sheet, 299, 299, "10", &value);
    CHECK(xls_merge_sheet(&book, 1, "Large", &merged, &e));
    CHECK(xls_ai_context_build(&merged, 1, &context, &e)); CHECK(context.count == 1);
    char *recipe = xls_ai_recipe_encode(&context, &merged, 1, &e);
    CHECK(recipe); CHECK(strlen(recipe) > 4u * 1024u * 1024u);
    CHECK(xls_ai_recipe_apply(recipe, &context, &merged, 1, &e));
    free(recipe); xls_ai_context_free(&context); xls_merged_sheet_free(&merged); xls_sheet_free(&sheet);
    return 0;
}

static int target_limit_regression(void)
{
    xls_error error;
    xls_ai_context context = {0};
    xls_merged_sheet sheet = {.sheet_name = "Large", .row_count = 150, .column_count = 150};
    size_t cells = sheet.row_count * sheet.column_count;
    sheet.cells = calloc(cells, sizeof(*sheet.cells));
    CHECK(sheet.cells);
    xls_source_entry sources[2] = {
        {.has_numeric_value = 1, .numeric_value = 1, .value = "1"},
        {.has_numeric_value = 1, .numeric_value = 2, .value = "2"}
    };
    for(size_t i = 0; i < cells; ++i) {
        sheet.cells[i].source_count = 2;
        sheet.cells[i].sources = sources;
    }
    CHECK(!xls_ai_context_build(&sheet, 1, &context, &error));
    CHECK(error.code == XLS_ERROR_UNSUPPORTED && context.count == 0);
    xls_source_entry period[2] = {{.value = "年度"}, {.value = "年度"}};
    sheet.cells[cells - 2].sources = period;
    CHECK(!xls_ai_context_build(&sheet, 1, &context, &error));
    CHECK(error.code != XLS_ERROR_UNSUPPORTED && strstr(error.message, "期间不一致"));
    free(sheet.cells);
    return 0;
}

static int fixed_payload_regression(void)
{
    const size_t sizes[] = {10, 100, 100000};
    xls_sheet sheet = {0}, changed = {0};
    xls_error error;
    char *first_body = NULL, *recipe = NULL, *legacy_key = NULL;
    CHECK(xls_sheet_init(&sheet, "经营指标", 2, 2, &error));
    CHECK(xls_sheet_init(&changed, "经营指标", 2, 2, &error));
    for (size_t i = 0; i < 2; ++i) {
        xls_sheet *fixture = i ? &changed : &sheet;
        put(fixture, 0, 0, "指标名称", NULL);
        put(fixture, 0, 1, "累计完成", NULL);
        put(fixture, 1, 0, "合同回款", NULL);
    }
    double value = 98319.5, fraction = 0.89;
    CHECK(xls_cell_set(&sheet.cells[3], "98319.50", NULL, &value, "0.00", 0, &error));
    CHECK(xls_cell_set(&changed.cells[3], "89%", NULL, &fraction, "0%", 0, &error));
    for (size_t sample = 0; sample < sizeof(sizes) / sizeof(*sizes); ++sample) {
        size_t count = sizes[sample];
        xls_workbook *books = calloc(count, sizeof(*books));
        xls_merged_sheet merged = {0};
        xls_ai_context context = {0}, selected = {0};
        CHECK(books);
        for (size_t i = 0; i < count; ++i) {
            books[i].sheets = sample == 2 && i == count - 1 ? &changed : &sheet;
            books[i].sheet_count = 1;
        }
        CHECK(xls_merge_sheet(books, count, "经营指标", &merged, &error));
        CHECK(xls_ai_context_build(&merged, 1, &context, &error));
        CHECK(xls_ai_context_for_sheet(&context, 0, &selected, &error) && selected.count == 1);
        char *body = xls_ai_request_json(&selected, 0, selected.count, "fixture", &error);
        CHECK(body && strstr(body, "累计") && strstr(body, "回款") && strstr(body, "指标"));
        CHECK(!strstr(body, "98319") && !strstr(body, "numeric_count") && !strstr(body, "invalid_count"));
        if (sample == 0) {
            first_body = body;
            const char *key = xls_ai_context_key(&context);
            legacy_key = malloc(strlen(key) + 1);
            CHECK(legacy_key);
            memcpy(legacy_key, key, strlen(key) + 1);
            recipe = xls_ai_recipe_encode(&context, &merged, 1, &error);
            CHECK(recipe);
        } else {
            CHECK(!strcmp(body, first_body));
            CHECK(xls_ai_context_matches(&context, legacy_key));
            free(body);
            CHECK(xls_ai_recipe_apply(recipe, &context, &merged, 1, &error));
            if (sample == 2) {
                CHECK(merged.cells[3].requires_review && merged.cells[3].sum == 0.0);
                const char *reply = "{\"schema_version\":1,\"decisions\":[{"
                    "\"target_id\":\"s0r1c1\",\"status\":\"suggested\",\"operation\":\"sum\","
                    "\"evidence_ids\":[\"s0r1c1\"],\"reason\":\"累计\"}]}";
                xls_ai_decision *decision = NULL;
                CHECK(xls_ai_response_parse(&selected, 0, 1, reply, &decision, &error) && decision[0].pending);
                free(decision);
                CHECK(xls_merged_cell_restore_automatic(&merged.cells[3], &error) && merged.cells[3].requires_review);
            } else {
                CHECK(merged.cells[3].sum == 9831950.0 && !merged.cells[3].requires_review);
            }
        }
        xls_ai_context_free(&selected);
        xls_ai_context_free(&context);
        xls_merged_sheet_free(&merged);
        free(books);
    }
    /* A wholly blank measure remains a declared template field. */
    put(&sheet, 1, 1, "", NULL);
    xls_workbook empty_book = {.sheets = &sheet, .sheet_count = 1};
    xls_ai_context context = {0}, selected = {0};
    xls_merged_sheet merged = {0};
    CHECK(xls_merge_sheet(&empty_book, 1, "经营指标", &merged, &error));
    CHECK(xls_ai_context_build(&merged, 1, &context, &error) && xls_ai_context_matches(&context, legacy_key));
    CHECK(xls_ai_context_for_sheet(&context, 0, &selected, &error) && selected.count == 1);
    char *body = xls_ai_request_json(&selected, 0, 1, "fixture", &error);
    CHECK(body && !strcmp(body, first_body));
    CHECK(xls_ai_recipe_apply(recipe, &context, &merged, 1, &error));
    CHECK(!merged.cells[3].valid_numeric_count && !merged.cells[3].requires_review);
    free(body); free(first_body); free(legacy_key); free(recipe);
    xls_ai_context_free(&context); xls_ai_context_free(&selected);
    xls_merged_sheet_free(&merged);
    xls_sheet_free(&sheet); xls_sheet_free(&changed);
    return 0;
}

static int hierarchical_header_regression(void)
{
    xls_sheet sheet = {0};
    xls_merged_sheet merged = {0};
    xls_ai_context context = {0};
    xls_error error;
    CHECK(xls_sheet_init(&sheet, "经营指标", 3, 5, &error));
    sheet.merged_ranges = malloc(sizeof(*sheet.merged_ranges));
    CHECK(sheet.merged_ranges);
    sheet.merged_ranges[0] = (xls_cell_range){0, 2, 0, 3};
    sheet.merged_range_count = 1;
    put(&sheet, 0, 2, "累计完成", NULL);
    put(&sheet, 1, 0, "项目", NULL);
    put(&sheet, 1, 1, "指标名称", NULL);
    put(&sheet, 1, 2, "本月", NULL);
    put(&sheet, 1, 3, "本期", NULL);
    put(&sheet, 1, 4, "单位", NULL);
    put(&sheet, 2, 0, "业务收入", NULL);
    put(&sheet, 2, 1, "合同回款", NULL);
    double amount = 100.0;
    put(&sheet, 2, 3, "100", &amount);
    put(&sheet, 2, 4, "元", NULL);
    xls_workbook book = {.sheets = &sheet, .sheet_count = 1};
    CHECK(xls_merge_sheet(&book, 1, "经营指标", &merged, &error));
    CHECK(xls_ai_context_build(&merged, 1, &context, &error));
    const xls_ai_target *target = NULL;
    for (size_t i = 0; i < context.count; ++i)
        if (context.targets[i].row == 2 && context.targets[i].column == 3) target = &context.targets[i];
    CHECK(target && strstr(target->row_group, "收入") && strstr(target->row_label, "回款"));
    CHECK(strstr(target->column_group, "累计") && !strcmp(target->unit, "元"));
    CHECK(xls_ai_verified_operation(target) == XLS_CELL_SUM);
    xls_ai_context_free(&context); xls_merged_sheet_free(&merged); xls_sheet_free(&sheet);
    return 0;
}

int main(void)
{
    CHECK(!fixed_payload_regression());
    CHECK(!hierarchical_header_regression());
    CHECK(!structure_regressions());
    CHECK(!header_and_period_regressions());
    CHECK(!large_recipe_regression());
    CHECK(!target_limit_regression());
    xls_error e;
    xls_workbook b =
    {
        0
    };
    xls_sheet sheet =
    {
        0
    };
    xls_merged_sheet m =
    {
        0
    };
    xls_ai_context a =
    {
        0
    },
    next =
    {
        0
    };
    CHECK(xls_sheet_init(&sheet, "Report", 2, 2, &e));
    b.sheets = &sheet;
    b.sheet_count = 1;
    b.filename = "secret.xlsx";
    b.filepath = "/secret/person.xlsx";
    put(&sheet, 0, 0, "项目", NULL);
    put(&sheet, 0, 1, "万元", NULL);
    put(&sheet, 1, 0, "收入", NULL);
    double n = 10;
    put(&sheet, 1, 1, "10", &n);
    CHECK(xls_merge_sheet(&b, 1, "Report", &m, &e));
    CHECK(xls_ai_context_build(&m, 1, &a, &e));
    CHECK(a.count == 1);
    char *body = xls_ai_request_json(&a, 0, a.count, "mock", &e);
    CHECK(body);
    CHECK(!strstr(body, "secret"));
    CHECK(!strstr(body, "/secret"));
    CHECK(!strstr(body, "baseline"));
    free(body);
    xls_ai_decision *d = NULL;
    const char *ok = "{\"schema_version\":1,\"decisions\":[{\"target_id\":\"s0r1c1\",\"status\":\"suggested\",\"operation\":\"average\",\"evidence_ids\":[\"s0r1c1\"],\"reason\":\"平均\"}]}";
    CHECK(xls_ai_response_parse(&a, 0, a.count, ok, &d, &e));
    CHECK(d[0].operation == XLS_CELL_AVERAGE);
    free(d);
    xls_ai_target original_target = a.targets[0];
    a.targets[0].percent = a.targets[0].numeric;
    a.targets[0].template_percent = 1;
    a.targets[0].field_flags = XLS_FIELD_RATIO;
    strcpy(a.targets[0].row_label, "完成率");
    a.targets[0].column_label[0] = 0;
    CHECK(xls_ai_response_parse(&a, 0, 1, ok, &d, &e));
    CHECK(d[0].pending); free(d);
    strcpy(a.targets[0].row_label, "算术平均完成率");
    a.targets[0].field_flags |= XLS_FIELD_MEAN;
    CHECK(xls_ai_response_parse(&a, 0, 1, ok, &d, &e));
    CHECK(!d[0].pending); free(d);
    a.targets[0].local_operation = XLS_CELL_AVERAGE;
    a.targets[0].baseline = XLS_CELL_LABEL;
    const char *label = "{\"schema_version\":1,\"decisions\":[{\"target_id\":\"s0r1c1\",\"status\":\"suggested\","
        "\"operation\":\"label\",\"evidence_ids\":[\"s0r1c1\"],\"reason\":\"标签\"}]}";
    CHECK(xls_ai_response_parse(&a, 0, 1, label, &d, &e));
    CHECK(d[0].operation == XLS_CELL_AVERAGE && !d[0].pending);
    free(d);
    strcpy(a.targets[0].row_label, "加权平均完成率");
    a.targets[0].field_flags |= XLS_FIELD_WEIGHTED;
    CHECK(xls_ai_response_parse(&a, 0, 1, ok, &d, &e));
    CHECK(d[0].pending); free(d);
    a.targets[0] = original_target;
    const char *bad[] =
    {
        "{}",
        "{\"schema_version\":1,\"decisions\":[]}",
        "{\"schema_version\":1,\"decisions\":[],\"user_confirmed\":true}",
        "{\"schema_version\":1,\"decisions\":[{\"target_id\":\"s0r1c1\",\"status\":\"suggested\",\"operation\":\"average\",\"evidence_ids\":[\"invented\"],\"reason\":\"x\"}]}"
    };
    for(size_t i = 0; i<sizeof(bad)/sizeof(bad[0]); i++)CHECK(!xls_ai_response_parse(&a, 0, a.count, bad[i], &d, &e));
    const char *pending = "{\"schema_version\":1,\"decisions\":[{\"target_id\":\"s0r1c1\",\"status\":\"needs_review\",\"operation\":null,\"evidence_ids\":[\"s0r1c1\"],\"reason\":\"未知\"}]}";
    a.targets[0].field_flags &= ~(unsigned int)(XLS_FIELD_ADDITIVE_UNIT | XLS_FIELD_AMOUNT_HEADING);
    CHECK(xls_ai_response_parse(&a, 0, 1, pending, &d, &e));
    CHECK(d[0].pending);
    free(d);
    a.targets[0] = original_target;
    CHECK(xls_merged_cell_set_kind(xls_merged_sheet_cell_mutable(&m, 1, 1), XLS_CELL_AVERAGE, &e));
    char *recipe = xls_ai_recipe_encode(&a, &m, 1, &e);
    CHECK(recipe);
    CHECK(!strstr(recipe, "api_key"));
    xls_merged_sheet_free(&m);
    n = 20;
    put(&sheet, 1, 1, "20", &n);
    CHECK(xls_merge_sheet(&b, 1, "Report", &m, &e));
    CHECK(xls_ai_context_build(&m, 1, &next, &e));
    CHECK(!strcmp(a.descriptor, next.descriptor));
    CHECK(xls_ai_recipe_apply(recipe, &next, &m, 1, &e));
    CHECK(m.cells[3].kind == XLS_CELL_AVERAGE);
    CHECK(m.cells[3].sum == 20);
    xls_ai_context_free(&next);
    put(&sheet, 0, 1, "元", NULL);
    xls_merged_sheet_free(&m);
    CHECK(xls_merge_sheet(&b, 1, "Report", &m, &e));
    CHECK(xls_ai_context_build(&m, 1, &next, &e));
    CHECK(strcmp(a.descriptor, next.descriptor));
    CHECK(!xls_ai_recipe_apply(recipe, &next, &m, 1, &e));
    xls_ai_config cfg;
    xls_ai_config_default(&cfg);
    char *prepared = xls_ai_service_options(&cfg, "{\"model\":\"deepseek-flash\"}", &e);
    CHECK(prepared && strstr(prepared, "disabled")); free(prepared);
    xls_ai_config local_config = cfg; strcpy(local_config.base_url, "http://127.0.0.1:1/v1");
    prepared = xls_ai_service_options(&local_config, "{\"model\":\"local\"}", &e);
    CHECK(prepared && !strstr(prepared, "thinking")); free(prepared);
    CHECK(!cfg.enabled);
    cfg.enabled = 1;
    CHECK(!xls_ai_config_validate(&cfg, &e));
    strcpy(cfg.api_key, "test-secret");
    CHECK(xls_ai_config_validate(&cfg, &e));
    char *settings = xls_ai_config_encode(&cfg);
    CHECK(settings && !strstr(settings, "test-secret"));
    free(settings);
    strcpy(cfg.base_url, "http://example.com");
    CHECK(!xls_ai_config_validate(&cfg, &e));
    cfg.local = 1;
    strcpy(cfg.base_url, "http://127.0.0.1:8999/v1");
    cfg.api_key[0] = 0;
    CHECK(xls_ai_config_validate(&cfg, &e));
    strcpy(cfg.base_url, "http://127.0.0.1@evil.com");
    CHECK(!xls_ai_config_validate(&cfg, &e));
    cfg.consent = 1;
    xls_ai_consent_scope(&cfg, cfg.consent_scope, sizeof(cfg.consent_scope));
    strcpy(cfg.model, "different-model");
    CHECK(xls_ai_consent_valid(&cfg));
    cfg.consent = 0;
    settings = xls_ai_config_encode(&cfg);
    xls_ai_config decoded;
    CHECK(xls_ai_config_decode(settings, &decoded));
    CHECK(!decoded.consent && !decoded.api_key[0]);
    free(settings);
    xls_ai_revision r =
    {
        1,
        2,
        3,
        4
    };
    CHECK(xls_ai_revision_equal(r, r));
    xls_ai_revision newer = r;
    newer.draft++;
    CHECK(!xls_ai_revision_equal(r, newer));
    xls_merged_sheet_free(&m); xls_ai_context_free(&next);
    put(&sheet, 1, 0, "算术平均完成率", NULL);
    CHECK(xls_merge_sheet(&b, 1, "Report", &m, &e));
    CHECK(xls_ai_context_build(&m, 1, &next, &e));
    body = xls_ai_request_json(&next, 0, next.count, "mock", &e);
    CHECK(body && strstr(body, "算术平均")); free(body);
    free(recipe);
    xls_ai_context_free(&a);
    xls_ai_context_free(&next);
    xls_merged_sheet_free(&m);
    xls_sheet_free(&sheet);
    puts("AI protocol/recipe contracts passed");
    return 0;
}
