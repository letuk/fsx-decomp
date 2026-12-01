#include "heap_boundary.h"
#include <string.h>
extern "C" char g_builtinSuffixes[][8];
extern "C" int g_dynamicSuffixCount;
extern "C" const char** g_dynamicSuffixes;
extern "C" int __stdcall CopyPathSourceBoundary(const char*, char*, unsigned int);

// 2013556a. The original clears the table pointer and leaves the count stored.
extern "C" void __cdecl DestroyDynamicSuffixTable()
{
    if (g_dynamicSuffixes == NULL) return;
    for (int i = 0; i < g_dynamicSuffixCount; ++i) {
        const char** slot = &g_dynamicSuffixes[i];
        if (*slot != NULL) {
            HeapFree(g_privateHeap, 0, const_cast<char*>(*slot));
            *slot = NULL;
        }
    }
    if (g_dynamicSuffixes != NULL) {
        HeapFree(g_privateHeap, 0, g_dynamicSuffixes);
        g_dynamicSuffixes = NULL;
    }
}

// Original 201350be, RET12. Observed return is always zero, including skipped copy.
extern "C" int __stdcall CopySelectedSuffix(int selector, char* output, unsigned int capacity)
{
    const char* suffix = "";
    if (selector != -2) {
        if (selector < 70) suffix = g_builtinSuffixes[selector];
        else if (selector < g_dynamicSuffixCount + 70)
            suffix = g_dynamicSuffixes[selector - 70];
    }
    if (capacity < 0x80000000u) CopyPathSourceBoundary(suffix, output, capacity);
    return 0;
}

// Original 201336ab, RET8. Input is uppercased in place, not const.
extern "C" int __stdcall FindSuffixSelector(char* suffix, int* selector)
{
    _strupr(suffix);
    for (int i = 0; i < 70; ++i) {
        if (strcmp(suffix, g_builtinSuffixes[i]) == 0) {
            *selector = i;
            return 0;
        }
    }
    for (int j = 0; j < g_dynamicSuffixCount; ++j) {
        if (strcmp(suffix, g_dynamicSuffixes[j]) == 0) {
            *selector = j + 70;
            return 0;
        }
    }
    return -1;
}

#include "duplicate_heap_string.cpp"

// Original 20133778, RET8. Dynamic table grows by one pointer, no dedup changes.
extern "C" int __stdcall RegisterSuffixSelector(char* suffix, int* selector)
{
    _strupr(suffix);
    if (FindSuffixSelector(suffix, selector) == -1) {
        if (g_dynamicSuffixCount == 0) {
            if (g_heapInitialized == 0) InitializeHeapManager();
            g_dynamicSuffixes = static_cast<const char**>(HeapAlloc(g_privateHeap, 0, 4));
            if (g_dynamicSuffixes == NULL) {
                g_dynamicSuffixes = static_cast<const char**>(HeapAlloc(g_privateHeap, 0, 4));
                if (g_dynamicSuffixes == NULL) {
                    HINSTANCE instance = g_errorResourceInstance;
                    if (instance == NULL) instance = GetModuleHandleA(NULL);
                    LoadStringA(instance, 8, g_heapErrorText, 260);
                    MessageBoxA(NULL, g_heapErrorText, NULL, MB_ICONERROR);
                    TerminateProcess(GetCurrentProcess(), 1);
                }
            }
        } else {
            ReallocatePrivateHeapMemoryBoundary(1, g_dynamicSuffixCount * 4 + 4,
                reinterpret_cast<void**>(&g_dynamicSuffixes));
        }
        *selector = g_dynamicSuffixCount + 70;
        g_dynamicSuffixes[g_dynamicSuffixCount] = DuplicateHeapString(suffix);
        ++g_dynamicSuffixCount;
    }
    return 0;
}
