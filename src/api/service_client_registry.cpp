int g_serviceDispatchExportsCount; // 201f96b8
static int g_serviceDispatchExportsCapacity; // 201f96bc
static short g_serviceDispatchExportsGrowth = 5; // 201f96c0
static WORD g_serviceDispatchExportsFlags = 4; // 201f96c2
FARPROC* g_serviceDispatchExports; // 201f96c4

// Growth branch of 200f787d, as reached by 200f7829.
static int ServiceArrayGrowthCapacity(int required, short& growth, WORD flags, int maxCount)
{
    if (required > maxCount) return 0;
    if (growth < 1) growth = 5;
    int capacity;
    if ((flags & 4) == 0) {
        capacity = ((required + growth - 1) / growth) * growth;
    } else {
        capacity = growth;
        while (capacity < required) {
            if (capacity > maxCount / 2) {
                capacity = maxCount;
                break;
            }
            capacity *= 2;
        }
    }
    return capacity <= maxCount ? capacity : 0;
}

static bool GrowServiceDispatchExports(int required)
{
    int capacity = ServiceArrayGrowthCapacity(required,
        g_serviceDispatchExportsGrowth, g_serviceDispatchExportsFlags, 0x1fffffff);
    if (capacity == 0) return false;
    void* memory;
    AllocatePrivateHeapMemory(1, capacity * sizeof(FARPROC), &memory, g_factoryZeroInitializeBoundary);
    if (memory == NULL) return false;
    FARPROC* exports = static_cast<FARPROC*>(memory);
    if (g_serviceDispatchExportsCount > 0)
        memcpy(exports, g_serviceDispatchExports, g_serviceDispatchExportsCount * sizeof(*exports));
    if (g_serviceDispatchExports != NULL) HeapFree(g_privateHeap, 0, g_serviceDispatchExports);
    g_serviceDispatchExportsCapacity = capacity;
    g_serviceDispatchExports = exports;
    g_serviceDispatchExportsFlags |= 1;
    return true;
}

// 200f7829.
extern "C" void __stdcall AppendServiceDispatchExportSource(const FARPROC* entry)
{
    FARPROC dispatch = *entry;
    if (g_serviceDispatchExportsCount >= 0x1fffffff) return;
    int required = g_serviceDispatchExportsCount + 1;
    if (required > g_serviceDispatchExportsCapacity && !GrowServiceDispatchExports(required)) return;
    g_serviceDispatchExports[g_serviceDispatchExportsCount] = dispatch;
    g_serviceDispatchExportsCount = required;
}

struct ServiceClientIndexEntryObserved {
    DWORD key;
    BYTE* client;
};
C_ASSERT(sizeof(ServiceClientIndexEntryObserved) == 8);
DWORD g_serviceClientIndexCount; // 201f9820
static DWORD g_serviceClientIndexCapacity; // 201f9824
static short g_serviceClientIndexGrowth = 5; // 201f9828
static WORD g_serviceClientIndexFlags = 4; // 201f982a
ServiceClientIndexEntryObserved* g_serviceClientIndex; // 201f982c

// 20117198. Publish the lower-bound slot even for a miss.
extern "C" bool __stdcall FindServiceClientIndexEntry(const DWORD* key, ServiceClientIndexEntryObserved** output)
{
    DWORD first = 0, last = g_serviceClientIndexCount;
    while (first < last) {
        DWORD middle = first + (last - first) / 2;
        if (g_serviceClientIndex[middle].key < *key) first = middle + 1;
        else last = middle;
    }
    if (output != NULL)
        *output = first == 0 ? g_serviceClientIndex : g_serviceClientIndex + first;
    return first < g_serviceClientIndexCount && g_serviceClientIndex[first].key == *key;
}

