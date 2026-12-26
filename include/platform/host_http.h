/**
 * host_http.h - requests to a web server
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The client for the online service (src/xam/live) is the only user.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hostHttpRequest {
    const char* m_method;
    const char* m_url;                  /* http:// or https:// */
    const char* m_token;                /* for "Authorization: Bearer"; NULL without */
    const char* m_body;                 /* JSON; NULL without */
    uint32_t m_timeoutMs;
    bool (*m_isCancelled)(void* context);   /* asked about ten times per second; may be NULL */
    void* m_context;
} hostHttpRequest;

/**
 * Waits for the answer, in any thread but the first. Returns the status, or 0 if there was no answer. `*body` is text from
 * malloc, or NULL.
 */
int hostHttp_Send(const hostHttpRequest* request, char** body);

#ifdef __cplusplus
}
#endif
