#include "xlsone/xlsone.h"
#include "../src/rules.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); ++failures; } } while (0)
static char *duptext(const char *s)
{
    size_t n = strlen(s)+1;
    char *p = malloc(n);
    if(p)memcpy(p, s, n);
    return p;
}

static void aggregation(const char *label, const double *values, const char *const *texts, const unsigned *flags, size_t count, xls_cell_kind kind, double expected, size_t valid, int review, const char *display)
{
    xls_workbook *books = calloc(count, sizeof(*books));
    xls_merged_sheet result =
    {
        0
    };
    xls_error e;
    for(size_t i = 0; i<count; i++)
    {
        books[i].filename = duptext("fixture.xlsx");
        books[i].filepath = duptext("fixture.xlsx");
        books[i].sheet_count = 1;
        books[i].sheets = calloc(1, sizeof(xls_sheet));
        CHECK(xls_sheet_init(books[i].sheets, "Report", 2, 2, &e));
        CHECK(xls_cell_set(xls_sheet_cell(books[i].sheets, 0, 0), "项目", NULL, NULL, NULL, 0, &e));
        CHECK(xls_cell_set(xls_sheet_cell(books[i].sheets, 0, 1), "本期", NULL, NULL, NULL, 0, &e));
        CHECK(xls_cell_set(xls_sheet_cell(books[i].sheets, 1, 0), label, NULL, NULL, NULL, 0, &e));
        const double *number = values && texts[i][0] && (texts[i][0] >= '0' && texts[i][0] <= '9') && !(flags && flags[i]) ? &values[i] : NULL;
        xls_cell *cell = xls_sheet_cell(books[i].sheets, 1, 1);
        CHECK(xls_cell_set(cell, texts[i], NULL, number, kind == XLS_CELL_AVERAGE?"0.00":NULL, 0, &e));
        if(flags)cell->flags|= flags[i];
    }
    CHECK(xls_merge_sheet(books, count, "Report", &result, &e));
    xls_merged_cell *c = xls_merged_sheet_cell_mutable(&result, 1, 1);
    CHECK(c && xls_merged_cell_set_kind(c, kind, &e));
    if(c && (int)c->requires_review != review)fprintf(stderr, "fixture %s %s: pending %u numeric %zu display %s\n", label, texts[0], c->requires_review, c->valid_numeric_count, c->display_value);
    if(c)
    {
        CHECK(c->kind == kind);
        CHECK(c->requires_review == (unsigned)review);
        CHECK(c->valid_numeric_count == valid);
        if(!review && valid) CHECK(fabs(c->sum-expected)<1e-9);
        if(display) CHECK(strcmp(c->display_value, display) == 0);
    }
    if(review) CHECK(!xls_export_csv(&result, "/tmp/xlsone-ai-should-not-export.csv", NULL, &e));
    xls_merged_sheet_free(&result);
    for(size_t i = 0; i<count; i++)xls_workbook_free(&books[i]);
    free(books);
}

