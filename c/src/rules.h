#ifndef XLSONE_RULES_H
#define XLSONE_RULES_H

#include <stddef.h>

typedef enum xls_rule_group {
    XLS_RULE_AMOUNT,
    XLS_RULE_WEAK_AMOUNT,
    XLS_RULE_CODE,
    XLS_RULE_LABEL,
    XLS_RULE_RATIO,
    XLS_RULE_UNIT_COST,
    XLS_RULE_MEAN,
    XLS_RULE_WEIGHTED,
    XLS_RULE_ADDITIVE_UNIT,
    XLS_RULE_UNIT_HEADING,
    XLS_RULE_ANCHOR,
    XLS_RULE_IDENTIFIER,
    XLS_RULE_PERIOD,
    XLS_RULE_METADATA,
    XLS_RULE_UNIT_NONADDITIVE,
    XLS_RULE_PUBLIC_HINT,
    XLS_RULE_NEGATIVE_PREFIX,
    XLS_RULE_GROUP_COUNT
} xls_rule_group;

typedef enum xls_rule_match_mode {
    XLS_RULE_TERM,
    XLS_RULE_EXACT,
    XLS_RULE_HEADING
} xls_rule_match_mode;

enum xls_rule_evidence {
    XLS_RULE_IDENTIFIED = 1u << 0,
    XLS_RULE_INCOMPATIBLE = 1u << 1,
    XLS_RULE_EXPLICIT_MEAN = 1u << 2,
    XLS_RULE_DECLARED_ADDITIVE = 1u << 3
};

typedef enum xls_rule_action {
    XLS_RULE_INFER, XLS_RULE_REVIEW, XLS_RULE_USE_LABEL, XLS_RULE_USE_SUM, XLS_RULE_USE_AVERAGE
} xls_rule_action;

typedef struct xls_rule_heuristics {
    int identifier_lengths[32];
    size_t identifier_length_count;
    size_t neighbor_radius;
    double numeric_tendency;
    double label_tendency;
    double single_zero_label_limit;
} xls_rule_heuristics;

int xls_rules_match(xls_rule_group group, xls_rule_match_mode mode, const char *label);
int xls_rules_normalize(const char *text, char *out, size_t capacity);
int xls_rules_unit_caption(const char *label, char *unit, size_t capacity);
int xls_rules_normalize_unit(const char *text, char *out, size_t capacity);
void xls_rules_public_hints(const char *label, char *out, size_t capacity);
const xls_rule_heuristics *xls_rules_heuristics(void);
xls_rule_action xls_rules_action(unsigned int evidence);
int xls_rules_model_fallback(int pending);
void xls_rules_set_default_path(const char *path);
const char *xls_rules_status(void);
const char *xls_rules_revision(void);

#endif
