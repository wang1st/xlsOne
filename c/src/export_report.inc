/* Included by exporter.c; partial results must never retain source-sheet numbers. */
static int report_sheet_skipped(const xls_validation_report *report, const char *name)
{
    for(size_t i = 0; i < report->skipped_sheet_count; ++i)
        if(!strcmp(report->skipped_sheet_names[i], name))return 1;
    return 0;
}

static int report_row(byte_buffer *b, size_t row, const char *a, const char *file,
    const char *reason, xls_error *e)
{
    char tag[96];
    (void)snprintf(tag, sizeof(tag), "<row r=\"%zu\">", row);
    if(!buffer_append_string(b, tag, e))return 0;
    const char *values[] = {a, file, reason};
    for(size_t i = 0; i < 3; ++i) {
        (void)snprintf(tag, sizeof(tag), "<c r=\"%c%zu\" t=\"inlineStr\"><is><t xml:space=\"preserve\">", (char)('A'+i), row);
        if(!buffer_append_string(b, tag, e) || !append_xml_escaped(b, values[i] ? values[i] : "", e)
            || !buffer_append_string(b, "</t></is></c>", e))return 0;
    }
    return buffer_append_string(b, "</row>", e);
}

static int report_worksheet(byte_buffer *b, const xls_validation_report *report,
    size_t good_count, const char *blocked, const char *watermark, xls_error *e)
{
    char title[512];
    size_t row = 1;
    if(!buffer_append_string(b,
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<sheetPr><tabColor rgb=\"FFE19232\"/></sheetPr><cols><col min=\"1\" max=\"1\" width=\"36\" customWidth=\"1\"/>"
        "<col min=\"2\" max=\"2\" width=\"40\" customWidth=\"1\"/><col min=\"3\" max=\"3\" width=\"100\" customWidth=\"1\"/></cols><sheetData>", e))return 0;
    (void)snprintf(title, sizeof(title), blocked ? "未汇总：%s" : "汇总异常说明%s", blocked ? blocked : "");
    if(!report_row(b, row++, title, "", "", e))return 0;
    (void)snprintf(title, sizeof(title), "已汇总 %zu 张，未汇总 %zu 张。部分汇总仅包含结构一致的来源；未汇总页未参与计算。", good_count, report->skipped_sheet_count);
    if(!report_row(b, row++, title, "", "请修正来源文件后重新汇总，勿将异常页当作汇总数据。", e)
        || !report_row(b, row++, "工作表", "未参与的来源文件", "原因", e))return 0;
    for(size_t i = 0; i < report->issue_count; ++i) {
        const xls_validation_issue *issue = &report->issues[i];
        if(blocked && strcmp(blocked, issue->sheet_name))continue;
        if(!report_row(b, row++, issue->sheet_name, issue->filename, issue->message, e))return 0;
    }
    if(watermark && *watermark && !report_row(b, row++, watermark, "", "", e))return 0;
    return buffer_append_string(b, "</sheetData></worksheet>", e);
}

static int report_insert_xml(unsigned char **xml, size_t *size, const char *closing,
    const byte_buffer *fragment, xls_error *e)
{
    char *source = xls_strndup((const char *)*xml, *size);
    if(!source) { xls_set_error(e, XLS_ERROR_MEMORY, "复制异常说明 XML 时内存不足"); return 0; }
    size_t prefix_length = 0;
    const char *end = find_closing_local_tag(source, closing, &prefix_length);
    byte_buffer out = {0};
    if(!end) {
        /* Empty content-type/relationship collections can be self-closing. */
        const char *root = source;
        while((root = strchr(root, '<')) && (root[1] == '?' || root[1] == '!'))root++;
        const char *name_end = root ? root+1 : NULL;
        if(name_end)while(*name_end && !isspace((unsigned char)*name_end) && *name_end != '/' && *name_end != '>')name_end++;
        const char *slash = root ? strstr(root, "/>") : NULL;
        if(!slash || !name_end || !buffer_append(&out, source, (size_t)(slash-source), e)
            || !buffer_append_string(&out, ">", e) || !buffer_append(&out, fragment->data, fragment->size, e)
            || !buffer_append_string(&out, "</", e) || !buffer_append(&out, root+1, (size_t)(name_end-root-1), e)
            || !buffer_append_string(&out, ">", e) || !buffer_append_string(&out, slash+2, e)) {
            free(out.data); free(source); xls_set_error(e, XLS_ERROR_FORMAT, "导出模板缺少 XML 结束节点"); return 0;
        }
        free(source); free(*xml); *xml = out.data; *size = out.size; return 1;
    }
    int ok = buffer_append(&out, source, (size_t)(end-source), e)
        && buffer_append(&out, fragment->data, fragment->size, e)
        && buffer_append_string(&out, end, e);
    free(source);
    if(!ok) { free(out.data); return 0; }
    free(*xml); *xml = out.data; *size = out.size;
    return 1;
}