static void cumulative_rules(void)
{
    xls_workbook books[3] = {{0}};
    xls_sheet sheets[3] = {{0}};
    xls_error error;
    const char *rows[] = {"合同回款", "完成率", "算术平均完成率", "混合格式", "单位不符", "商品单价", "计量单位变化"};
    const char *units[] = {"元", "%", "%", "%", "元", "元", "元"};
    const char *headers[] = {"指标名称", "累计完成", "单位"};
    for (size_t i = 0; i < 3; ++i) {
        books[i].sheets = &sheets[i];
        books[i].sheet_count = 1;
        CHECK(xls_sheet_init(&sheets[i], "经营指标", 8, 3, &error));
        for (size_t c = 0; c < 3; ++c)
            CHECK(xls_cell_set(xls_sheet_cell(&sheets[i], 0, c), headers[c], NULL, NULL, NULL, 0, &error));
        for (size_t r = 0; r < 7; ++r) {
            double value = r == 0 ? 100.0 : 0.7 + 0.1 * (double)i;
            int percent = (r > 0 && r < 5) && !(r == 3 && i == 2);
            CHECK(xls_cell_set(xls_sheet_cell(&sheets[i], r + 1, 0), rows[r], NULL, NULL, NULL, 0, &error));
            CHECK(xls_cell_set(xls_sheet_cell(&sheets[i], r + 1, 1), "0.8", NULL, &value, percent ? "0%" : "0.00", 0, &error));
            CHECK(xls_cell_set(xls_sheet_cell(&sheets[i], r + 1, 2), (r == 6 && i == 0) ? "其他" : units[r], NULL, NULL, NULL, 0, &error));
        }
    }
    xls_merged_sheet merged = {0};
    CHECK(xls_merge_sheet(books, 3, "经营指标", &merged, &error));
    const xls_merged_cell *amount = xls_merged_sheet_cell(&merged, 1, 1);
    CHECK(amount && amount->kind == XLS_CELL_SUM && amount->sum == 300 && !amount->requires_review);
    const xls_merged_cell *ratio = xls_merged_sheet_cell(&merged, 2, 1);
    CHECK(ratio && ratio->kind != XLS_CELL_SUM && ratio->requires_review);
    const xls_merged_cell *average = xls_merged_sheet_cell(&merged, 3, 1);
    CHECK(average && average->kind == XLS_CELL_AVERAGE && fabs(average->sum - 0.8) < 1e-9 && !average->requires_review);
    xls_merged_cell *mixed = xls_merged_sheet_cell_mutable(&merged, 4, 1);
    CHECK(mixed && mixed->requires_review);
    CHECK(xls_merged_cell_set_kind(mixed, XLS_CELL_AVERAGE, &error) && mixed->requires_review);
    CHECK(xls_merged_sheet_cell(&merged, 5, 1)->requires_review);
    CHECK(xls_merged_sheet_cell(&merged, 6, 1)->requires_review);
    CHECK(xls_merged_sheet_cell(&merged, 7, 1)->requires_review);
    xls_merged_sheet_free(&merged);
    for (size_t i = 0; i < 3; ++i) xls_sheet_free(&sheets[i]);
}

