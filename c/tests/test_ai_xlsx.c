#include "xlsone/xlsone.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"XLSX line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(int argc, char**argv)
{
    CHECK(argc == 5);
    xls_error e;
    xls_workbook formula =
    {
        0
    },
    books[2] =
    {
        {
            0
        }
    },
    exported =
    {
        0
    };
    xls_merged_sheet m =
    {
        0
    };
    CHECK(xls_parse_file(argv[1], &formula, &e));
    CHECK(formula.sheets[0].cells[3].flags&XLS_CELL_HAS_FORMULA);
    CHECK(!(formula.sheets[0].cells[3].flags&XLS_CELL_HAS_NUMERIC_VALUE));
    CHECK(formula.sheets[0].cells[5].flags&XLS_CELL_IS_ERROR);
    CHECK(formula.sheets[0].cells[7].flags&XLS_CELL_HAS_FORMULA);
    CHECK(formula.sheets[0].cells[7].flags&XLS_CELL_HAS_NUMERIC_VALUE);
    CHECK(xls_merge_sheet(&formula, 1, "Report", &m, &e));
    CHECK(m.cells[3].requires_review);
    CHECK(!xls_export_xlsx(argv[1], &m, 1, argv[4], NULL, &e));
    xls_merged_sheet_free(&m);
    xls_workbook_free(&formula);
    CHECK(xls_parse_file(argv[2], &books[0], &e));
    CHECK(xls_parse_file(argv[3], &books[1], &e));
    CHECK(xls_merge_sheet(books, 2, "Report", &m, &e));
    CHECK(xls_merged_cell_set_kind(xls_merged_sheet_cell_mutable(&m, 1, 1), XLS_CELL_AVERAGE, &e));
    CHECK(xls_merged_cell_set_kind(xls_merged_sheet_cell_mutable(&m, 1, 2), XLS_CELL_AVERAGE, &e));
    CHECK(!strcmp(m.cells[4].display_value, "85.00%"));
    CHECK(m.cells[5].valid_numeric_count == 0);
    CHECK(xls_export_xlsx(argv[2], &m, 1, argv[4], NULL, &e));
    CHECK(xls_parse_file(argv[4], &exported, &e));
    const xls_cell*v = xls_sheet_cell_const(&exported.sheets[0], 1, 1);
    CHECK(v && (v->flags&XLS_CELL_HAS_NUMERIC_VALUE) && fabs(v->numeric_value-.85)<1e-12);
    CHECK(!(v->flags&XLS_CELL_HAS_FORMULA));
    v = xls_sheet_cell_const(&exported.sheets[0], 1, 2);
    CHECK(v && !v->value[0] && !(v->flags&XLS_CELL_HAS_NUMERIC_VALUE));
    xls_merged_sheet_free(&m);
    xls_workbook_free(&books[0]);
    xls_workbook_free(&books[1]);
    xls_workbook_free(&exported);
    puts("Formula/error parsing and percentage average XLSX roundtrip passed");
    return 0;
}
