#include "callback_registry_boundary.h"
#include <string.h>

extern CallbackListDataBoundary* g_mainServiceCallbacks34; // 2020bb34
extern CallbackListDataBoundary* g_mainServiceCallbacks40; // 2020bb40
extern CallbackListDataBoundary* g_mainServiceCallbacks4c; // 2020bb4c
extern CallbackListDataBoundary* g_serviceWindowCallbacks; // 2020bb50
extern CallbackRegistryOwnerBoundary g_initializeCallbackRegistryBoundary; // 2020bb48
extern void* g_messageStartupCallbacks; // 2020bba8
extern CallbackListDataBoundary* g_applicationCallbackLists[43]; // 2020bb30..2020bbdc
DWORD g_callbackListCompactionPending; // 2020d8fc
BYTE g_mainWindowServicesActive; // 2020d90a

extern "C" void __cdecl MainServiceCallback7b7b(ULONG_PTR, ULONG_PTR);
extern "C" void __cdecl MainServiceCallback7b95(ULONG_PTR, ULONG_PTR);
extern "C" void __cdecl MainServiceCallback7b9f(ULONG_PTR, ULONG_PTR);
extern "C" void __cdecl MainServiceCallback7ba9(ULONG_PTR, ULONG_PTR);
extern "C" void __cdecl ShutDownServiceObjectsSource(); // 200fdfd4
extern "C" void __cdecl ShutDownServiceWindowSource(); // 200f757e
extern "C" void __cdecl ShutDownServiceConsoleSource(); // 201179b0
static void ShutDownServicePacketRegistrations(); // registration portion of 200fe28e

static void EraseMainCallbackListEntry(CallbackListDataBoundary* list, DWORD index)
{
    CallbackListEntryBoundary* entries = reinterpret_cast<CallbackListEntryBoundary*>(list + 1);
    DWORD remaining = list->count - index - 1;
    if (remaining != 0) memmove(&entries[index], &entries[index + 1], remaining * sizeof(*entries));
    memset(&entries[--list->count], 0, sizeof(*entries));
}

// 200f65b1. The original list owner arrives in EAX.
extern "C" int __stdcall RemoveMainCallbackListEntry(CallbackListDataBoundary** owner,
    RegisteredCallbackBoundary callback, int matchContext, ULONG_PTR context1, ULONG_PTR context2)
{
    CallbackListDataBoundary* list = *owner;
    if (list == NULL) return 0;
    CallbackListEntryBoundary* entries = reinterpret_cast<CallbackListEntryBoundary*>(list + 1);
    for (DWORD i = 0; i < list->count; ++i) {
        CallbackListEntryBoundary& entry = entries[i];
        if (entry.callback != callback || (entry.flags & 1) != 0 ||
            (matchContext != 0 && (entry.context1 != context1 || entry.context2 != context2)))
            continue;
        if (list->dispatchDepth == 0) {
            EraseMainCallbackListEntry(list, i);
        } else {
            entry.flags |= 1;
            list->pendingCompaction = 1;
            g_callbackListCompactionPending = 1;
        }
        return 0;
    }
    return -1;
}

static CallbackListDataBoundary* ReadApplicationCallbackList(DWORD index)
{
    // These slots already have named owners in the reconstruction.
    switch (index) {
    case 1: return g_mainServiceCallbacks34;
    case 4: return g_mainServiceCallbacks40;
    case 6: return g_initializeCallbackRegistryBoundary.data;
    case 7: return g_mainServiceCallbacks4c;
    case 8: return g_serviceWindowCallbacks;
    case 16: return static_cast<CallbackListDataBoundary*>(g_mainWindowCommandCallbacks);
    case 30: return static_cast<CallbackListDataBoundary*>(g_messageStartupCallbacks);
    default: return g_applicationCallbackLists[index];
    }
}

// 200f6688. A busy owner keeps the global pending state set.
extern "C" BOOL __cdecl CompactMainCallbackLists()
{
    BOOL complete = TRUE;
    for (DWORD slot = 0; slot < 43; ++slot) {
        CallbackListDataBoundary* list = ReadApplicationCallbackList(slot);
        if (list == NULL || list->count == 0 || list->pendingCompaction == 0) continue;
        if (list->dispatchDepth != 0) {
            complete = FALSE;
            continue;
        }
        CallbackListEntryBoundary* entries = reinterpret_cast<CallbackListEntryBoundary*>(list + 1);
        for (DWORD index = 0; index < list->count;) {
            if ((entries[index].flags & 1) != 0) EraseMainCallbackListEntry(list, index);
            else ++index;
        }
        list->pendingCompaction = 0;
    }
    return complete;
}

// 200f67bd. Reload the owner after callbacks that can grow its list.
void __stdcall DispatchCallbackListSource(void** owner, unsigned int event, unsigned int argument)
{
    CallbackListDataBoundary* list = static_cast<CallbackListDataBoundary*>(*owner);
    if (list == NULL || list->count == 0) return;
    typedef void (__stdcall *Callback)(ULONG_PTR, ULONG_PTR);
    typedef void (__stdcall *CallbackWithContext)(ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR);
    ++list->dispatchDepth;
    for (DWORD index = 0; index < list->count; ++index) {
        const CallbackListEntryBoundary& entry =
            reinterpret_cast<const CallbackListEntryBoundary*>(list + 1)[index];
        if ((entry.flags & 1) == 0) {
            if ((entry.flags & 2) != 0)
                reinterpret_cast<CallbackWithContext>(entry.callback)(event, argument, entry.context1, entry.context2);
            else
                reinterpret_cast<Callback>(entry.callback)(event, argument);
        }
        list = static_cast<CallbackListDataBoundary*>(*owner);
    }
    --list->dispatchDepth;
    if (g_callbackListCompactionPending != 0 && CompactMainCallbackLists())
        g_callbackListCompactionPending = 0;
}

// 200f7c66.
extern "C" void __cdecl ShutDownMainWindowServicesSource()
{
    ShutDownServicePacketRegistrations();
    ShutDownServiceObjectsSource();
    RemoveMainCallbackListEntry(&g_mainServiceCallbacks40, MainServiceCallback7b9f, 0, 0, 0);
    RemoveMainCallbackListEntry(&g_mainServiceCallbacks34, MainServiceCallback7b95, 0, 0, 0);
    RemoveMainCallbackListEntry(&g_mainServiceCallbacks4c, MainServiceCallback7b7b, 0, 0, 0);
    RemoveMainCallbackListEntry(&g_mainServiceCallbacks34, MainServiceCallback7ba9, 0, 0, 0);
    RemoveMainCallbackListEntry(&g_mainServiceCallbacks4c, MainServiceCallback7ba9, 0, 0, 0);
    ShutDownServiceWindowSource();
    ShutDownServiceConsoleSource();
    g_mainWindowServicesActive = 0;
}
