#include "heap_boundary.h"
#include "window_controller.h"
#include <string.h>
#include <stdlib.h>

struct CallbackArrayObserved {
    int count;
    DWORD capacity, growth, stride;
    int iterationDepth, hasPendingRemovals;
    void* records;
};
struct CallbackArrayRemoval {
    CallbackArrayObserved* owner;
    int index;
};
C_ASSERT(sizeof(CallbackArrayObserved) == 0x1c);
C_ASSERT(offsetof(CallbackArrayObserved, records) == 0x18);
C_ASSERT(sizeof(CallbackArrayRemoval) == 8);

static CallbackArrayObserved g_dialogWindows = {0, 0, 32, sizeof(HWND), 0, 0, NULL}; // 201f7540
static CallbackArrayObserved g_callbackRemovals = {
    0, 0, 32, sizeof(CallbackArrayRemoval), 0, 0, NULL
}; // 201f7098

// Reconstruction-only helper for the shared record address calculation.
static BYTE* CallbackArrayRecord(const CallbackArrayObserved* array, DWORD index)
{
    return static_cast<BYTE*>(array->records) + index * array->stride;
}

// Exported as ordinal 172.
// FUNCTION: API 0x2013bdcc
extern "C" void* __stdcall GetCallbackArrayRecord(const CallbackArrayObserved* array, DWORD index)
{
    if (index >= static_cast<DWORD>(array->count))
        return NULL;
    return CallbackArrayRecord(array, index);
}

// 2013bc26.
extern "C" void* __stdcall AppendCallbackArrayRecord(CallbackArrayObserved* array)
{
    if (static_cast<DWORD>(array->count) == array->capacity) {
        array->capacity += array->growth;
        DWORD bytes = array->stride * array->capacity;
        if (bytes < array->capacity) return NULL;
        if (array->count == 0)
            AllocatePrivateHeapMemory(1, bytes, &array->records, 0);
        else
            ReallocatePrivateHeapMemoryBoundary(1, bytes, &array->records);
    }
    int index = array->count++;
    void* record = CallbackArrayRecord(array, index);
    memset(record, 0, array->stride);
    return record;
}

static void RemoveCallbackArrayIndex(CallbackArrayObserved* array, int index)
{
    if (array->iterationDepth != 0) {
        array->hasPendingRemovals = 1;
        CallbackArrayRemoval* removal = static_cast<CallbackArrayRemoval*>(
            AppendCallbackArrayRecord(&g_callbackRemovals));
        removal->index = index;
        removal->owner = array;
    } else {
        --array->count;
        if (index < array->count)
            memmove(CallbackArrayRecord(array, index), CallbackArrayRecord(array, index + 1),
                (array->count - index) * array->stride);
    }
}

// 2013bd13.
extern "C" void __stdcall RemoveCallbackArrayRecord(CallbackArrayObserved* array, void* record)
{
    DWORD offset = reinterpret_cast<DWORD>(record) - reinterpret_cast<DWORD>(array->records);
    RemoveCallbackArrayIndex(array, static_cast<int>(offset / array->stride));
}

typedef void* (__stdcall *CallbackArrayVisitor)(void*, void*);

// 2013bdee. Pending entries use the traversal ordinal for the skip test,
// even when the visited physical record is selected in reverse order.
extern "C" void* __stdcall VisitCallbackArray(CallbackArrayObserved* array,
    void* context, CallbackArrayVisitor visitor, int reverse)
{
    ++array->iterationDepth;
    void* result = NULL;
    for (int ordinal = 0; ordinal < array->count; ++ordinal) {
        if (array->hasPendingRemovals != 0) {
            const CallbackArrayRemoval* removals =
                static_cast<const CallbackArrayRemoval*>(g_callbackRemovals.records);
            int pending = g_callbackRemovals.count - 1;
            while (pending >= 0 &&
                (removals[pending].owner != array || removals[pending].index != ordinal)) --pending;
            if (pending >= 0) continue;
        }
        int index = reverse != 0 ? array->count - ordinal - 1 : ordinal;
        result = visitor(CallbackArrayRecord(array, index), context);
        if (result != NULL) break;
    }
    if (--array->iterationDepth == 0 && array->hasPendingRemovals != 0) {
        for (int i = g_callbackRemovals.count - 1; i >= 0; --i) {
            const CallbackArrayRemoval* removal =
                static_cast<const CallbackArrayRemoval*>(g_callbackRemovals.records) + i;
            if (removal->owner == array) {
                RemoveCallbackArrayIndex(array, removal->index);
                RemoveCallbackArrayIndex(&g_callbackRemovals, i);
            }
        }
        array->hasPendingRemovals = 0;
    }
    return result;
}

