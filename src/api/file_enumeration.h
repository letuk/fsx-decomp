#pragma once
#include <windows.h>
#include <stddef.h>
// Observed allocation/fields only; original structure names unproven.
struct FileEnumerationState {
    HANDLE handle;
    WIN32_FIND_DATAA current;
    int suffixSelector;
    unsigned int flags;
};
struct FileEnumerationRecord {
    char name[260];
    int suffixSelector;
    DWORD sizeLow, sizeHigh, writable;
    WORD localTime[6];
    WORD utcTime[6];
};
C_ASSERT(sizeof(WIN32_FIND_DATAA) == 320);
C_ASSERT(offsetof(FileEnumerationState, current) == 4);
C_ASSERT(offsetof(FileEnumerationState, suffixSelector) == 0x144);
C_ASSERT(offsetof(FileEnumerationState, flags) == 0x148);
C_ASSERT(sizeof(FileEnumerationState) == 0x14c);
C_ASSERT(offsetof(FileEnumerationRecord, suffixSelector) == 0x104);
C_ASSERT(offsetof(FileEnumerationRecord, localTime) == 0x114);
C_ASSERT(offsetof(FileEnumerationRecord, utcTime) == 0x120);
C_ASSERT(sizeof(FileEnumerationRecord) == 0x12c);
extern "C" int __stdcall OpenFileEnumeration(FileEnumerationState**, const char*, const char*, int);
extern "C" int __stdcall NextFileEnumeration(FileEnumerationState*, FileEnumerationRecord*);
extern "C" int __stdcall CloseFileEnumeration(FileEnumerationState**);
