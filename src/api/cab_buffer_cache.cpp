#include "heap_boundary.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

extern "C" __declspec(dllimport) BOOL WINAPI InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION, DWORD);

struct CabLiveBufferEntry {
    DWORD* key;
    DWORD* allocation;
};

template <typename Entry>
struct CabBufferArray {
    int count;
    int capacity;
    short growthStep;
    unsigned short flags;
    Entry* entries;
};

struct CabBufferCache;
struct CabBufferCacheVtable {
    CabBufferCache* (__stdcall *destroy)(CabBufferCache*, unsigned char);
};

struct CabBufferCache {
    const CabBufferCacheVtable* vtable;
    CRITICAL_SECTION lock;
    CabBufferArray<CabLiveBufferEntry> live;
    CabBufferArray<DWORD*> cached;
    int limit;
};

C_ASSERT(sizeof(CabLiveBufferEntry) == 8);
C_ASSERT(sizeof(CabBufferArray<DWORD*>) == 16);
C_ASSERT(offsetof(CabBufferCache, lock) == 4);
C_ASSERT(offsetof(CabBufferCache, live) == 0x1c);
C_ASSERT(offsetof(CabBufferCache, cached) == 0x2c);
C_ASSERT(offsetof(CabBufferCache, limit) == 0x3c);
C_ASSERT(sizeof(CabBufferCache) == 0x40);

static CabBufferCache g_cabBufferCache; // 2020e1a8
extern int g_alternateAllocationZeroInitialize; // 2020d8ec

// 20118423 (live), 2011448e (cached). Original container input is in EDI.
template <typename Entry>
static bool ResizeCabBufferArray(CabBufferArray<Entry>& array, int requested)
{
    const int maxCount = INT_MAX / sizeof(Entry);
    if (requested > maxCount) return false;
    int capacity = 0;
    if (requested > 0) {
        if (array.growthStep < 1) array.growthStep = 5;
        capacity = array.growthStep;
        if ((array.flags & 4) != 0) {
            while (capacity < requested) capacity *= 2;
        } else {
            capacity = ((requested + capacity - 1) / capacity) * capacity;
        }
    }
    if (capacity == array.capacity) return true;

    void* memory = NULL;
    if (capacity > 0) {
        AllocatePrivateHeapMemory(1, capacity * sizeof(Entry), &memory,
            g_alternateAllocationZeroInitialize);
        if (memory == NULL) return false;
    }
    int retained = array.count < requested ? array.count : requested;
    if (retained > 0) {
        if (memory == NULL) return false;
        memcpy(memory, array.entries, retained * sizeof(Entry));
    }
    array.count = retained;
    if (array.entries != NULL) HeapFree(g_privateHeap, 0, array.entries);
    array.capacity = capacity;
    array.flags |= 1;
    array.entries = static_cast<Entry*>(memory);
    return true;
}

template <typename Entry>
static int PrepareCabBufferAppend(CabBufferArray<Entry>& array)
{
    const int maxCount = INT_MAX / sizeof(Entry);
    int next = static_cast<int>(static_cast<unsigned>(array.count) + 1);
    if (next < 0) next = 0;
    if (next > maxCount) next = maxCount;
    // Original append and insert callers proceed even if allocation fails.
    if (next > array.capacity) ResizeCabBufferArray(array, next);
    return next;
}

// 20127fa8 (live), 20127f43 (cached).
template <typename Entry>
static Entry* InsertCabBufferEntry(CabBufferArray<Entry>& array, int index)
{
    PrepareCabBufferAppend(array);
    Entry* slot = array.entries + index;
    memmove(slot + 1, slot, (array.count - index) * sizeof(Entry));
    ++array.count;
    return slot;
}

