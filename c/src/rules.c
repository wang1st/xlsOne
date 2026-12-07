#include "rules.h"
#include "internal.h"
#include "cJSON.h"
#include "aggregation_json.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

#define RULE_LIMIT (128u * 1024u)

typedef struct rule_terms {
    const char **words;
    size_t count;
} rule_terms;

typedef struct rule_decision {
    unsigned int evidence;
    xls_rule_action action;
} rule_decision;

typedef struct rule_config {
    cJSON *document;
    rule_terms terms[XLS_RULE_GROUP_COUNT];
    const cJSON *unit_aliases;
    xls_rule_heuristics heuristics;
    rule_decision decisions[5];
    size_t decision_count;
    unsigned int fallback;
    char revision[24];
} rule_config;

static const char *const groups[] = {
    "amount", "weak_amount", "code", "label", "ratio", "unit_cost", "mean", "weighted", "additive_unit",
    "unit_heading", "anchor", "identifier", "period", "metadata", "unit_nonadditive", "public_hint", "negative_prefix"
};
_Static_assert(sizeof(groups) / sizeof(*groups) == XLS_RULE_GROUP_COUNT, "rule group list mismatch");

static rule_config active;
static const char *status = "";
static char default_path[2048];

static void free_rules(rule_config *rules)
{
    for (size_t i = 0; i < XLS_RULE_GROUP_COUNT; ++i) free(rules->terms[i].words);
    cJSON_Delete(rules->document);
    memset(rules, 0, sizeof(*rules));
}

static int read_groups(rule_config *rules, const cJSON *section)
{
    if (!cJSON_IsObject(section)) return 0;
    const cJSON *entry;
    cJSON_ArrayForEach(entry, section) {
        size_t group = 0;
        while (group < XLS_RULE_GROUP_COUNT && strcmp(groups[group], entry->string)) ++group;
        if (group == XLS_RULE_GROUP_COUNT || !cJSON_IsArray(entry)) return 0;
        const cJSON *term;
        cJSON_ArrayForEach(term, entry) {
            if (!cJSON_IsString(term) || !*term->valuestring || strlen(term->valuestring) > 96) return 0;
            rule_terms *terms = &rules->terms[group];
            if (terms->count >= 2048) return 0;
            const char **next = realloc(terms->words, (terms->count + 1) * sizeof(*next));
            if (!next) return 0;
            terms->words = next;
            terms->words[terms->count++] = term->valuestring;
        }
    }
    return 1;
}

