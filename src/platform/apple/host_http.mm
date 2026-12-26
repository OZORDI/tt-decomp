/**
 * host_http.mm — requests to a web server with NSURLSession
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_http.h"

#include <cstdlib>
#include <cstring>

#import <Foundation/Foundation.h>

namespace {

NSURLSession* GetSession() {
    static NSURLSession* s_session = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSURLSessionConfiguration* const configuration = NSURLSessionConfiguration.ephemeralSessionConfiguration;
        configuration.HTTPMaximumConnectionsPerHost = 8;    // one of them waits for events all the time
        configuration.HTTPShouldSetCookies = NO;
        configuration.URLCache = nil;
        s_session = [NSURLSession sessionWithConfiguration:configuration];
    });
    return s_session;
}

}  // namespace

int hostHttp_Send(const hostHttpRequest* pRequest, char** ppBody) {
    *ppBody = nullptr;
    @autoreleasepool {
        NSURL* const url = [NSURL URLWithString:@(pRequest->m_url)];
        if (url == nil || url.host.length == 0) {
            return 0;
        }
        const NSTimeInterval timeout = pRequest->m_timeoutMs / 1000.0;
        NSMutableURLRequest* const request = [NSMutableURLRequest requestWithURL:url
                                                                     cachePolicy:NSURLRequestReloadIgnoringLocalCacheData
                                                                 timeoutInterval:timeout];
        request.HTTPMethod = @(pRequest->m_method);
        [request setValue:@"TableTennis" forHTTPHeaderField:@"User-Agent"];
        if (pRequest->m_token != nullptr) {
            [request setValue:[@"Bearer " stringByAppendingString:@(pRequest->m_token)] forHTTPHeaderField:@"Authorization"];
        }
        if (pRequest->m_body != nullptr) {
            [request setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
            request.HTTPBody = [NSData dataWithBytes:pRequest->m_body length:std::strlen(pRequest->m_body)];
        }

        __block NSInteger status = 0;
        __block NSData* answer = nil;
        const dispatch_semaphore_t isDone = dispatch_semaphore_create(0);
        NSURLSessionDataTask* const task =
            [GetSession() dataTaskWithRequest:request
                            completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
                                if (error == nil && [response isKindOfClass:NSHTTPURLResponse.class]) {
                                    status = static_cast<NSHTTPURLResponse*>(response).statusCode;
                                    answer = data;
                                }
                                dispatch_semaphore_signal(isDone);
                            }];
        [task resume];
        // timeoutInterval counts only the time without data, so the whole time is measured here.
        const NSTimeInterval start = NSProcessInfo.processInfo.systemUptime;
        while (dispatch_semaphore_wait(isDone, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 10)) != 0) {
            const bool isLate = NSProcessInfo.processInfo.systemUptime - start > timeout;
            if (isLate || (pRequest->m_isCancelled != nullptr && pRequest->m_isCancelled(pRequest->m_context))) {
                [task cancel];
                dispatch_semaphore_wait(isDone, DISPATCH_TIME_FOREVER);
                return 0;
            }
        }
        if (status != 0) {
            *ppBody = static_cast<char*>(std::calloc(answer.length + 1, 1));
            if (*ppBody != nullptr && answer.length > 0) {
                std::memcpy(*ppBody, answer.bytes, answer.length);
            }
        }
        return static_cast<int>(status);
    }
}

#endif  // TT_PLATFORM_APPLE