// 2011468d. The key is the unsigned address, not the DWORD at that address.
static bool FindLiveCabBuffer(const CabBufferArray<CabLiveBufferEntry>& live,
    const DWORD* key, CabLiveBufferEntry** insertion)
{
    unsigned first = 0;
    unsigned last = live.count;
    while (first < last) {
        unsigned middle = first + (last - first) / 2;
        if (reinterpret_cast<ULONG_PTR>(live.entries[middle].key) < reinterpret_cast<ULONG_PTR>(key))
            first = middle + 1;
        else
            last = middle;
    }
    CabLiveBufferEntry* entry = first == 0 ? live.entries : live.entries + first;
    if (insertion != NULL) *insertion = entry;
    return first < static_cast<unsigned>(live.count) && entry->key == key;
}

// 2011369a, including the empty-array append at 20114798.
static bool TrackCabBuffer(CabBufferArray<CabLiveBufferEntry>& live,
    DWORD* key, DWORD* allocation)
{
    CabLiveBufferEntry* slot;
    if (live.count == 0) {
        live.count = PrepareCabBufferAppend(live);
        slot = live.entries + live.count - 1;
    } else {
        if (FindLiveCabBuffer(live, key, &slot)) return false;
        slot = InsertCabBufferEntry(live, static_cast<int>(slot - live.entries));
    }
    slot->key = key;
    slot->allocation = allocation;
    return true;
}

// 2011cbcc.
static void AppendCabCachedBuffer(CabBufferArray<DWORD*>& cached, DWORD* allocation)
{
    PrepareCabBufferAppend(cached);
    DWORD** slot = cached.count == 0 ? cached.entries : cached.entries + cached.count;
    if (slot != NULL) *slot = allocation;
    ++cached.count;
}

template <typename Entry>
static void FreeOwnedCabBufferArray(CabBufferArray<Entry>& array)
{
    if (array.entries != NULL && (array.flags & 1) != 0 && array.capacity != 0) {
        if (array.count > 0) array.count = 0;
        HeapFree(g_privateHeap, 0, array.entries);
        array.flags |= 1;
        array.entries = NULL;
        array.capacity = 0;
    }
}

static void DestroyCabBufferCache(CabBufferCache* cache);

// 20127d78. Source table uses an explicit self parameter.
static CabBufferCache* __stdcall DeleteCabBufferCache(CabBufferCache* cache, unsigned char flags)
{
    DestroyCabBufferCache(cache);
    if ((flags & 1) != 0 && cache != NULL) HeapFree(g_privateHeap, 0, cache);
    return cache;
}
static const CabBufferCacheVtable CabBufferCacheTable = { DeleteCabBufferCache }; // 200f2d4c

// 201274a6. Startup registration is kept separate from the initializer.
extern "C" CabBufferCache* __cdecl InitializeCabBufferCache()
{
    CabBufferCache* cache = &g_cabBufferCache;
    cache->vtable = &CabBufferCacheTable;
    InitializeCriticalSectionAndSpinCount(&cache->lock, 100);
    const CabBufferArray<CabLiveBufferEntry> live = { 0, 0, 5, 4, NULL };
    const CabBufferArray<DWORD*> cached = { 0, 0, 5, 4, NULL };
    cache->live = live;
    cache->cached = cached;
    cache->limit = INT_MAX;
    return cache;
}

// 20127513. Release buffer payloads and arrays under the cache lock.
static void DestroyCabBufferCache(CabBufferCache* cache)
{
    cache->vtable = &CabBufferCacheTable;
    EnterCriticalSection(&cache->lock);
    for (int index = 0; index < cache->live.count; ++index) {
        DWORD* allocation = cache->live.entries[index].allocation;
        if (allocation != NULL) HeapFree(g_privateHeap, 0, allocation);
    }
    cache->live.count = 0;
    ResizeCabBufferArray(cache->live, 0);
    for (int index = 0; index < cache->cached.count; ++index) {
        DWORD* allocation = cache->cached.entries[index];
        if (allocation != NULL) HeapFree(g_privateHeap, 0, allocation);
    }
    cache->cached.count = 0;
    ResizeCabBufferArray(cache->cached, 0);
    LeaveCriticalSection(&cache->lock);
    FreeOwnedCabBufferArray(cache->cached);
    FreeOwnedCabBufferArray(cache->live);
    DeleteCriticalSection(&cache->lock);
}

