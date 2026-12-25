#pragma once
#include <stddef.h>
#include <stdarg.h>
typedef struct FILE_ FILE;
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#ifdef __cplusplus
extern "C" {
#endif
extern FILE*stderr,*stdout,*stdin;int printf(const char*,...);int fprintf(FILE*,const char*,...);int snprintf(char*,size_t,const char*,...);int sprintf(char*,const char*,...);int vsnprintf(char*,size_t,const char*,va_list);int sscanf(const char*,const char*,...);FILE*fopen(const char*,const char*);int fclose(FILE*);size_t fread(void*,size_t,size_t,FILE*);size_t fwrite(const void*,size_t,size_t,FILE*);int fseek(FILE*,long,int);long ftell(FILE*);int fflush(FILE*);int fputs(const char*,FILE*);int puts(const char*);int vfprintf(FILE*,const char*,va_list);int remove(const char*);int fputc(int,FILE*);int fgetc(FILE*);int vprintf(const char*,va_list);int vsprintf(char*,const char*,va_list);int putchar(int);int getc(FILE*);int ungetc(int,FILE*);void rewind(FILE*);int feof(FILE*);int ferror(FILE*);char*fgets(char*,int,FILE*);
#ifdef __cplusplus
}
#endif
