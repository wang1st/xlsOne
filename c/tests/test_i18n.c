#include "i18n.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "%s:%d: check failed: %s\n", \
                __FILE__, __LINE__, #condition); \
            ++failures; \
        } \
    } while (0)

static void test_language_codes(void)
{
    xls_ui_language language = XLS_UI_LANGUAGE_SYSTEM;
    CHECK(xls_i18n_parse_language("ja", &language));
    CHECK(language == XLS_UI_LANGUAGE_JAPANESE);
    CHECK(xls_i18n_parse_language("zh_TW", &language));
    CHECK(language == XLS_UI_LANGUAGE_ZH_HANT);
    CHECK(xls_i18n_parse_language("zh-CN", &language));
    CHECK(language == XLS_UI_LANGUAGE_ZH_HANS);
    CHECK(!xls_i18n_parse_language("invalid", &language));
    CHECK(xls_i18n_resolve_language(
        XLS_UI_LANGUAGE_SYSTEM, "ja-JP"
    ) == XLS_UI_LANGUAGE_JAPANESE);
    CHECK(xls_i18n_resolve_language(
        XLS_UI_LANGUAGE_SYSTEM, "zh-HK"
    ) == XLS_UI_LANGUAGE_ZH_HANT);
    CHECK(xls_i18n_resolve_language(
        XLS_UI_LANGUAGE_SYSTEM, "fr-FR"
    ) == XLS_UI_LANGUAGE_ENGLISH);
}

static void test_catalog(void)
{
    xls_i18n_set_language(XLS_UI_LANGUAGE_JAPANESE);
    CHECK(strcmp(xls_i18n_translate("文件"), "ファイル") == 0);
    CHECK(strcmp(xls_i18n_translate("求和"), "合計") == 0);
    CHECK(strcmp(
        xls_i18n_translate("许可证"), "ライセンス"
    ) == 0);
    CHECK(strcmp(
        xls_i18n_translate("已接收，正在导入..."),
        "受信しました。インポートしています..."
    ) == 0);
    CHECK(strcmp(
        xls_i18n_translate("可拖入或打开多个 Excel 工作簿。"),
        "複数の Excel ブックをドラッグするか、開いてください。"
    ) == 0);
    xls_i18n_set_language(XLS_UI_LANGUAGE_ENGLISH);
    CHECK(strcmp(xls_i18n_translate("平均"), "Average") == 0);
    CHECK(strcmp(xls_i18n_translate("待确认"), "Needs review") == 0);
    CHECK(strcmp(xls_i18n_translate("文件"), "File") == 0);
    CHECK(strcmp(
        xls_i18n_translate("文件格式不受支持"),
        "Unsupported file format"
    ) == 0);
    CHECK(strcmp(
        xls_i18n_translate("无法打开官方网站。"),
        "Could not open the official website."
    ) == 0);
    CHECK(strcmp(
        xls_i18n_translate("当前版本 %s 已是最新版本。"),
        "Version %s is up to date."
    ) == 0);
    CHECK(strcmp(
        xls_i18n_translate(
            "表表归一 %s\n"
            "多张同格式 Excel 报表一键汇总\n\n"
            "版权所有 © Z-Pulse"
        ),
        "xlsOne %s\n"
        "One-click summary of matching Excel reports\n\n"
        "Copyright © Z-Pulse"
    ) == 0);
    xls_i18n_set_language(XLS_UI_LANGUAGE_ZH_HANT);
    CHECK(strcmp(xls_i18n_translate("文件"), "檔案") == 0);
    CHECK(strcmp(
        xls_i18n_translate("正在解析工作簿，请稍候"),
        "正在解析活頁簿，請稍候"
    ) == 0);
    xls_i18n_set_language(XLS_UI_LANGUAGE_ZH_HANS);
    CHECK(strcmp(xls_i18n_translate("文件"), "文件") == 0);
}

static void test_preference_round_trip(void)
{
    const char *path = "xlsone-i18n-test.preference";
    xls_ui_language language = XLS_UI_LANGUAGE_SYSTEM;
    CHECK(xls_i18n_write_preference(path, XLS_UI_LANGUAGE_JAPANESE));
    CHECK(xls_i18n_read_preference(path, &language));
    CHECK(language == XLS_UI_LANGUAGE_JAPANESE);
    CHECK(remove(path) == 0);
}

static void test_sheet_rules_card(void)
{
    const struct {
        xls_ui_language language;
        const char *title, *action, *undo;
    } cases[] = {
        {XLS_UI_LANGUAGE_ZH_HANS, "本表汇总规则", "调整规则", "撤销修改"},
        {XLS_UI_LANGUAGE_ZH_HANT, "本表彙總規則", "調整規則", "復原變更"},
        {XLS_UI_LANGUAGE_JAPANESE, "シートの集計ルール", "ルールを調整", "変更を取り消す"},
        {XLS_UI_LANGUAGE_ENGLISH, "Sheet aggregation rules", "Adjust rules", "Undo changes"}
    };
    for(size_t i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
        xls_i18n_set_language(cases[i].language);
        CHECK(!strcmp(xls_i18n_translate("本表汇总规则"), cases[i].title));
        CHECK(!strcmp(xls_i18n_translate("调整规则"), cases[i].action));
        CHECK(!strcmp(xls_i18n_translate("撤销修改"), cases[i].undo));
        if(cases[i].language != XLS_UI_LANGUAGE_ZH_HANS) {
            const char *states[] = {"由大语言模型决定各单元格是求和、取平均，还是按标签处理。",
                "已修改 %zu 处，%zu 处待确认", "下一处待确认 >", "取消判断",
                "正在判断 %d / %zu 个字段", "AI 判断失败，当前处理结果已保留",
                "请检查 AI 设置后重试", "已撤销本表最近一次 AI 修改"};
            for(size_t j = 0; j < sizeof(states)/sizeof(states[0]); ++j)
                CHECK(strcmp(xls_i18n_translate(states[j]), states[j]) != 0);
        }
        char result[256];
        (void)snprintf(result, sizeof(result), xls_i18n_translate("已修改 %zu 处，%zu 处待确认"), (size_t)5, (size_t)2);
        CHECK(strstr(result, "5") && strstr(result, "2") && !strchr(result, '%'));
    }
    xls_i18n_set_language(XLS_UI_LANGUAGE_ZH_HANS);
}

int main(void)
{
    test_language_codes();
    test_catalog();
    test_sheet_rules_card();
    test_preference_round_trip();
    if (failures != 0) {
        fprintf(stderr, "%d i18n assertion(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    puts("all pure C i18n tests passed");
    return EXIT_SUCCESS;
}
