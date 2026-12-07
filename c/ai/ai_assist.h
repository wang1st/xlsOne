#ifndef XLSONE_AI_ASSIST_H
#define XLSONE_AI_ASSIST_H
#include "xlsone/xlsone.h"
#include <stdint.h>
#define XLS_AI_CHUNK 48u
#define XLS_AI_MAX_TARGETS 20000u
#define XLS_AI_CONTEXT_VERSION 1
#define XLS_AI_RECIPE_LIMIT (16u * 1024u * 1024u)
#define XLS_AI_DOCUMENT_LIMIT (32u * 1024u * 1024u)
/* Secret is session memory only; encode never serializes it. */
typedef struct xls_ai_config
{
    int enabled,
    local,
    consent;
    char base_url[1024],
    model[256],
    api_key[512];
    char consent_scope[1400];
} xls_ai_config;
typedef struct xls_ai_revision
{
    uint64_t workspace,
    template_id,
    config,
    draft;
} xls_ai_revision;
typedef struct xls_ai_target
{
    size_t sheet,
    row,
    column;
    char id[80],
    row_label[128],
    column_label[128],
    row_group[96],
    column_group[96],
    unit[32];
    size_t numeric,
    empty,
    invalid,
    percent,
    dates;
    xls_cell_kind baseline;
    unsigned manual;
    unsigned field_flags;
    xls_cell_kind local_operation;
    int template_slot;
    int template_percent;
} xls_ai_target;
typedef struct xls_ai_context
{
    char *descriptor;
    char *template_descriptor;
    xls_ai_target *targets;
    size_t count;
    unsigned source_ai;
    char workbook_outline[3600];
} xls_ai_context;
typedef struct xls_ai_decision
{
    xls_cell_kind operation;
    unsigned pending;
    char reason[384];
} xls_ai_decision;
void xls_ai_config_default(xls_ai_config *config);
int xls_ai_config_validate(const xls_ai_config *config, xls_error *error);
int xls_ai_endpoint_private(const char *url);
void xls_ai_consent_scope(const xls_ai_config *config, char *scope, size_t capacity);
int xls_ai_consent_valid(const xls_ai_config *config);
char *xls_ai_config_encode(const xls_ai_config *config);
int xls_ai_config_decode(const char *json, xls_ai_config *config);
int xls_ai_revision_equal(xls_ai_revision a, xls_ai_revision b);
int xls_ai_context_build(const xls_merged_sheet *sheets, size_t count, xls_ai_context *context, xls_error *error);
int xls_ai_context_for_sheet(const xls_ai_context *source, size_t sheet,
    xls_ai_context *selected, xls_error *error);
xls_cell_kind xls_ai_verified_operation(const xls_ai_target *target);
const char *xls_ai_context_key(const xls_ai_context *context);
int xls_ai_context_matches(const xls_ai_context *context, const char *descriptor);
void xls_ai_context_free(xls_ai_context *context);
char *xls_ai_service_options(const xls_ai_config *config, const char *body, xls_error *error);
char *xls_ai_request_json(const xls_ai_context *context, size_t start, size_t count, const char *model, xls_error *error);
int xls_ai_response_parse(const xls_ai_context *context, size_t start, size_t count, const char *json, xls_ai_decision **decisions, xls_error *error);
int xls_ai_apply(const xls_ai_context *context, const xls_ai_decision *decisions, xls_merged_sheet *sheets, size_t count, xls_error *error);
char *xls_ai_recipe_encode(const xls_ai_context *context, const xls_merged_sheet *sheets, size_t count, xls_error *error);
int xls_ai_recipe_apply(const char *json, const xls_ai_context *context, xls_merged_sheet *sheets, size_t count, xls_error *error);
#endif
