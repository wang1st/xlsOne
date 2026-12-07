#include "field_rules.h"
#include "internal.h"
#include "rules.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int xls_label_has_term(const char *label, const char *term)
{
    if (!label || !term || !*term) return 0;
    if (xls_string_has_non_ascii(term)) return strstr(label, term) != NULL;
    size_t length = strlen(term);
    for (const char *p = label; *p; ++p) {
        if (p != label && isalnum((unsigned char)p[-1])) continue;
        size_t i = 0;
        while (i < length && p[i]
            && tolower((unsigned char)p[i]) == tolower((unsigned char)term[i])) ++i;
        if (i == length && (!isalnum((unsigned char)term[i - 1]) || !isalnum((unsigned char)p[i])))
            return 1;
    }
    return 0;
}

unsigned int xls_field_label_flags(const char *label)
{
    unsigned int flags = 0;
    if (!label || !*label) return 0;
    if (xls_rules_match(XLS_RULE_RATIO, XLS_RULE_TERM, label)) flags |= XLS_FIELD_RATIO;
    if (xls_rules_match(XLS_RULE_UNIT_COST, XLS_RULE_TERM, label)) flags |= XLS_FIELD_UNIT_COST;
    if (xls_rules_match(XLS_RULE_MEAN, XLS_RULE_TERM, label)) flags |= XLS_FIELD_MEAN;
    if (xls_rules_match(XLS_RULE_WEIGHTED, XLS_RULE_TERM, label)) flags |= XLS_FIELD_WEIGHTED;
    if (xls_rules_match(XLS_RULE_ADDITIVE_UNIT, XLS_RULE_EXACT, label)) flags |= XLS_FIELD_ADDITIVE_UNIT;
    if (xls_rules_match(XLS_RULE_IDENTIFIER, XLS_RULE_EXACT, label)) flags |= XLS_FIELD_IDENTIFIER;
    return flags;
}

static int percent_format(const char *format)
{
    int quoted = 0;
    if (!format) return 0;
    for (; *format; ++format) {
        if (*format == '"' ) quoted = !quoted;
        else if (!quoted && (*format == '\\' || *format == '_' || *format == '*') && format[1]) ++format;
        else if (!quoted && *format == '%') return 1;
    }
    return 0;
}

int xls_field_source_number(const xls_source_entry *source, double *number, int *percent)
{
    *percent = 0;
    if (source->input_flags & (XLS_CELL_IS_DATE | XLS_CELL_IS_ERROR)) return 0;
    if (source->has_numeric_value && isfinite(source->numeric_value)) {
        *number = source->numeric_value;
        *percent = percent_format(source->format_code);
        return 1;
    }
    if (source->has_numeric_value || source->input_flags & XLS_CELL_HAS_FORMULA) return 0;
    char normalized[160];
    if (!xls_rules_normalize(source->value, normalized, sizeof(normalized)) || !*normalized) return 0;
    const char *value = normalized;
    /* Require a complete numeric percentage, including the percent sign. */
    char *end = NULL;
    double parsed = strtod(value, &end);
    if (end == value || !isfinite(parsed)) return 0;
    while (isspace((unsigned char)*end)) ++end;
    if (strcmp(end, "%")) return 0;
    *number = parsed / 100.0;
    *percent = 1;
    return 1;
}

xls_field_evidence xls_field_measure(const xls_merged_cell *cell)
{
    xls_field_evidence evidence = {0};
    evidence.template_percent = cell->source_count && percent_format(cell->sources[0].format_code);
    if (evidence.template_percent) evidence.percent_format = cell->sources[0].format_code;
    for (size_t i = 0; i < cell->source_count; ++i) {
        const xls_source_entry *source = &cell->sources[i];
        double value;
        int is_percent;
        if (source->input_flags & XLS_CELL_IS_DATE) {
            ++evidence.dates;
        } else if (xls_field_source_number(source, &value, &is_percent)) {
            evidence.total += value;
            ++evidence.numeric;
            if (is_percent) {
                ++evidence.percent;
                if (!evidence.percent_format && percent_format(source->format_code))
                    evidence.percent_format = source->format_code;
            }
        } else if (source->state == XLS_SOURCE_VALUE || source->has_numeric_value
            || (source->input_flags & (XLS_CELL_HAS_FORMULA | XLS_CELL_IS_ERROR))) {
            ++evidence.invalid;
        }
    }
    return evidence;
}

