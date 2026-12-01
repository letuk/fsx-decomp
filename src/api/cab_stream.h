#pragma once
#include <windows.h>
#include <stddef.h>
struct CabStreamSource;
struct CabStreamStatObserved72 {
    LPWSTR name;
    DWORD type;
    ULARGE_INTEGER size;
    FILETIME modified, created, accessed;
    DWORD mode;
    BYTE unknown2c[0x1c];
};
struct CabStreamVTableObserved {
    int (__stdcall *query)(CabStreamSource*, const void*, CabStreamSource**);
    ULONG (__stdcall *addReference)(CabStreamSource*);
    ULONG (__stdcall *release)(CabStreamSource*);
    int (__stdcall *read)(CabStreamSource*, void*, DWORD, DWORD*);
    int (__stdcall *write)(CabStreamSource*, const void*, DWORD, DWORD*);
    int (__stdcall *seek)(CabStreamSource*, DWORD, DWORD, DWORD, void*);
    void* unknown18;
    int (__stdcall *copyTo)(CabStreamSource*, CabStreamSource*, DWORD, DWORD,
        ULARGE_INTEGER*, ULARGE_INTEGER*);
    void* unknown20[4];
    int (__stdcall *stat)(CabStreamSource*, CabStreamStatObserved72*, DWORD);
    int (__stdcall *clone)(CabStreamSource*, CabStreamSource**);
};
struct CabStreamSource { const CabStreamVTableObserved* vtable; };
C_ASSERT(sizeof(CabStreamVTableObserved) == 56);
C_ASSERT(offsetof(CabStreamVTableObserved, release) == 8);
C_ASSERT(offsetof(CabStreamVTableObserved, read) == 0xc);
C_ASSERT(offsetof(CabStreamVTableObserved, seek) == 0x14);
C_ASSERT(offsetof(CabStreamVTableObserved, copyTo) == 0x1c);
C_ASSERT(offsetof(CabStreamVTableObserved, stat) == 0x30);
C_ASSERT(sizeof(CabStreamStatObserved72) == 72);
C_ASSERT(offsetof(CabStreamStatObserved72, modified) == 0x10);
C_ASSERT(offsetof(CabStreamStatObserved72, created) == 0x18);
C_ASSERT(offsetof(CabStreamStatObserved72, accessed) == 0x20);
// Observed prefix/slots only, not original names or complete interface recovery.
extern "C" CabStreamSource* __stdcall OpenCabFileStreamSource(const char*, DWORD, DWORD, void*, DWORD, DWORD, HANDLE);
extern "C" CabStreamSource* __stdcall OpenCabEntryStream(const char*);
extern "C" CabStreamSource* __stdcall WrapCabStreamSource(DWORD, DWORD, DWORD, DWORD, CabStreamSource*, DWORD);
extern "C" int __stdcall ReleaseCabStream(CabStreamSource*);
extern "C" int __stdcall ReadCabStream(CabStreamSource*, void*, DWORD, DWORD*);
extern "C" int __stdcall SeekCabStream(CabStreamSource*, DWORD, DWORD);
extern "C" int __stdcall ReadCabStreamTimes(CabStreamSource*, FILETIME*, FILETIME*, FILETIME*);