static int read_policy(rule_config *rules, const cJSON *policy)
{
    static const char *const conditions[] = {
        "otherwise", "identifier", "incompatible_measure", "arithmetic_mean", "declared_additive"
    };
    static const unsigned int evidence[] = {
        0, XLS_RULE_IDENTIFIED, XLS_RULE_INCOMPATIBLE, XLS_RULE_EXPLICIT_MEAN, XLS_RULE_DECLARED_ADDITIVE
    };
    static const char *const actions[] = {"infer", "review", "label", "sum", "average"};
    const cJSON *radius = cJSON_GetObjectItemCaseSensitive(policy, "neighbor_radius");
    if (!cJSON_IsNumber(radius) || radius->valuedouble != radius->valueint || radius->valueint < 1 || radius->valueint > 20)
        return 0;
    rules->heuristics.neighbor_radius = (size_t)radius->valueint;
    const cJSON *lengths = cJSON_GetObjectItemCaseSensitive(policy, "identifier_digit_lengths");
    const cJSON *entry;
    if (!cJSON_IsArray(lengths) || cJSON_GetArraySize(lengths) > 32) return 0;
    cJSON_ArrayForEach(entry, lengths) {
        if (!cJSON_IsNumber(entry) || entry->valuedouble != entry->valueint || entry->valueint < 1 || entry->valueint > 64) return 0;
        rules->heuristics.identifier_lengths[rules->heuristics.identifier_length_count++] = entry->valueint;
    }
    const char *const thresholds[] = {"numeric_tendency", "label_tendency", "single_zero_label_limit"};
    double *const values[] = {&rules->heuristics.numeric_tendency, &rules->heuristics.label_tendency,
        &rules->heuristics.single_zero_label_limit};
    for (size_t i = 0; i < sizeof(values) / sizeof(*values); ++i) {
        entry = cJSON_GetObjectItemCaseSensitive(policy, thresholds[i]);
        if (!cJSON_IsNumber(entry) || entry->valuedouble < 0 || entry->valuedouble > 1) return 0;
        *values[i] = entry->valuedouble;
    }
    const cJSON *decisions = cJSON_GetObjectItemCaseSensitive(policy, "decisions");
    if (!cJSON_IsArray(decisions) || cJSON_GetArraySize(decisions) != 5) return 0;
    unsigned int seen_conditions = 0;
    cJSON_ArrayForEach(entry, decisions) {
        const cJSON *when = cJSON_GetObjectItemCaseSensitive(entry, "when");
        const cJSON *action = cJSON_GetObjectItemCaseSensitive(entry, "action");
        if (!cJSON_IsString(when) || !cJSON_IsString(action)) return 0;
        size_t i = 0, op = 0;
        while (i < 5 && strcmp(when->valuestring, conditions[i])) ++i;
        while (op < 5 && strcmp(action->valuestring, actions[op])) ++op;
        if (i == 5 || op == 5 || (seen_conditions & (1u << i))) return 0;
        if ((!i) != (rules->decision_count + 1 == 5)) return 0;
        seen_conditions |= 1u << i;
        rules->decisions[rules->decision_count++] = (rule_decision){evidence[i], (xls_rule_action)op};
    }
    const cJSON *fallback = cJSON_GetObjectItemCaseSensitive(policy, "model_fallback");
    if (!cJSON_IsArray(fallback)) return 0;
    cJSON_ArrayForEach(entry, fallback) {
        if (!cJSON_IsString(entry)) return 0;
        if (!strcmp(entry->valuestring, "label")) rules->fallback |= 1u;
        else if (!strcmp(entry->valuestring, "review")) rules->fallback |= 2u;
        else return 0;
    }
    return 1;
}

static int parse_rules(const char *json, rule_config *rules)
{
    rules->document = cJSON_ParseWithLengthOpts(json, strlen(json) + 1, NULL, 1);
    const cJSON *schema = cJSON_GetObjectItemCaseSensitive(rules->document, "schema");
    const cJSON *locales = cJSON_GetObjectItemCaseSensitive(rules->document, "locales");
    if (!cJSON_IsNumber(schema) || schema->valuedouble != 1 || !cJSON_IsObject(locales)) return 0;
    static const char *const profiles[] = {"zh-CN", "ja-JP", "en", "zh-TW"};
    for (size_t i = 0; i < sizeof(profiles) / sizeof(*profiles); ++i)
        if (!read_groups(rules, cJSON_GetObjectItemCaseSensitive(locales, profiles[i]))) return 0;
    if (!read_groups(rules, cJSON_GetObjectItemCaseSensitive(rules->document, "shared"))
        || !read_policy(rules, cJSON_GetObjectItemCaseSensitive(rules->document, "policy"))) return 0;
    rules->unit_aliases = cJSON_GetObjectItemCaseSensitive(rules->document, "unit_aliases");
    if (!cJSON_IsObject(rules->unit_aliases)) return 0;
    const cJSON *alias;
    cJSON_ArrayForEach(alias, rules->unit_aliases)
        if (!*alias->string || !cJSON_IsString(alias) || !*alias->valuestring
            || strlen(alias->string) >= 96 || strlen(alias->valuestring) >= 96) return 0;
    uint64_t hash = UINT64_C(14695981039346656037);
    for (const unsigned char *p = (const unsigned char *)json; *p; ++p)
        hash = (hash ^ *p) * UINT64_C(1099511628211);
    (void)snprintf(rules->revision, sizeof(rules->revision), "%016llx", (unsigned long long)hash);
    return 1;
}

