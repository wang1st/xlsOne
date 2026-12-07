#include "ai_connection.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int cancelled(void *p)
{
    (void)p;
    return 1;
}

/* Exercise the production header builder, status handling and bounded receiver. */
static int fixture_mode, calls, expect_auth;
static CURLcode injected_response(const char *url, const struct curl_slist *headers,
    const char *body, size_t (*write_body)(char *,size_t,size_t,void *), void *data, long *status)
{
    ++calls;
    int authorization = 0;
    for (const struct curl_slist *p = headers; p; p = p->next)
        if (!strcmp(p->data, "Authorization: Bearer test-secret")) authorization++;
    if (authorization != expect_auth || !strstr(url, "/chat/completions") || strcmp(body,"{}"))
        return CURLE_BAD_FUNCTION_ARGUMENT;
    *status = 200;
    if (fixture_mode >= 300) { *status = fixture_mode; return CURLE_OK; }
    if (fixture_mode == 1) return CURLE_OPERATION_TIMEDOUT;
    if (fixture_mode == 2) return CURLE_ABORTED_BY_CALLBACK;
    if (fixture_mode == 3) {
        size_t limit = 4u * 1024u * 1024u;
        char *bytes = malloc(limit); if (!bytes) return CURLE_OUT_OF_MEMORY;
        memset(bytes,'x',limit);
        size_t first = write_body(bytes,1,limit,data);
        size_t overflow = write_body(bytes,1,1,data); free(bytes);
        return first == limit && overflow == 0 ? CURLE_WRITE_ERROR : CURLE_BAD_FUNCTION_ARGUMENT;
    }
    char response[] = "{\"fixture\":true}";
    return write_body(response,1,strlen(response),data) == strlen(response) ? CURLE_OK : CURLE_WRITE_ERROR;
}
static int test_injected_failures(xls_ai_config *config)
{
    const int cases[] = {301,302,307,308,401,403,429,500,503,1,2,3};
    xls_ai_test_transport = injected_response; expect_auth = 1;
    for (size_t i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
        fixture_mode = cases[i]; calls = 0; char *response = NULL; long status = 0; xls_error error;
        if (xls_ai_connection_post(config,"{}",NULL,NULL,&response,&status,&error) || response || calls != 1 || error.code == XLS_OK || strstr(error.message,"test-secret")) {
            fprintf(stderr,"transport failure mode %d was not handled\n",fixture_mode); free(response); return 1;
        }
    }
    fixture_mode = 0; config->api_key[0] = 0; expect_auth = 0;
    char *response = NULL; long status = 0; xls_error error;
    int ok = xls_ai_connection_post(config,"{}",NULL,NULL,&response,&status,&error);
    int valid = ok && status == 200 && response && strstr(response,"fixture"); free(response);
    xls_ai_test_transport = NULL;
    return !valid;
}

int main(int argc, char**argv)
{
    xls_ai_config c;
    xls_ai_config_default(&c);
    c.local = 1;
    strcpy(c.base_url, argc>1?argv[1]:"http://127.0.0.1:1/v1");
    strcpy(c.model, "fixture");
    strcpy(c.api_key, "test-secret");
    char*r = NULL;
    long status = 0;
    xls_error e;
    if(xls_ai_connection_post(&c, "{}", cancelled, NULL, &r, &status, &e) || r)return 1;
    if(argc>2)
    {
        if(xls_ai_connection_post(&c, "{}", NULL, NULL, &r, &status, &e) || r)return 4;
        return 0;
    }
    if(argc>1)
    {
        if(!xls_ai_connection_post(&c, "{\"fixture\":true}", NULL, NULL, &r, &status, &e))
        {
            fprintf(stderr, "%s\n", e.message);
            return 2;
        }
        if(status != 200 || !strstr(r, "fixture"))
        {
            free(r);
            return 3;
        }
        free(r);
    }
    if (argc == 1 && test_injected_failures(&c)) return 5;
    puts("AI transport contracts passed");
    return 0;
}