// 201eeeed and 201ee724. Explicit source entry point for CRT registration.
static void __cdecl CleanUpCabBufferCache()
{
    DestroyCabBufferCache(&g_cabBufferCache);
}
extern "C" void __cdecl RegisterCabBufferCache()
{
    InitializeCabBufferCache();
    atexit(CleanUpCabBufferCache);
}

// 20127dd3. Caller holds cache lock. First size at least as large as requested.
extern "C" int __stdcall FindCabCachedBuffer(DWORD requested)
{
    int first = 0;
    int last = g_cabBufferCache.cached.count;
    int result = -1;
    while (first < last) {
        int middle = (first + last) / 2;
        if (*g_cabBufferCache.cached.entries[middle] < requested) first = middle + 1;
        else {
            last = middle;
            result = middle;
        }
    }
    return result;
}

// 20127642. Original size input is in EAX. This is its source interface.
extern "C" void* __stdcall AllocateCabBufferSource(DWORD requested)
{
    if (requested == 0) return NULL;
    EnterCriticalSection(&g_cabBufferCache.lock);
    int index = FindCabCachedBuffer(requested);
    if (index >= 0) {
        DWORD** slot = g_cabBufferCache.cached.entries + index;
        DWORD* allocation = *slot;
        memmove(slot, slot + 1, (g_cabBufferCache.cached.count - index - 1) * sizeof(*slot));
        --g_cabBufferCache.cached.count;
        TrackCabBuffer(g_cabBufferCache.live, allocation, allocation);
        LeaveCriticalSection(&g_cabBufferCache.lock);
        return allocation + 1;
    }
    LeaveCriticalSection(&g_cabBufferCache.lock);

    void* memory;
    AllocatePrivateHeapMemory(1, requested + 4, &memory, g_alternateAllocationZeroInitialize);
    DWORD* allocation = static_cast<DWORD*>(memory);
    if (allocation == NULL) return NULL;
    *allocation = requested;
    EnterCriticalSection(&g_cabBufferCache.lock);
    TrackCabBuffer(g_cabBufferCache.live, allocation, allocation);
    LeaveCriticalSection(&g_cabBufferCache.lock);
    return allocation + 1;
}

// 2012772b, RET4. Misses leave the cache untouched.
extern "C" void __stdcall ReturnCabBuffer(void* payload)
{
    EnterCriticalSection(&g_cabBufferCache.lock);
    int liveCount = g_cabBufferCache.live.count;
    DWORD* allocation = static_cast<DWORD*>(payload) - 1;
    CabLiveBufferEntry* entry;
    if (liveCount != 0 && FindLiveCabBuffer(g_cabBufferCache.live, allocation, &entry)) {
        int index = static_cast<int>(entry - g_cabBufferCache.live.entries);
        if (index >= 0) {
            allocation = entry->allocation;
            memmove(entry, entry + 1, (liveCount - index - 1) * sizeof(*entry));
            --g_cabBufferCache.live.count;
            if (g_cabBufferCache.cached.count >= g_cabBufferCache.limit) {
                int victimIndex = rand() % g_cabBufferCache.limit;
                DWORD** slot = g_cabBufferCache.cached.entries + victimIndex;
                DWORD* victim = *slot;
                memmove(slot, slot + 1, (g_cabBufferCache.cached.count - victimIndex - 1) * sizeof(*slot));
                --g_cabBufferCache.cached.count;
                if (victim != NULL) HeapFree(g_privateHeap, 0, victim);
            }
            int insert = FindCabCachedBuffer(*allocation);
            if (insert < 0) AppendCabCachedBuffer(g_cabBufferCache.cached, allocation);
            else {
                DWORD** slot = InsertCabBufferEntry(g_cabBufferCache.cached, insert);
                if (slot != NULL) *slot = allocation;
            }
        }
    }
    LeaveCriticalSection(&g_cabBufferCache.lock);
}
