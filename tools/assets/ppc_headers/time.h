#pragma once
typedef long time_t;typedef long clock_t;struct timespec{time_t tv_sec;long tv_nsec;};struct tm{int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst;};
#define CLOCK_MONOTONIC 1
#define CLOCK_REALTIME 0
#ifdef __cplusplus
extern "C" {
#endif
time_t time(time_t*);clock_t clock(void);int clock_gettime(int,struct timespec*);struct tm*localtime(const time_t*);struct tm*gmtime(const time_t*);int nanosleep(const struct timespec*,struct timespec*);
#ifdef __cplusplus
}
#endif
