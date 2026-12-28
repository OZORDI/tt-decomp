/**
 * host_http.c - requests to a web server with libcurl
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Without libcurl there is no online service.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_http.h"

#if TT_HAS_LIBCURL

#include <curl/curl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Answer {
    char* m_text;
    size_t m_size;
} Answer;

static size_t Receive(char* data, size_t size, size_t count, void* context)
{
    enum { kMostAnswer = 512 * 1024 };     /* the server is not trusted */

    Answer* const answer = (Answer*)context;
    if (answer->m_size + size * count > kMostAnswer) {
        return 0;
    }
    char* const text = (char*)realloc(answer->m_text, answer->m_size + size * count + 1);
    if (text == NULL) {
        return 0;
    }
    memcpy(text + answer->m_size, data, size * count);
    answer->m_text = text;
    answer->m_size += size * count;
    text[answer->m_size] = '\0';
    return size * count;
}

static int CheckCancelled(void* context, curl_off_t downTotal, curl_off_t down, curl_off_t upTotal, curl_off_t up)
{
    const hostHttpRequest* const request = (const hostHttpRequest*)context;
    (void)downTotal;
    (void)down;
    (void)upTotal;
    (void)up;
    return request->m_isCancelled != NULL && request->m_isCancelled(request->m_context);
}

static void StartLibrary(void)
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

int hostHttp_Send(const hostHttpRequest* request, char** body)
{
    static pthread_once_t s_once = PTHREAD_ONCE_INIT;
    pthread_once(&s_once, StartLibrary);

    *body = NULL;
    CURL* const curl = curl_easy_init();
    if (curl == NULL) {
        return 0;
    }
    Answer answer = {NULL, 0};
    struct curl_slist* headers = NULL;
    char header[512];
    if (request->m_token != NULL) {
        snprintf(header, sizeof(header), "Authorization: Bearer %s", request->m_token);
        headers = curl_slist_append(headers, header);
    }
    if (request->m_body != NULL) {
        headers = curl_slist_append(headers, "Content-Type: application/json");
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request->m_body);
    }
    curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, request->m_method);
    curl_easy_setopt(curl, CURLOPT_URL, request->m_url);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "TableTennis");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (long)request->m_timeoutMs);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, Receive);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &answer);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CheckCancelled);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, request);
    long status = 0;
    if (curl_easy_perform(curl) == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        *body = answer.m_text;
    } else {
        free(answer.m_text);
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return (int)status;
}

#else

#include "platform/host_log.h"

int hostHttp_Send(const hostHttpRequest* request, char** body)
{
    HOST_NOT_IMPLEMENTED("the online service: this program was built without libcurl");
    (void)request;
    *body = NULL;
    return 0;
}

#endif

#endif
