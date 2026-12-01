#include "cab_stream.h"
#include "heap_boundary.h"
#include <stdlib.h>

extern "C" __declspec(dllimport) BOOL WINAPI InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION, DWORD);

struct FileStreamCacheEntry {
    FileStreamCacheEntry* next;
    DWORD hits;
    DWORD lastUse;
    CabStreamSource* stream;
    char path[260];
};
C_ASSERT(sizeof(FileStreamCacheEntry) == 0x114);
C_ASSERT(offsetof(FileStreamCacheEntry, path) == 0x10);

extern "C" {
CRITICAL_SECTION g_fileStreamCacheLock; // 2020e284
FileStreamCacheEntry* g_fileStreamCacheHead; // 2020d8cc
}
extern int g_factoryZeroInitializeBoundary; // 2020d8ec
extern "C" DWORD __cdecl ReadCabOwnerUseValue(); // 2012de9b
extern "C" int __stdcall ResolvePath(char*, unsigned int, const char*, int);

// 201eef1c and 201ee73a. CRT placement remains a separate link step.
extern "C" void __cdecl DeleteFileStreamCacheLock()
{
    DeleteCriticalSection(&g_fileStreamCacheLock);
}

extern "C" void __cdecl RegisterFileStreamCache()
{
    InitializeCriticalSectionAndSpinCount(&g_fileStreamCacheLock, 100);
    atexit(DeleteFileStreamCacheLock);
}

// 20144003: original output in ECX. Return reports a cache hit independently
// of the Clone status. A failed path resolution can leave the key unwritten.
extern "C" int __stdcall FindCachedFileStreamSource(CabStreamSource** output, const char* path)
{
    char key[260];
    ResolvePath(key, sizeof(key), path, 0);
    EnterCriticalSection(&g_fileStreamCacheLock);
    int found = 0;
    FileStreamCacheEntry* previous = NULL;
    for (FileStreamCacheEntry* entry = g_fileStreamCacheHead;
        entry != NULL; entry = entry->next) {
        if (lstrcmpiA(entry->path, key) == 0) {
            found = 1;
            ++entry->hits;
            entry->lastUse = ReadCabOwnerUseValue();
            if (previous != NULL) {
                previous->next = entry->next;
                entry->next = g_fileStreamCacheHead;
                g_fileStreamCacheHead = entry;
            }
            if (output != NULL) entry->stream->vtable->clone(entry->stream, output);
            break;
        }
        previous = entry;
    }
    LeaveCriticalSection(&g_fileStreamCacheLock);
    return found;
}

// 201441a4: original entry in ESI. The caller frees the detached record.
extern "C" void __stdcall DetachFileStreamCacheEntry(FileStreamCacheEntry* entry)
{
    entry->stream->vtable->release(entry->stream);
    entry->stream = NULL;
    EnterCriticalSection(&g_fileStreamCacheLock);
    FileStreamCacheEntry** link = &g_fileStreamCacheHead;
    while (*link != NULL && *link != entry) link = &(*link)->next;
    if (*link == entry) *link = entry->next;
    LeaveCriticalSection(&g_fileStreamCacheLock);
}

// 201440cc: snapshot next before calling the stream and before detaching.
extern "C" void __stdcall PruneFileStreamCache(DWORD now)
{
    EnterCriticalSection(&g_fileStreamCacheLock);
    DWORD rank = 0;
    FileStreamCacheEntry* entry = g_fileStreamCacheHead;
    while (entry != NULL) {
        FileStreamCacheEntry* next = entry->next;
        ++rank;
        if (now - entry->lastUse > 300000 || rank > 5) {
            CabStreamSource* stream = entry->stream;
            stream->vtable->addReference(stream);
            if (stream->vtable->release(stream) == 1) {
                DetachFileStreamCacheEntry(entry);
                HeapFree(g_privateHeap, 0, entry);
            }
        }
        entry = next;
    }
    LeaveCriticalSection(&g_fileStreamCacheLock);
}

// 20144152: original entry in ESI, stream in EDI and path in EAX.
extern "C" FileStreamCacheEntry* __stdcall LinkFileStreamCacheEntry(
    FileStreamCacheEntry* entry, CabStreamSource* stream, const char* path)
{
    ResolvePath(entry->path, sizeof(entry->path), path, 0);
    stream->vtable->addReference(stream);
    entry->stream = stream;
    entry->hits = 0;
    entry->lastUse = ReadCabOwnerUseValue();
    EnterCriticalSection(&g_fileStreamCacheLock);
    entry->next = g_fileStreamCacheHead;
    g_fileStreamCacheHead = entry;
    LeaveCriticalSection(&g_fileStreamCacheLock);
    return entry;
}

// 20143f76: original stream in EAX. A valid miss returns one even if
// allocation returns NULL after the original termination path.
extern "C" int __stdcall RememberFileStreamSource(CabStreamSource* stream, const char* path)
{
    if (stream == NULL || path == NULL || *path == '\0') return 0;
    EnterCriticalSection(&g_fileStreamCacheLock);
    int insertedOnMiss = 0;
    if (FindCachedFileStreamSource(NULL, path) == 0) {
        PruneFileStreamCache(ReadCabOwnerUseValue());
        void* memory;
        AllocatePrivateHeapMemory(1, sizeof(FileStreamCacheEntry),
            &memory, g_factoryZeroInitializeBoundary);
        if (memory != NULL)
            LinkFileStreamCacheEntry(static_cast<FileStreamCacheEntry*>(memory), stream, path);
        insertedOnMiss = 1;
    }
    LeaveCriticalSection(&g_fileStreamCacheLock);
    return insertedOnMiss;
}

// 20143f3d: teardown drains the head through the same release/unlink path.
extern "C" void __cdecl DrainFileStreamCache()
{
    while (g_fileStreamCacheHead != NULL) {
        FileStreamCacheEntry* entry = g_fileStreamCacheHead;
        DetachFileStreamCacheEntry(entry);
        HeapFree(g_privateHeap, 0, entry);
    }
}
