#ifndef XLSONE_AI_UI_STATE_H
#define XLSONE_AI_UI_STATE_H
#include "ai_connection.h"
#include <SDL.h>
typedef struct app_ai_worker
{
    SDL_Thread *thread;
    SDL_atomic_t cancelled,
    done,
    progress;
    xls_ai_config config;
    xls_ai_revision revision;
    xls_ai_context context;
    xls_ai_decision *decisions;
    xls_error error;
    int success,
    connection_test;
    int inline_result;
    long http_status;
} app_ai_worker;
typedef struct app_ai_cell_undo
{
    size_t index;
    int active;
    xls_merged_cell cell;
} app_ai_cell_undo;
typedef struct app_ai_sheet_undo
{
    app_ai_cell_undo *entries;
    size_t count;
    size_t remaining;
    size_t changed;
    int has_result;
} app_ai_sheet_undo;
typedef struct app_ai_state
{
    xls_ai_config config,
    edit;
    xls_ai_revision revision;
    xls_ai_context context;
    xls_ai_context candidate_context;
    xls_ai_decision *candidate;
    xls_merged_sheet *baseline;
    size_t baseline_count;
    app_ai_worker *worker;
    app_ai_sheet_undo *undo;
    size_t undo_count;
    int network_unavailable,
    config_required,
    retry_needed;
    int restart_pending,
    export_pending,
    key_edited,
    files;
    size_t file_page;
    int key_visible;
    int providers;
    int advanced;
    int preview,
    remember,
    field,
    replace_text,
    recipe_hit,
    accepted,
    inspect,
    legacy;
    size_t inspect_start,
    inspect_page;
    xls_error_code context_error;
    char context_message[512];
    char config_message[512];
    char message[512];
    char service_message[512];
} app_ai_state;
#endif
