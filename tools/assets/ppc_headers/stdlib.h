#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void*bsearch(const void*,const void*,size_t,size_t,int(*)(const void*,const void*));void*malloc(size_t);int posix_memalign(void**,size_t,size_t);int system(const char*);int rand(void);void srand(unsigned);void free(void*);void*calloc(size_t,size_t);void*realloc(void*,size_t);void abort(void) __attribute__((noreturn));void exit(int) __attribute__((noreturn));double atof(const char*);int atoi(const char*);long strtol(const char*,char**,int);unsigned long strtoul(const char*,char**,int);double strtod(const char*,char**);float strtof(const char*,char**);int abs(int);int atexit(void(*)(void));void qsort(void*,size_t,size_t,int(*)(const void*,const void*));
#ifdef __cplusplus
}
#endif
