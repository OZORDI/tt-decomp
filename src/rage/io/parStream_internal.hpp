/**
 * parStream_internal.hpp — C helpers used by the parameter streams
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include "rage/parStream.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Forward declarations for external C functions used by parStreamOutXml
extern "C" void fiAsciiTokenizer_FlushBuffer(void* file, int flags);
extern "C" bool fiAsciiTokenizer_BeginElement(void* stream, const char* name, int isArray);
extern "C" void parStreamOutXml_WriteFormatted(void* file, const char* fmt, int32_t value);
extern "C" void parStreamOutXml_FormatToBuffer(void* outBuf, const char* fmt, ...);  // 2A70 (vsnprintf)
extern "C" void util_WriteBytes(void* file, const void* data, uint32_t size);  // 39B0
extern "C" int  fiBinTokenizer_3D50_w(void* file, const void* data, int count);  // 3D50 — big-endian uint16 vector writer
extern "C" void util_WriteIndentation(void* self, int depth);  // B870
extern "C" void fiAsciiTokenizer_CloseElement(void* self);  // B708
extern "C" void fiAsciiTokenizer_WriteChar(void* fileHandle, int charCode);

// Forward declarations for external C functions used by parStreamOutRbf
extern "C" void util_WriteBytes(void* file, const void* data, uint32_t size);
extern "C" void util_WriteUint32Array(void* file, const uint32_t* data, uint32_t count);
extern "C" void rage_SeekFile(void* file, uint32_t pos);  // 3AC8
extern "C" void parStreamOutRbf_FlushPending(void* self);  // CE58_gen
extern "C" void parStreamOutRbf_WriteFieldHeader(void* self, uint32_t fieldType, const char* fieldName);  // D128
extern "C" void parStreamOutRbf_WriteData(void* self, const void* data, uint32_t size, uint32_t dataType);  // CED0
extern "C" uint32_t rage_HashString(const char* str);  // DA60
extern "C" void* rage_FindMember(void* structure, const char* name);  // 97A8
extern "C" bool parStreamInXml_ReadElement(void* self, const char* name);  // A8E8
extern "C" bool parStreamInXml_ProcessFormat(void* self, const char* fmt, void* outBuf);  // 9920
extern "C" int parStreamInXml_ReadArrayData(void* self, const char* name, uint32_t* count, uint32_t dataType);  // A3A0
extern "C" void parStreamInXml_SkipUntilChar(void* self, const char* pattern);  // 9B38
extern "C" bool parStreamInXml_ExpectChar(void* self, int ch, int pushBack);  // 9890
