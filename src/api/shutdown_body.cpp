#include "application_boundary.h"
#include "heap_boundary.h"

extern ApplicationBoundary* g_applicationBoundary;
extern "C" void __cdecl RunApplicationShutdownPrefix(); // 20120ed9..20121020
extern "C" void __cdecl ShutDownApplicationModules(); // 2012260f
extern "C" void __cdecl ClearStreamParserSlots(); // 201306ee
extern "C" void __cdecl DrainFileStreamCache(); // 20143f3d
extern "C" void __cdecl DrainCabOwnersAndDestroyFdi(); // 201444c7
extern "C" void __cdecl DestroyDynamicSuffixTable(); // 2013556a
extern "C" void __cdecl ShutDownResourceSlots(); // 200f638d

// 20120ed5. The prefix remains a source boundary. The continuation at
// 20121021 is reached with or without the main-window cleanup branch.
int __cdecl ShutdownApplicationBody()
{
    RunApplicationShutdownPrefix();
    ShutDownApplicationModules();
    ClearStreamParserSlots();
    DrainFileStreamCache();
    DrainCabOwnersAndDestroyFdi();
    DestroyDynamicSuffixTable();
    ShutDownResourceSlots();
    if (g_applicationBoundary != NULL)
        HeapFree(g_privateHeap, 0, g_applicationBoundary);
    --g_heapInitCallCount;
    g_applicationBoundary = NULL;
    if (g_heapInitCallCount == 0) {
        if (HeapDestroy(g_privateHeap)) g_privateHeap = NULL;
        g_heapInitialized = 0;
    }
    return 0;
}
