#ifndef XLSONE_AI_CONNECTION_H
#define XLSONE_AI_CONNECTION_H
#include "ai_assist.h"
int xls_ai_connection_init(void);
void xls_ai_connection_cleanup(void);
int xls_ai_connection_post(const xls_ai_config *config, const char *body, int (*cancel)(void*), void *userdata, char **response, long *status, xls_error *error);
/* Key store methods return 0 when unavailable/denied; caller retains session key. */
int xls_ai_key_get(const xls_ai_config *config, char *key, size_t capacity);
int xls_ai_key_set(const xls_ai_config *config, const char *key);
int xls_ai_key_delete(const xls_ai_config *config);
void xls_ai_secret_clear(void *data, size_t size);
#if defined(XLSONE_AI_TESTING)
#include <curl/curl.h>
typedef CURLcode (*xls_ai_test_transport_fn)(const char*, const struct curl_slist*, const char*, size_t(*)(char*, size_t, size_t, void*), void*, long*);
extern xls_ai_test_transport_fn xls_ai_test_transport;
#endif
#endif