// 201170d3 and the growth/insertion paths at 20117204, 20117312 and 2011736a.
extern "C" bool __stdcall InsertServiceClientIndexEntry(DWORD key, BYTE* client)
{
    ServiceClientIndexEntryObserved* slot;
    if (FindServiceClientIndexEntry(&key, &slot)) return false;
    DWORD index = g_serviceClientIndexCount == 0 ? 0 : slot - g_serviceClientIndex;
    if (g_serviceClientIndexCount >= 0x0fffffff) return false;
    DWORD required = g_serviceClientIndexCount + 1;
    if (required > g_serviceClientIndexCapacity) {
        int capacity = ServiceArrayGrowthCapacity(required,
            g_serviceClientIndexGrowth, g_serviceClientIndexFlags, 0x0fffffff);
        if (capacity == 0) return false;
        void* memory;
        AllocatePrivateHeapMemory(1, capacity * sizeof(*slot), &memory, g_factoryZeroInitializeBoundary);
        if (memory == NULL) return false;
        if (g_serviceClientIndexCount != 0)
            memcpy(memory, g_serviceClientIndex, g_serviceClientIndexCount * sizeof(*slot));
        if (g_serviceClientIndex != NULL) HeapFree(g_privateHeap, 0, g_serviceClientIndex);
        g_serviceClientIndex = static_cast<ServiceClientIndexEntryObserved*>(memory);
        g_serviceClientIndexCapacity = capacity;
        g_serviceClientIndexFlags |= 1;
    }
    slot = g_serviceClientIndex + index;
    DWORD tail = g_serviceClientIndexCount - index;
    if (tail != 0) memmove(slot + 1, slot, tail * sizeof(*slot));
    slot->key = key;
    slot->client = client;
    g_serviceClientIndexCount = required;
    return true;
}

// 20117139. The original key pointer arrives in ECX.
extern "C" bool __stdcall RemoveServiceClientIndexEntry(const DWORD* key)
{
    ServiceClientIndexEntryObserved* slot;
    if (!FindServiceClientIndexEntry(key, &slot)) return false;
    DWORD tail = (g_serviceClientIndex + g_serviceClientIndexCount) - (slot + 1);
    if (tail != 0) memmove(slot, slot + 1, tail * sizeof(*slot));
    --g_serviceClientIndexCount;
    return true;
}

// 20114d58. The original client arrives in ESI.
static bool QueueServiceClientPayload(const BYTE* client, DWORD bytes, void* payload)
{
    if (g_serviceWindowQueue == NULL || payload == NULL) return false;
    void* memory;
    AllocatePrivateHeapMemory(1, sizeof(ServiceQueueNodeObserved), &memory, g_factoryZeroInitializeBoundary);
    if (memory == NULL) return false;
    ServiceQueueNodeObserved* node = static_cast<ServiceQueueNodeObserved*>(memory);
    node->next = NULL;
    node->payload = payload;
    node->payloadBytes = bytes;
    node->generation = *reinterpret_cast<const DWORD*>(client + 0x1cc);
    node->unknown10 = 0;
    node->client = client;
    node->dispatchArgument = *reinterpret_cast<const DWORD*>(client + 4);
    node->timestampLow = node->timestampHigh = 0;
    RouteServiceQueueNode(node);
    return true;
}

// 200f7177.
extern "C" void __stdcall DispatchServiceClientDataSource(DWORD key, DWORD, DWORD bytes, DWORD payload)
{
    ServiceClientIndexEntryObserved* slot;
    if (FindServiceClientIndexEntry(&key, &slot) && slot->client != NULL)
        QueueServiceClientPayload(slot->client, bytes, reinterpret_cast<void*>(payload));
}

// 201164e2. The original key arrives in EAX.
extern "C" void __stdcall SetServiceClientRegistrationSource(DWORD key, DWORD context, DWORD registration)
{
    if (g_serviceClientIndexCount == 0) return;
    ServiceClientIndexEntryObserved* entry;
    if (!FindServiceClientIndexEntry(&key, &entry) || entry->client == NULL) return;
    *reinterpret_cast<DWORD*>(entry->client + 0x200) = context;
    *reinterpret_cast<DWORD*>(entry->client + 0x204) = registration;
}

// 200f7137 and 200f7158.
extern "C" void* __stdcall AllocateServiceClientMemory(DWORD, DWORD, DWORD bytes)
{
    void* memory;
    AllocatePrivateHeapMemory(1, bytes, &memory, g_factoryZeroInitializeBoundary);
    return memory;
}

extern "C" void __stdcall FreeServiceClientMemory(DWORD, DWORD, void* memory)
{
    if (memory != NULL) HeapFree(g_privateHeap, 0, memory);
}