static void regional_rules(int review_amount)
{
    static const struct {
        const char *name, *code, *anchor, *budget, *rate, *average, *caption, *text_amount;
        double result;
    } fixtures[] = {
        {"大陆", "科目编码", "项目", "预算数", "决算数为预算数的％", "算术平均", "单位：亿元", "120", 240},
        {"日本", "団体コード", "区分", "予算現額", "執行率", "単純平均", "（単位　千円・比率　％）", "△1,234", -2468},
        {"English", "Account code", "Line item", "Outturn", "Execution rate", "Arithmetic mean", "[£ million]", "(1,234.50)", -2469},
        {"台灣", "科目代號", "科目", "決算數", "占預算數百分比", "算術平均", "單位：新臺幣千元", "１２０", 240}
    };
    xls_error error;
    for (size_t f = 0; f < sizeof(fixtures) / sizeof(*fixtures); ++f) {
        xls_sheet sheets[2] = {{0}};
        xls_workbook books[2] = {{0}};
        for (size_t i = 0; i < 2; ++i) {
            const char *headers[] = {fixtures[f].code, fixtures[f].anchor, fixtures[f].budget,
                fixtures[f].rate, fixtures[f].average};
            books[i].sheets = &sheets[i]; books[i].sheet_count = 1;
            CHECK(xls_sheet_init(&sheets[i], fixtures[f].name, 3, 5, &error));
            CHECK(xls_cell_set(&sheets[i].cells[2], fixtures[f].caption, NULL, NULL, NULL, 0, &error));
            for (size_t c = 0; c < 5; ++c)
                CHECK(xls_cell_set(&sheets[i].cells[5 + c], headers[c], NULL, NULL, NULL, 0, &error));
            CHECK(xls_cell_set(&sheets[i].cells[10], "003", NULL, NULL, "@", 0, &error));
            CHECK(xls_cell_set(&sheets[i].cells[11], "Fixture X", NULL, NULL, NULL, 0, &error));
            CHECK(xls_cell_set(&sheets[i].cells[12], fixtures[f].text_amount, NULL, NULL, NULL, 0, &error));
            CHECK(xls_cell_set(&sheets[i].cells[13], i ? "101.5" : "85.5", NULL, NULL, NULL, 0, &error));
            double mean = i ? 0.9 : 0.8;
            CHECK(xls_cell_set(&sheets[i].cells[14], i ? "90%" : "80%", NULL, &mean, "0%", 0, &error));
        }
        xls_merged_sheet result = {0};
        CHECK(xls_merge_sheet(books, 2, fixtures[f].name, &result, &error));
        const xls_merged_cell *code = xls_merged_sheet_cell(&result, 2, 0);
        const xls_merged_cell *amount = xls_merged_sheet_cell(&result, 2, 2);
        const xls_merged_cell *ratio = xls_merged_sheet_cell(&result, 2, 3);
        const xls_merged_cell *average = xls_merged_sheet_cell(&result, 2, 4);
        if ((!review_amount && amount && amount->kind != XLS_CELL_SUM)
            || (average && average->kind != XLS_CELL_AVERAGE)) {
            fprintf(stderr, "%s: amount %s, mean %s\n", fixtures[f].name,
                amount ? amount->decision.reason : "missing", average ? average->decision.reason : "missing");
        }
        CHECK(code && code->kind == XLS_CELL_LABEL && !strcmp(code->display_value, "003"));
        if (review_amount) {
            CHECK(amount && amount->requires_review && amount->kind == XLS_CELL_LABEL);
        } else {
            CHECK(amount && amount->kind == XLS_CELL_SUM && !amount->requires_review
                && fabs(amount->sum - fixtures[f].result) < 1e-9);
        }
        CHECK(ratio && ratio->requires_review && ratio->kind != XLS_CELL_SUM);
        CHECK(average && average->kind == XLS_CELL_AVERAGE && !average->requires_review && fabs(average->sum - .85) < 1e-9);
        xls_merged_sheet_free(&result);
        for (size_t i = 0; i < 2; ++i) xls_sheet_free(&sheets[i]);
    }
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--external-rules")) {
        CHECK(!*xls_rules_status());
        regional_rules(1);
        return failures != 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--invalid-rules")) {
        CHECK(*xls_rules_status());
        regional_rules(0);
        return failures != 0;
    }
    regional_rules(0);
    cumulative_rules();
    const double v[] =
    {
        0,
        10,
        20
    };
    const char *t[] =
    {
        "0",
        "10",
        "20"
    };
    aggregation("完成率", v, t, NULL, 3, XLS_CELL_AVERAGE, 10, 3, 0, "10.00");
    const char *b[] =
    {
        "",
        "10",
        "20"
    };
    aggregation("数量", v, b, NULL, 3, XLS_CELL_AVERAGE, 15, 2, 0, "15.00");
    const char *z[] =
    {
        "",
        "",
        ""
    };
    aggregation("数量", v, z, NULL, 3, XLS_CELL_AVERAGE, 0, 0, 0, "");
    const char *bad[] =
    {
        "缺报",
        "10",
        "20"
    };
    aggregation("数量", v, bad, NULL, 3, XLS_CELL_AVERAGE, 0, 2, 1, "待确认");
    const unsigned f[] =
    {
        XLS_CELL_HAS_FORMULA,
        0,
        0
    };
    aggregation("金额", v, b, f, 3, XLS_CELL_AVERAGE, 0, 2, 1, "待确认");
    aggregation("金额", v, b, f, 3, XLS_CELL_SUM, 0, 2, 1, "待确认");
    const double a[] =
    {
        1200,
        1200
    };
    const char *at[] =
    {
        "1200",
        "1200"
    };
    aggregation("合同回款", a, at, NULL, 2, XLS_CELL_SUM, 2400, 2, 0, "2400");
    const char *labels[] =
    {
        "台州市财政局",
        "台州市教育局"
    };
    aggregation("单位", NULL, labels, NULL, 2, XLS_CELL_LABEL, 0, 0, 0, "台州市___");
    const char *codes[] =
    {
        "100001",
        "100002"
    };
    aggregation("编码", NULL, codes, NULL, 2, XLS_CELL_LABEL, 0, 0, 0, "10000_");
    if(failures)return EXIT_FAILURE;
    puts("AI aggregation contracts passed");
    return 0;
}
