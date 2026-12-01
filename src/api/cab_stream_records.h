#pragma once
#include "cab_stream.h"
// Reconstructed observed storage, not original classes or full interfaces.
struct CabFileStreamObserved276 {
    const CabStreamVTableObserved* vtable;
    LONG references;
    HANDLE file;
    DWORD mode;
    char path[260];
};
struct CabWrappedStreamObserved48 {
    const CabStreamVTableObserved* vtable;
    LONG references;
    void* data;
    DWORD bufferStart, bufferValidBytes, capacity, flags;
    CabStreamSource* underlying;
    DWORD baseOffset, length, position, bufferFromPool;
};
C_ASSERT(sizeof(CabFileStreamObserved276) == 0x114);
C_ASSERT(sizeof(CabWrappedStreamObserved48) == 0x30);
C_ASSERT(offsetof(CabWrappedStreamObserved48, underlying) == 0x1c);
C_ASSERT(offsetof(CabWrappedStreamObserved48, position) == 0x28);
extern const CabStreamVTableObserved g_cabFileStreamVTable;
extern const CabStreamVTableObserved g_cabWrappedStreamVTable;