// 2013246b / 63. A show request always appends, including duplicate HWNDs.
extern "C" int __stdcall SetRegisteredDialogVisible(HWND window, int show)
{
    HWND* entry = NULL;
    for (int i = 0; i < g_dialogWindows.count; ++i) {
        HWND* candidate = reinterpret_cast<HWND*>(CallbackArrayRecord(&g_dialogWindows, i));
        if (*candidate == window) {
            entry = candidate;
            break;
        }
    }
    if (show != 0) {
        g_idleController->SetDialogMode(1, true);
        entry = static_cast<HWND*>(AppendCallbackArrayRecord(&g_dialogWindows));
        *entry = window;
        ShowWindow(window, SW_SHOW);
        UpdateWindow(*entry);
    } else {
        ShowWindow(entry == NULL ? window : *entry, SW_HIDE);
        UpdateWindow(entry == NULL ? window : *entry);
        g_idleController->SetDialogMode(1, false);
        if (entry != NULL) RemoveCallbackArrayRecord(&g_dialogWindows, entry);
    }
    return 0;
}

// 2013259f. Reload the HWND after the synchronous message.
extern "C" void* __stdcall DispatchRegisteredDialogMessage(void* record, void* context)
{
    HWND* entry = static_cast<HWND*>(record);
    if (!IsWindow(*entry)) {
        RemoveCallbackArrayRecord(&g_dialogWindows, entry);
        return NULL;
    }
    SendMessageA(*entry, 0x464, 0, 0);
    return IsDialogMessageA(*entry, static_cast<MSG*>(context)) ? entry : NULL;
}

// 20132546 / 64.
extern "C" int __stdcall DispatchRegisteredDialogs(MSG* message)
{
    return VisitCallbackArray(&g_dialogWindows, message, DispatchRegisteredDialogMessage, 0) != NULL;
}

// 2013256c. The controller hide callback leaves invalid HWNDs for dispatch.
extern "C" void* __stdcall HideRegisteredDialog(void* record, void*)
{
    HWND* entry = static_cast<HWND*>(record);
    if (IsWindow(*entry)) {
        ShowWindow(*entry, SW_HIDE);
        RemoveCallbackArrayRecord(&g_dialogWindows, entry);
    }
    return NULL;
}

extern "C" char g_configurationFile[];
extern int g_savedControllerWindowMode; // 201f94fc

// 20125ee5, controller table slot +0x24. Explicit receiver in the source ABI.
extern "C" void __stdcall HideControllerWindow(IdleControllerBoundary* controller)
{
    if (controller->QueryHiddenPosition()) return;
    BYTE* object = reinterpret_cast<BYTE*>(controller);
    HWND* window = reinterpret_cast<HWND*>(object + 4);
    if (!controller->QueryField34()) {
        g_savedControllerWindowMode = controller->QueryField38() ? 1 : (IsZoomed(*window) ? 2 : 0);
        char mode[2];
        _itoa_s(g_savedControllerWindowMode, mode, sizeof(mode), 10);
        WritePrivateProfileStringA("MAIN", "Maximized", mode, g_configurationFile);
        if (controller->QueryField38()) {
            object[0x3f] = 1;
            SendMessageA(*window, WM_COMMAND, 0x1501, 0x50524f47);
            object[0x3f] = 0;
        }
    }
    SetWindowPos(*window, NULL, 20000, 20000, 0, 0, 0x15);
    VisitCallbackArray(&g_dialogWindows, NULL, HideRegisteredDialog, 0);
}
