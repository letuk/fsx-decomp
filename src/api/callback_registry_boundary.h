#pragma once
#include <windows.h>
typedef void (__cdecl *RegisteredCallbackBoundary)(ULONG_PTR, ULONG_PTR);
struct CallbackListEntryBoundary {
    RegisteredCallbackBoundary callback;
    DWORD flags;
    ULONG_PTR context1;
    ULONG_PTR context2;
};
// Observed header only. Variable-capacity entries follow it in raw heap storage.
struct CallbackListDataBoundary {
    DWORD dispatchDepth;
    DWORD count;
    DWORD capacity;
    DWORD pendingCompaction;
};
typedef char CallbackEntryMustBe16[(sizeof(CallbackListEntryBoundary) == 16) ? 1 : -1];
typedef char CallbackHeaderMustBe16[(sizeof(CallbackListDataBoundary) == 16) ? 1 : -1];
// Minimum observed pointer owner, not an identified original C++ class.
class CallbackRegistryOwnerBoundary {
public:
    CallbackListDataBoundary* data;
    int __thiscall Register(RegisteredCallbackBoundary callback, int withContext,
        ULONG_PTR context1, ULONG_PTR context2);
};
int __stdcall RegisterCallbackListOwnerBoundary(
    CallbackListDataBoundary** owner, RegisteredCallbackBoundary callback,
    int withContext, ULONG_PTR context1, ULONG_PTR context2);