static char *read_file(const char *path)
{
    FILE *file = xls_fopen_utf8(path, "rb");
    if (!file) return NULL;
    char *contents = malloc(RULE_LIMIT + 1);
    if (contents) {
        size_t length = fread(contents, 1, RULE_LIMIT, file);
        if (length == RULE_LIMIT || ferror(file) || memchr(contents, 0, length)) {
            free(contents);
            contents = NULL;
        } else contents[length] = 0;
    }
    fclose(file);
    return contents;
}

static void init_rules(void)
{
    const char *path = getenv("XLSONE_RULES_FILE");
    if (!path || !*path) path = default_path;
    if (path && *path) {
        char *contents = read_file(path);
        int ok = contents && parse_rules(contents, &active);
        free(contents);
        if (ok) return;
        free_rules(&active);
        status = "外部汇总规则无法读取或格式有误，已使用随附规则";
    }
    if (!parse_rules((const char *)xls_builtin_aggregation, &active)) {
        free_rules(&active);
        status = "随附汇总规则加载失败";
    }
}

#ifdef _WIN32
static BOOL CALLBACK init_windows(PINIT_ONCE once, PVOID param, PVOID *context)
{
    (void)once; (void)param; (void)context;
    init_rules();
    return TRUE;
}
#endif

static void ensure_rules(void)
{
#ifdef _WIN32
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    InitOnceExecuteOnce(&once, init_windows, NULL, NULL);
#else
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    (void)pthread_once(&once, init_rules);
#endif
}

int xls_rules_normalize(const char *text, char *out, size_t capacity)
{
    if (!capacity) return 0;
    out[0] = 0;
    if (!text) return 1;
    size_t length = 0;
    const unsigned char *p = (const unsigned char *)text;
    for (; *p; ++p) {
        unsigned char ch = *p;
        if (*p == 0xef && p[1] == 0xbc && p[2] >= 0x81 && p[2] <= 0xbf) { ch = (unsigned char)(p[2] - 0x60); p += 2; }
        else if (*p == 0xef && p[1] == 0xbd && p[2] >= 0x80 && p[2] <= 0x9e) { ch = (unsigned char)(p[2] - 0x20); p += 2; }
        else if (*p == 0xe3 && p[1] == 0x80 && p[2] == 0x80) { ch = ' '; p += 2; }
        else if (*p == 0xe2 && p[1] == 0x88 && p[2] == 0x92) { ch = '-'; p += 2; }
        else if (*p == 0xc2 && p[1] == 0xa0) { ch = ' '; ++p; }
        if (!length && isspace(ch)) continue;
        if (length + 1 >= capacity) { out[0] = 0; return 0; }
        out[length++] = (char)ch;
    }
    while (length && isspace((unsigned char)out[length - 1])) --length;
    out[length] = 0;
    return 1;
}

static int match_term(const char *label, const char *word, xls_rule_match_mode mode)
{
    if (mode == XLS_RULE_TERM) return xls_label_has_term(label, word);
    size_t i = 0;
    for (; label[i] && word[i]; ++i)
        if (tolower((unsigned char)label[i]) != tolower((unsigned char)word[i])) return 0;
    if (word[i]) return 0;
    if (!label[i]) return 1;
    if (mode != XLS_RULE_HEADING) return 0;
    while (isspace((unsigned char)label[i])) ++i;
    return label[i] == ':';
}

int xls_rules_match(xls_rule_group group, xls_rule_match_mode mode, const char *label)
{
    if (!label || !*label) return 0;
    ensure_rules();
    char normalized[384];
    if (!xls_rules_normalize(label, normalized, sizeof(normalized))) return 0;
    const rule_terms *terms = &active.terms[group];
    for (size_t i = 0; i < terms->count; ++i)
        if (match_term(normalized, terms->words[i], mode)) return 1;
    return 0;
}

