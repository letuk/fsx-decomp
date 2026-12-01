#pragma once
#include "file_enumeration.h"

// Reconstructed minimum layouts, not original declarations. Record bytes are
// modified by 2014420b; offset0xe is a cached name length, not a disk-field claim.
#pragma pack(push, 1)
struct CabHeaderObserved36 {
    char signature[4];
    BYTE unknown04[4];
    DWORD cabinetSize;
    BYTE unknown0c[4];
    DWORD entryOffset;
    BYTE unknown14[8];
    WORD entryCount, flags;
    BYTE unknown20[4];
};
struct AlternateEnumerationEntry {
    DWORD sizeLow;
    BYTE unknown04[6];
    WORD dosDate, dosTime, nameLength;
    char name[1];
};
#pragma pack(pop)
C_ASSERT(sizeof(CabHeaderObserved36) == 0x24);
C_ASSERT(offsetof(CabHeaderObserved36, cabinetSize) == 8);
C_ASSERT(offsetof(CabHeaderObserved36, entryOffset) == 0x10);
C_ASSERT(offsetof(CabHeaderObserved36, entryCount) == 0x1c);
C_ASSERT(offsetof(CabHeaderObserved36, flags) == 0x1e);
struct AlternateEnumerationOwner {
    AlternateEnumerationOwner* next;
    DWORD lastUseValue;
    DWORD fileTimeLow, fileTimeHigh;
    char path[260];
    void* image;
    int entryCount;
    AlternateEnumerationEntry* firstEntry;
    AlternateEnumerationEntry* lastExactEntry;
};
struct AlternateEnumerationCursor {
    AlternateEnumerationOwner* owner;
    int index;
    AlternateEnumerationEntry* entry;
    char directory[260], stem[260], extension[260];
};
C_ASSERT(offsetof(AlternateEnumerationEntry, dosDate) == 0xa);
C_ASSERT(offsetof(AlternateEnumerationEntry, nameLength) == 0xe);
C_ASSERT(offsetof(AlternateEnumerationEntry, name) == 0x10);
C_ASSERT(offsetof(AlternateEnumerationOwner, firstEntry) == 0x11c);
C_ASSERT(offsetof(AlternateEnumerationOwner, lastExactEntry) == 0x120);
C_ASSERT(offsetof(AlternateEnumerationOwner, path) == 0x10);
C_ASSERT(offsetof(AlternateEnumerationOwner, image) == 0x114);
C_ASSERT(sizeof(AlternateEnumerationOwner) == 0x124);
C_ASSERT(offsetof(AlternateEnumerationCursor, directory) == 0xc);
C_ASSERT(offsetof(AlternateEnumerationCursor, extension) == 0x214);
C_ASSERT(sizeof(AlternateEnumerationCursor) == 0x318);

// Source-level argument lists; original ESI/EDI/EAX contracts are unresolved.
extern "C" int __stdcall NextAlternateEnumerationSourceBoundary(void*, void*, WIN32_FIND_DATAA*);
extern "C" HANDLE __stdcall OpenAlternateEnumerationSourceBoundary(const char*, WIN32_FIND_DATAA*);
extern "C" AlternateEnumerationOwner* __stdcall ResolveAlternateEnumerationOwner(const char*, char*);
extern "C" AlternateEnumerationEntry* __stdcall FindCabOwnerEntrySource(
    AlternateEnumerationOwner*, const char*, DWORD*);
