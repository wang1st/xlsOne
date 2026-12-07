#ifndef XLSONE_FIELD_RULES_H
#define XLSONE_FIELD_RULES_H

#include "xlsone/xlsone.h"

enum xls_field_flags {
    XLS_FIELD_RATIO = 1u << 0,
    XLS_FIELD_UNIT_COST = 1u << 1,
    XLS_FIELD_WEIGHTED = 1u << 2,
    XLS_FIELD_MEAN = 1u << 3,
    XLS_FIELD_ADDITIVE_UNIT = 1u << 4,
    XLS_FIELD_IDENTIFIER = 1u << 5,
    XLS_FIELD_UNIT_CONFLICT = 1u << 6,
    XLS_FIELD_AMOUNT_HEADING = 1u << 7
};

typedef struct xls_field_context {
    const char *row_label;
    const char *row_group;
    const char *column_label;
    const char *column_group;
    char unit[96];
    unsigned int flags;
    int metric_slot;
} xls_field_context;

typedef struct xls_field_evidence {
    size_t numeric;
    size_t percent;
    size_t invalid;
    size_t dates;
    double total;
    const char *percent_format;
    int template_percent;
} xls_field_evidence;

size_t xls_field_header_row(const xls_merged_sheet *sheet);
const char *xls_field_structural_label(const xls_merged_sheet *sheet, size_t row, size_t column);
void xls_field_resolve(const xls_merged_sheet *sheet, size_t header,
    size_t row, size_t column, xls_field_context *context);
unsigned int xls_field_label_flags(const char *label);
int xls_field_source_number(const xls_source_entry *source, double *number, int *percent);
xls_field_evidence xls_field_measure(const xls_merged_cell *cell);
const char *xls_field_source_issue(unsigned int flags, const xls_field_evidence *evidence);
const char *xls_field_operation_issue(unsigned int flags, const xls_field_evidence *evidence,
    xls_cell_kind kind, int automatic);
const char *xls_merged_cell_operation_issue(const xls_merged_cell *cell, xls_cell_kind kind);

#endif
