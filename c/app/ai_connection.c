#include "ai_connection.h"
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#elif defined(_WIN32)
#include <windows.h>
#include <wincred.h>
#endif
#if defined(XLSONE_AI_TESTING)
xls_ai_test_transport_fn xls_ai_test_transport = NULL;
#endif
#define RESPONSE_LIMIT (4u*1024u*1024u)
typedef struct transfer
{
    char *body;
    size_t size;
    int(*cancel)(void*);
    void *userdata;
} transfer;
void xls_ai_secret_clear(void*p, size_t n)
{
    volatile unsigned char*v = p;
    while(n--)*v++ = 0;
}

int xls_ai_connection_init(void)
{
    return curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
}

void xls_ai_connection_cleanup(void)
{
    curl_global_cleanup();
}

static size_t receive(char*p, size_t a, size_t b, void*data)
{
    transfer*t = data;
    if(a && b>RESPONSE_LIMIT/a)return 0;
    size_t n = a*b;
    if(n>RESPONSE_LIMIT-t->size)return 0;
    char*v = realloc(t->body, t->size+n+1);
    if(!v)return 0;
    t->body = v;
    memcpy(v+t->size, p, n);
    t->size += n;
    v[t->size] = 0;
    return n;
}

static int progress(void*data, curl_off_t total, curl_off_t now, curl_off_t utotal, curl_off_t unow)
{
    (void)total;
    (void)now;
    (void)utotal;
    (void)unow;
    transfer*t = data;
    return t->cancel && t->cancel(t->userdata);
}

int xls_ai_connection_post(const xls_ai_config*c, const char*body, int(*cancel)(void*), void*userdata, char**response, long*status, xls_error*e)
{
    *response = NULL;
    *status = 0;
    if(!xls_ai_config_validate(c, e))return 0;
    if(cancel && cancel(userdata))
    {
        e->code = XLS_ERROR_ARGUMENT;
        (void)snprintf(e->message, sizeof(e->message), "AI 任务已取消");
        return 0;
    }
    char url[1200],
    auth[560];
    size_t n = strlen(c->base_url);
    while(n && c->base_url[n-1] == '/')n--;
    (void)snprintf(url, sizeof(url), "%.*s/chat/completions", (int)n, c->base_url);
    transfer t =
    {
        0
    };
    t.cancel = cancel;
    t.userdata = userdata;
    CURL*h = curl_easy_init();
    if(!h)return 0;
    struct curl_slist*headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if(c->api_key[0])
    {
        (void)snprintf(auth, sizeof(auth), "Authorization: Bearer %s", c->api_key);
        struct curl_slist*next = curl_slist_append(headers, auth);
        xls_ai_secret_clear(auth, sizeof(auth));
        if(!next)
        {
            curl_slist_free_all(headers);
            curl_easy_cleanup(h);
            return 0;
        }
        headers = next;
    }
    curl_easy_setopt(h, CURLOPT_URL, url);
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(h, CURLOPT_POSTFIELDS, body);
    curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE, (long)strlen(body));
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 0L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 90L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &t);
    curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, progress);
    curl_easy_setopt(h, CURLOPT_XFERINFODATA, &t);
    curl_easy_setopt(h, CURLOPT_NETRC, CURL_NETRC_IGNORED);
    /* Never forward credentials via redirects; local service bypasses ambient proxy. */
    if(xls_ai_endpoint_private(c->base_url))curl_easy_setopt(h, CURLOPT_PROXY, "");
    CURLcode rc;
#if defined(XLSONE_AI_TESTING)
    if(xls_ai_test_transport)rc = xls_ai_test_transport(url, headers, body, receive, &t, status);
    else
#endif
    {
        rc = curl_easy_perform(h);
        curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, status);
    }
    curl_easy_cleanup(h);
    for(struct curl_slist*p = headers; p; p = p->next)if(p->data)xls_ai_secret_clear(p->data, strlen(p->data));
    curl_slist_free_all(headers);
    if(rc != CURLE_OK || *status<200 || *status >= 300)
    {
        free(t.body);
        e->code = XLS_ERROR_IO;
        const char*message = rc == CURLE_ABORTED_BY_CALLBACK?"AI 任务已取消":rc == CURLE_OPERATION_TIMEDOUT?"模型服务超时，已保留原结果":*status == 401 || *status == 403?"模型服务认证失败，请检查 API Key":*status == 404?"模型服务未找到，请检查地址和模型名称":*status == 429?"模型服务请求限流，请稍后重试":*status >= 300 && *status<400?"服务返回重定向，请检查服务地址":"模型服务连接失败或返回过大，已保留原结果";
        (void)snprintf(e->message, sizeof(e->message), "%s", message);
        return 0;
    }
    if(!t.body)
    {
        t.body = calloc(1, 1);
        if(!t.body)return 0;
    }
    *response = t.body;
    xls_error_clear(e);
    return 1;
}