int xls_rules_normalize_unit(const char *text, char *out, size_t capacity)
{
    if (!xls_rules_normalize(text, out, capacity)) return 0;
    ensure_rules();
    const cJSON *alias;
    cJSON_ArrayForEach(alias, active.unit_aliases) {
        if (match_term(out, alias->string, XLS_RULE_EXACT))
            return xls_rules_normalize(alias->valuestring, out, capacity);
    }
    const rule_terms *terms = &active.terms[XLS_RULE_ADDITIVE_UNIT];
    for (size_t i = 0; i < terms->count; ++i) {
        if (match_term(out, terms->words[i], XLS_RULE_EXACT))
            return xls_rules_normalize(terms->words[i], out, capacity);
    }
    return 1;
}

int xls_rules_unit_caption(const char *label, char *unit, size_t capacity)
{
    if (!capacity) return 0;
    unit[0] = 0;
    char buffer[384];
    if (!xls_rules_normalize(label, buffer, sizeof(buffer)) || !*buffer) return 0;
    ensure_rules();
    char *value = buffer;
    size_t length = strlen(buffer);
    int wrapped = (buffer[0] == '(' && buffer[length - 1] == ')')
        || (buffer[0] == '[' && buffer[length - 1] == ']');
    if (wrapped) {
        buffer[length - 1] = 0;
        value++;
        while (isspace((unsigned char)*value)) value++;
    }
    const rule_terms *terms = &active.terms[XLS_RULE_UNIT_HEADING];
    int found_heading = 0;
    for (size_t i = 0; i < terms->count; ++i) {
        const char *word = terms->words[i];
        size_t n = 0;
        while (word[n] && value[n]
            && tolower((unsigned char)value[n]) == tolower((unsigned char)word[n])) ++n;
        if (!word[n] && (value[n] == ':' || isspace((unsigned char)value[n]))) {
            found_heading = 1;
            value += n;
            while (*value == ':' || isspace((unsigned char)*value)) ++value;
            break;
        }
    }
    if (!found_heading && !wrapped) return 0;
    char *separator = strstr(value, "・");
    if (separator && xls_rules_match(XLS_RULE_RATIO, XLS_RULE_TERM, separator + strlen("・")))
        *separator = 0;
    if (!xls_rules_normalize_unit(value, unit, capacity)
        || !(xls_rules_match(XLS_RULE_ADDITIVE_UNIT, XLS_RULE_EXACT, unit)
            || xls_rules_match(XLS_RULE_UNIT_NONADDITIVE, XLS_RULE_EXACT, unit))) {
        unit[0] = 0;
        return 0;
    }
    return 1;
}

void xls_rules_set_default_path(const char *path)
{
    if (path && strlen(path) < sizeof(default_path))
        (void)snprintf(default_path, sizeof(default_path), "%s", path);
}

void xls_rules_public_hints(const char *label, char *out, size_t capacity)
{
    if (!capacity) return;
    out[0] = 0;
    if (!label || !*label) return;
    ensure_rules();
    const rule_terms *terms = &active.terms[XLS_RULE_PUBLIC_HINT];
    char normalized[384];
    if (!xls_rules_normalize(label, normalized, sizeof(normalized))) return;
    size_t used = 0;
    for (size_t i = 0; i < terms->count; ++i) {
        const char *word = terms->words[i];
        if (!match_term(normalized, word, XLS_RULE_TERM) || strstr(out, word)) continue;
        size_t length = strlen(word);
        if (used + length + (used != 0) >= capacity) break;
        if (used) out[used++] = ' ';
        memcpy(out + used, word, length + 1);
        used += length;
    }
}

const xls_rule_heuristics *xls_rules_heuristics(void) { ensure_rules(); return &active.heuristics; }
const char *xls_rules_status(void) { ensure_rules(); return status; }
const char *xls_rules_revision(void) { ensure_rules(); return active.revision; }
int xls_rules_model_fallback(int pending) { ensure_rules(); return (active.fallback & (pending ? 2u : 1u)) != 0; }

xls_rule_action xls_rules_action(unsigned int evidence)
{
    ensure_rules();
    for (size_t i = 0; i < active.decision_count; ++i) {
        const rule_decision *decision = &active.decisions[i];
        if (!decision->evidence || (evidence & decision->evidence)) return decision->action;
    }
    return XLS_RULE_REVIEW;
}
