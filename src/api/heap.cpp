#include "heap_boundary.h"
int InitializeHeapManager()
{
    const volatile int& initialized = g_heapInitialized;
    const int initialState = initialized;
    if (initialState == 0) {
        // Both HeapCreate arguments reuse the tested zero state.
        g_privateHeap = HeapCreate(initialState, 0x800000, initialState);
        DWORD privateMode = 2;
        HeapSetInformation(g_privateHeap, HeapCompatibilityInformation, &privateMode, sizeof(privateMode));
        HANDLE heap = GetProcessHeap();
        DWORD processMode = 2;
        HeapSetInformation(heap, HeapCompatibilityInformation, &processMode, sizeof(processMode));
        heap = reinterpret_cast<HANDLE>(_get_heap_handle());
        DWORD crtMode = 2;
        HeapSetInformation(heap, HeapCompatibilityInformation, &crtMode, sizeof(crtMode));
        ++g_heapInitCallCount;
        g_heapInitialized = 1;
        return 0;
    }
    ++g_heapInitCallCount;
    return 0;
}
int __stdcall AllocatePrivateHeapMemory(int failureMode, SIZE_T sizeBytes, void** outMemory, int zeroInitialize)
{
    // Read the flag once. VC8 emits the original register test in the inlined callers.
    const volatile int& initialized = g_heapInitialized;
    if (initialized == 0)
        InitializeHeapManager();
    DWORD flags = 0;
    if (zeroInitialize != 0)
        flags = HEAP_ZERO_MEMORY;
    void* memory = HeapAlloc(g_privateHeap, flags, sizeBytes);
    *outMemory = memory;
    if (memory == NULL) {
        if (failureMode == 4)
            return -1;
        memory = HeapAlloc(g_privateHeap, flags, sizeBytes);
        *outMemory = memory;
        if (memory == NULL) {
            HINSTANCE instance = g_errorResourceInstance;
            if (instance == NULL)
                instance = GetModuleHandleA(NULL);
            LoadStringA(instance, 8, g_heapErrorText, sizeof(g_heapErrorText));
            MessageBoxA(NULL, g_heapErrorText, NULL, MB_ICONHAND);
            TerminateProcess(GetCurrentProcess(), 1);
        }
    }
    return 0;
}
