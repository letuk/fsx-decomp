#include "heap_boundary.h"
int __stdcall ReallocatePrivateHeapMemoryBoundary(int failureMode, SIZE_T sizeBytes, void** inOutMemory)
{
    const volatile int& initialized = g_heapInitialized;
    if (initialized == 0)
        InitializeHeapManager();
    void* oldMemory = *inOutMemory;
    if (oldMemory == NULL)
        return AllocatePrivateHeapMemory(failureMode, sizeBytes, inOutMemory, 0);
    void* memory = HeapReAlloc(g_privateHeap, 0, oldMemory, sizeBytes);
    *inOutMemory = memory;
    if (memory == NULL) {
        if (failureMode == 4) {
            *inOutMemory = oldMemory;
            return -1;
        }
        // Original second attempt passes NULL, not oldMemory. Preserve it.
        memory = HeapReAlloc(g_privateHeap, 0, NULL, sizeBytes);
        if (memory == NULL) {
            // Original has no GetModuleHandle fallback on this path.
            LoadStringA(g_errorResourceInstance, 8, g_heapErrorText, 260);
            MessageBoxA(NULL, g_heapErrorText, NULL, MB_ICONHAND);
            TerminateProcess(GetCurrentProcess(), 1);
        }
        *inOutMemory = memory;
    }
    return 0;
}
