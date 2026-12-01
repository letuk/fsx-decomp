#include "heap_boundary.h"

// Original: api.dll 0x200f40a9
extern "C" __declspec(noinline) void __cdecl FreeOwnedPrivateHeapPointer(void* pointer)
{
    if (pointer != NULL)
        HeapFree(g_privateHeap, 0, pointer);
}

#pragma optimize("s", on)
// Original: api.dll 0x2014e744
extern "C" void* __stdcall AllocateProcessHeapStorage(SIZE_T bytes)
{
    return HeapAlloc(GetProcessHeap(), 0, bytes);
}

// Original: api.dll 0x2014e75f
extern "C" __declspec(noinline) BOOL __stdcall FreeProcessHeapStorage(void* pointer)
{
    return HeapFree(GetProcessHeap(), 0, pointer);
}

// Original: api.dll 0x20150c15
extern "C" __declspec(noinline) HRESULT __stdcall FreePrefixedBufferStorage(void* pointer)
{
    if (pointer != NULL)
        FreeProcessHeapStorage(static_cast<BYTE*>(pointer) - sizeof(DWORD));
    return S_OK;
}
#pragma optimize("", on)