const char *xls_field_source_issue(unsigned int flags, const xls_field_evidence *evidence)
{
    if (flags & XLS_FIELD_UNIT_CONFLICT) return "同一指标的来源计量单位不一致，请核对来源";
    if (evidence->percent && (evidence->percent != evidence->numeric || (flags & XLS_FIELD_ADDITIVE_UNIT)))
        return "同位置来源的数值与百分比口径不一致，请核对来源";
    if (evidence->percent && !evidence->template_percent)
        return "有来源填报百分比，请核对模板的百分比格式";
    if (evidence->dates) return "来源含日期，无法按数值汇总";
    if (evidence->invalid || !isfinite(evidence->total)) return "来源有非数值、错误值或缺少公式结果，请核对";
    return NULL;
}

const char *xls_field_operation_issue(unsigned int flags, const xls_field_evidence *evidence,
    xls_cell_kind kind, int automatic)
{
    if (kind != XLS_CELL_SUM && kind != XLS_CELL_AVERAGE) return NULL;
    if (flags & XLS_FIELD_IDENTIFIER) return "该字段为编码、序号或日期，应按标签处理";
    if (flags & XLS_FIELD_WEIGHTED) return "该字段涉及加权汇总，请人工核定处理口径";
    const char *source_issue = xls_field_source_issue(flags, evidence);
    if (source_issue) return source_issue;
    if ((flags & (XLS_FIELD_RATIO | XLS_FIELD_UNIT_COST | XLS_FIELD_MEAN)) || evidence->percent) {
        if (kind == XLS_CELL_SUM || (automatic && !(flags & XLS_FIELD_MEAN)))
            return "比例、单价或均值不可直接求和，请核定是否采用算术平均";
    }
    return NULL;
}

const char *xls_merged_cell_operation_issue(const xls_merged_cell *cell, xls_cell_kind kind)
{
    xls_field_evidence evidence = xls_field_measure(cell);
    return xls_field_operation_issue(cell->field_flags, &evidence, kind, 0);
}


static void merged_anchor(const xls_cell_range *ranges, size_t count, size_t *row, size_t *column)
{
    for (size_t i = 0; i < count; ++i) {
        const xls_cell_range *range = &ranges[i];
        if (*row >= range->first_row && *row <= range->last_row
            && *column >= range->first_column && *column <= range->last_column) {
            *row = range->first_row;
            *column = range->first_column;
            return;
        }
    }
}

static const xls_merged_cell *structural_cell(const xls_merged_sheet *sheet, size_t row, size_t column)
{
    merged_anchor(sheet->merged_ranges, sheet->merged_range_count, &row, &column);
    return xls_merged_sheet_cell(sheet, row, column);
}

const char *xls_field_structural_label(const xls_merged_sheet *sheet, size_t row, size_t column)
{
    const xls_merged_cell *cell = structural_cell(sheet, row, column);
    if (!cell || !cell->source_count) return "";
    const xls_source_entry *source = &cell->sources[0];
    double number;
    int percent;
    if (!source->value || source->input_flags & (XLS_CELL_IS_ERROR | XLS_CELL_IS_DATE | XLS_CELL_HAS_FORMULA)
        || xls_field_source_number(source, &number, &percent)) return "";
    return source->value;
}

static int metadata_row(const char *label)
{
    return xls_rules_match(XLS_RULE_PERIOD, XLS_RULE_HEADING, label)
        || xls_rules_match(XLS_RULE_METADATA, XLS_RULE_HEADING, label);
}

size_t xls_field_header_row(const xls_merged_sheet *sheet)
{
    size_t candidate = (size_t)-1;
    for (size_t row = 0; row < sheet->row_count; ++row) {
        if (metadata_row(xls_field_structural_label(sheet, row, 0))) continue;
        size_t anchors = 0, labels = 0;
        int number = 0;
        for (size_t col = 0; col < sheet->column_count; ++col) {
            const char *label = xls_field_structural_label(sheet, row, col);
            if (*label) ++labels;
            if (xls_rules_match(XLS_RULE_ANCHOR, XLS_RULE_EXACT, label) || xls_rules_match(XLS_RULE_UNIT_HEADING, XLS_RULE_EXACT, label)) ++anchors;
            const xls_merged_cell *cell = xls_merged_sheet_cell(sheet, row, col);
            double value;
            int percent;
            if (cell->source_count && xls_field_source_number(&cell->sources[0], &value, &percent))
                number = 1;
        }
        if (number) return candidate != (size_t)-1 ? candidate : (row ? row - 1 : 0);
        if (anchors && labels >= 2) candidate = row;
    }
    return candidate != (size_t)-1 ? candidate : 0;
}

static int measurement_unit(const char *value)
{
    return xls_rules_match(XLS_RULE_ADDITIVE_UNIT, XLS_RULE_EXACT, value)
        || xls_rules_match(XLS_RULE_UNIT_NONADDITIVE, XLS_RULE_EXACT, value);
}