#if defined(__APPLE__)
static CFMutableDictionaryRef key_query(const xls_ai_config*c)
{
    char account[1400];
    (void)snprintf(account, sizeof(account), "%zu:%s|%zu:%s", strlen(c->base_url), c->base_url, strlen(c->model), c->model);
    CFStringRef name = CFStringCreateWithCString(NULL, account, kCFStringEncodingUTF8);
    if(!name)return NULL;
    CFMutableDictionaryRef q = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if(q)
    {
        CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(q, kSecAttrService, CFSTR("cn.z-pulse.xlsone.ai"));
        CFDictionarySetValue(q, kSecAttrAccount, name);
    }
    CFRelease(name);
    return q;
}

int xls_ai_key_get(const xls_ai_config*c, char*key, size_t cap)
{
    key[0] = 0;
    CFMutableDictionaryRef q = key_query(c);
    if(!q)return 0;
    CFDictionarySetValue(q, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(q, kSecMatchLimit, kSecMatchLimitOne);
    /* Loading preferences must not wait for a keychain dialog at startup. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    /* C-only compatibility API; the replacement requires an Objective-C LAContext. */
    CFDictionarySetValue(q, kSecUseAuthenticationUI, kSecUseAuthenticationUIFail);
#pragma clang diagnostic pop
    CFTypeRef result = NULL;
    OSStatus rc = SecItemCopyMatching(q, &result);
    CFRelease(q);
    if(rc != errSecSuccess || !result)return 0;
    CFDataRef data = (CFDataRef)result;
    CFIndex n = CFDataGetLength(data);
    int ok = n >= 0 && (size_t)n<cap;
    if(ok)
    {
        memcpy(key, CFDataGetBytePtr(data), (size_t)n);
        key[n] = 0;
    }
    CFRelease(data);
    return ok;
}

int xls_ai_key_delete(const xls_ai_config*c)
{
    CFMutableDictionaryRef q = key_query(c);
    if(!q)return 0;
    OSStatus rc = SecItemDelete(q);
    CFRelease(q);
    return rc == errSecSuccess || rc == errSecItemNotFound;
}

int xls_ai_key_set(const xls_ai_config*c, const char*key)
{
    if(!key[0])return xls_ai_key_delete(c);
    CFMutableDictionaryRef q = key_query(c);
    if(!q)return 0;
    CFDataRef data = CFDataCreate(NULL, (const UInt8*)key, (CFIndex)strlen(key));
    if(!data)
    {
        CFRelease(q);
        return 0;
    }
    CFDictionaryRef attrs = CFDictionaryCreate(NULL, (const void*[])
    {
        kSecValueData
    }, (const void*[])
    {
        data
    }, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!attrs) { CFRelease(data); CFRelease(q); return 0; }
    OSStatus rc = SecItemUpdate(q, attrs);
    CFRelease(attrs);
    if(rc == errSecItemNotFound)
    {
        CFDictionarySetValue(q, kSecValueData, data);
        rc = SecItemAdd(q, NULL);
    }
    CFRelease(data);
    CFRelease(q);
    return rc == errSecSuccess;
}

#elif defined(_WIN32)
static void key_name(const xls_ai_config*c, char*name, size_t cap)
{
    /* ASCII target avoids locale encoding of endpoint/model. */
    unsigned long long h = 1469598103934665603ULL;
    const char*parts[] =
    {
        c->base_url,
        "|",
        c->model
    };
    for(size_t i = 0; i<3; i++)for(const unsigned char*p = (const unsigned char*)parts[i]; *p; p++)
    {
        h^= *p;
        h *= 1099511628211ULL;
    }
    (void)snprintf(name, cap, "xlsOne.AI.%016llx", h);
}

int xls_ai_key_get(const xls_ai_config*c, char*key, size_t cap)
{
    char name[96];
    key_name(c, name, sizeof(name));
    PCREDENTIALA cred = NULL;
    key[0] = 0;
    if(!CredReadA(name, CRED_TYPE_GENERIC, 0, &cred))return 0;
    int ok = cred->CredentialBlobSize<cap;
    if(ok)
    {
        memcpy(key, cred->CredentialBlob, cred->CredentialBlobSize);
        key[cred->CredentialBlobSize] = 0;
    }
    CredFree(cred);
    return ok;
}

int xls_ai_key_delete(const xls_ai_config*c)
{
    char name[96];
    key_name(c, name, sizeof(name));
    return CredDeleteA(name, CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
}

int xls_ai_key_set(const xls_ai_config*c, const char*key)
{
    if(!key[0])return xls_ai_key_delete(c);
    char name[96];
    key_name(c, name, sizeof(name));
    CREDENTIALA cred =
    {
        0
    };
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = name;
    cred.CredentialBlob = (LPBYTE)key;
    cred.CredentialBlobSize = (DWORD)strlen(key);
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    return CredWriteA(&cred, 0) != 0;
}

#else
int xls_ai_key_get(const xls_ai_config*c, char*key, size_t cap)
{
    (void)c;
    (void)cap;
    key[0] = 0;
    return 0;
}

int xls_ai_key_set(const xls_ai_config*c, const char*key)
{
    (void)c;
    (void)key;
    return 0;
}

int xls_ai_key_delete(const xls_ai_config*c)
{
    (void)c;
    return 1;
}

#endif