static int report_append_sheet(const sheet_reference_list *refs,
    const xls_validation_report *report, size_t good_count, const char *watermark,
    char **names, unsigned char **entries, size_t *sizes, size_t count, xls_error *e)
{
    size_t workbook = SIZE_MAX, relationships = SIZE_MAX, types = SIZE_MAX;
    unsigned long sheet_id = 0;
    for(size_t i = 0; i < refs->count; ++i)
        if(refs->items[i].sheet_id > sheet_id)sheet_id = refs->items[i].sheet_id;
    for(size_t i = 0; i+1 < count; ++i) {
        if(!strcmp(names[i], "xl/workbook.xml"))workbook = i;
        if(!strcmp(names[i], "xl/_rels/workbook.xml.rels"))relationships = i;
        if(!strcmp(names[i], "[Content_Types].xml"))types = i;
    }
    if(workbook == SIZE_MAX || relationships == SIZE_MAX || types == SIZE_MAX || sheet_id == ULONG_MAX) {
        xls_set_error(e, XLS_ERROR_FORMAT, "导出模板缺少工作簿关系或内容类型"); return 0;
    }
    char name[96], target[128], relation[96], fragment[768];
    for(size_t n = 1;; ++n) {
        (void)snprintf(name, sizeof(name), n == 1 ? "汇总异常说明" : "汇总异常说明(%zu)", n);
        int used = report_sheet_skipped(report, name);
        for(size_t i = 0; i < refs->count; ++i)if(!strcmp(refs->items[i].name, name))used = 1;
        if(!used)break;
    }
    char *rel_source = xls_strndup((const char *)entries[relationships], sizes[relationships]);
    if(!rel_source) { xls_set_error(e, XLS_ERROR_MEMORY, "读取异常说明关系时内存不足"); return 0; }
    for(size_t n = 1;; ++n) {
        (void)snprintf(target, sizeof(target), "xl/worksheets/xlsone_exceptions%zu.xml", n);
        (void)snprintf(relation, sizeof(relation), "xlsOneExceptions%zu", n);
        int used = strstr(rel_source, relation) != NULL;
        for(size_t i = 0; i+1 < count; ++i)if(!strcmp(names[i], target))used = 1;
        if(!used)break;
    }
    free(rel_source);
    byte_buffer b = {0};
    (void)snprintf(fragment, sizeof(fragment),
        "<sheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" name=\"%s\" sheetId=\"%lu\" r:id=\"%s\"/>", name, sheet_id+1, relation);
    if(!buffer_append_string(&b, fragment, e) || !report_insert_xml(&entries[workbook], &sizes[workbook], "sheets", &b, e))goto failure;
    b.size = 0;
    (void)snprintf(fragment, sizeof(fragment),
        "<Relationship xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\" Id=\"%s\" Target=\"%s\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\"/>", relation, target+3);
    if(!buffer_append_string(&b, fragment, e) || !report_insert_xml(&entries[relationships], &sizes[relationships], "Relationships", &b, e))goto failure;
    b.size = 0;
    (void)snprintf(fragment, sizeof(fragment),
        "<Override xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\" PartName=\"/%s\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>", target);
    if(!buffer_append_string(&b, fragment, e) || !report_insert_xml(&entries[types], &sizes[types], "Types", &b, e))goto failure;
    b.size = 0;
    if(!report_worksheet(&b, report, good_count, NULL, watermark, e))goto failure;
    names[count-1] = xls_strdup(target);
    if(!names[count-1]) { xls_set_error(e, XLS_ERROR_MEMORY, "记录异常说明路径时内存不足"); goto failure; }
    entries[count-1] = b.data; sizes[count-1] = b.size;
    return 1;
failure:
    free(b.data); return 0;
}