static void resolve_unit(const xls_merged_sheet *sheet, size_t header,
    size_t row, size_t column, xls_field_context *context)
{
    const xls_merged_cell *measure = xls_merged_sheet_cell(sheet, row, column);
    const xls_merged_cell *unit = NULL;
    int caption = 0;
    for (size_t c = 0; c < sheet->column_count; ++c) {
        if (!xls_rules_match(XLS_RULE_UNIT_HEADING, XLS_RULE_EXACT,
                xls_field_structural_label(sheet, header, c))) continue;
        unit = structural_cell(sheet, row, c);
        (void)xls_rules_normalize_unit(xls_field_structural_label(sheet, row, c),
            context->unit, sizeof(context->unit));
        break;
    }
    if (!unit && !(context->flags & (XLS_FIELD_RATIO | XLS_FIELD_MEAN | XLS_FIELD_UNIT_COST))) {
        for (size_t r = header + 1; r > 0 && !unit; --r) {
            for (size_t c = 0; c < sheet->column_count; ++c) {
                if (!xls_rules_unit_caption(xls_field_structural_label(sheet, r - 1, c),
                        context->unit, sizeof(context->unit))) continue;
                unit = structural_cell(sheet, r - 1, c);
                caption = 1;
                break;
            }
        }
    }
    if (!unit) return;
    int known_unit = measurement_unit(context->unit);
    int differs = 0;
    for (size_t i = 0; i < unit->source_count && i < measure->source_count; ++i) {
        if (measure->sources[i].state != XLS_SOURCE_VALUE) continue;
        char observed[96];
        if (caption) (void)xls_rules_unit_caption(unit->sources[i].value, observed, sizeof(observed));
        else (void)xls_rules_normalize_unit(unit->sources[i].value, observed, sizeof(observed));
        if (strcmp(observed, context->unit)) {
            differs = 1;
            known_unit |= measurement_unit(observed);
        }
    }
    if (differs && known_unit) context->flags |= XLS_FIELD_UNIT_CONFLICT;
    if (!known_unit) context->unit[0] = 0;
}

void xls_field_resolve(const xls_merged_sheet *sheet, size_t header,
    size_t row, size_t column, xls_field_context *context)
{
    *context = (xls_field_context){.row_label = "", .row_group = "", .column_label = "", .column_group = ""};
    if (row <= header || header >= sheet->row_count) return;
    const char *leaf = xls_field_structural_label(sheet, header, column);
    context->column_label = leaf;
    for (size_t r = header; r > 0; --r) {
        const char *parent = xls_field_structural_label(sheet, r - 1, column);
        char caption[96];
        if (!*parent || !strcmp(parent, leaf)
            || xls_rules_unit_caption(parent, caption, sizeof(caption))) continue;
        if (!*context->column_label) context->column_label = parent;
        else context->column_group = parent;
        break;
    }
    if (xls_rules_match(XLS_RULE_AMOUNT, XLS_RULE_TERM, context->column_label)
        || xls_rules_match(XLS_RULE_AMOUNT, XLS_RULE_TERM, context->column_group))
        context->flags |= XLS_FIELD_AMOUNT_HEADING;
    const int label_column = xls_rules_match(XLS_RULE_ANCHOR, XLS_RULE_EXACT, leaf)
        || xls_rules_match(XLS_RULE_UNIT_HEADING, XLS_RULE_EXACT, leaf);
    unsigned int header_flags = xls_field_label_flags(context->column_label)
        | xls_field_label_flags(context->column_group);
    if (label_column) {
        context->flags = header_flags;
        return;
    }
    for (size_t c = 0; c < column; ++c) {
        const char *label = xls_field_structural_label(sheet, row, c);
        if (!*label || xls_rules_match(XLS_RULE_UNIT_HEADING, XLS_RULE_EXACT, xls_field_structural_label(sheet, header, c))) continue;
        if (!*context->row_group) context->row_group = label;
        context->row_label = label;
    }
    if (!strcmp(context->row_group, context->row_label)) context->row_group = "";
    unsigned int row_flags = xls_field_label_flags(context->row_label)
        | xls_field_label_flags(context->row_group);
    if (context->flags & XLS_FIELD_AMOUNT_HEADING) row_flags &= ~(unsigned int)XLS_FIELD_IDENTIFIER;
    context->flags |= header_flags | row_flags;
    resolve_unit(sheet, header, row, column, context);
    context->flags |= xls_field_label_flags(context->unit);
    /* A structural row heading and a named value column define the slot even if all values are blank. */
    context->metric_slot = *context->row_label && *context->column_label;
}
