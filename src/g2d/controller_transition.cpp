#include <windows.h>
#include <stddef.h>
#include <vector>

struct G2dControllerObserved {
    void** table;
    DWORD arrayAllocator;
    void** windowsBegin;
    void** windowsEnd;
    void** windowsCapacityEnd;
    DWORD windowTransitionState;
    BYTE apiWindowState;
    BYTE deferredSuspend;
    BYTE suspendGate;
    BYTE deferredRefresh;
    BYTE reportRefresh;
    BYTE initialized;
};
C_ASSERT(offsetof(G2dControllerObserved, windowsBegin) == 8);
C_ASSERT(offsetof(G2dControllerObserved, initialized) == 0x1d);

// Source boundaries owned by api.dll. Final import binding remains external.
extern "C" int __cdecl InitializeApiGraphicsServicesBoundary(); // ordinal 276
extern "C" int __cdecl QueryApiQuitBoundary(); // ordinal 6
extern "C" void* __cdecl ReadApiWindowControllerBoundary(); // ordinal 318
extern "C" void __cdecl NotifyApiGraphicsRefreshBoundary(); // ordinal 263
extern "C" void __stdcall ReportApiGraphicsRefreshBoundary(DWORD, DWORD, DWORD); // ordinal 233
extern "C" int __stdcall LoadApiGraphicsStringBoundary(UINT, char*, int); // ordinal 154
extern "C" char* __stdcall CopyApiGraphicsStringBoundary(char*, const char*, unsigned int); // ordinal 157
extern "C" int __stdcall PostApiGraphicsCloseBoundary(LPARAM); // ordinal 5

extern G2dControllerObserved* g_g2dController; // 20709bd8, creation and publication boundary
extern "C" void __stdcall UpdateG2dWindowPlacementBoundary(void*); // 206976d0
extern "C" void __stdcall CollectG2dReplacementWindowsBoundary(
    G2dControllerObserved*, std::vector<HWND>*); // 20698a70, source-level interface

template<class Method>
static Method G2dSlot(void* receiver, unsigned int offset)
{
    return reinterpret_cast<Method>((*static_cast<void***>(receiver))[offset / sizeof(void*)]);
}

typedef bool (__thiscall *G2dFlagMethod)(void*);
typedef int (__thiscall *G2dStatusMethod)(void*);
typedef void (__thiscall *G2dNotifyMethod)(void*);
typedef void (__thiscall *G2dWordMethod)(void*, DWORD);

// Ordinal 4
// FUNCTION: G2D 0x20698050
extern "C" G2dControllerObserved* __cdecl GetG2dControllerSource()
{
    return g_g2dController;
}

// The copied range keeps the iteration independent of slot callbacks.
// FUNCTION: G2D 0x206987b0
static void SuspendG2dWindows(G2dControllerObserved* controller)
{
    if (controller->initialized && !G2dSlot<G2dFlagMethod>(controller, 0x44)(controller)) return;
    if (!controller->windowsBegin || controller->windowsBegin == controller->windowsEnd) return;
    controller->windowTransitionState = 0;
    std::vector<void*> windows(controller->windowsBegin, controller->windowsEnd);
    for (size_t index = 0; index < windows.size(); ++index) {
        void* window = windows[index];
        if (window) G2dSlot<G2dWordMethod>(window, 0x9c)(window, 1);
    }
}

// Slot +0x14.
// FUNCTION: G2D 0x20698780
extern "C" void __fastcall SuspendG2dControllerSource(G2dControllerObserved* controller)
{
    if (controller->suspendGate) {
        controller->deferredSuspend = 1;
        return;
    }
    SuspendG2dWindows(controller);
    controller->apiWindowState = 0;
}

// Slot +0x10.
// FUNCTION: G2D 0x20698730
extern "C" int __fastcall BeginG2dControllerTransitionSource(G2dControllerObserved* controller)
{
    if ((controller->initialized && !G2dSlot<G2dFlagMethod>(controller, 0x44)(controller)) ||
        controller->suspendGate) return 0;
    SuspendG2dControllerSource(controller);
    if (InitializeApiGraphicsServicesBoundary() != 0) return -1;
    int status = G2dSlot<G2dStatusMethod>(controller, 0x4c)(controller);
    if (!status) controller->initialized = 1;
    return status;
}

// GLOBAL: G2D 0x20709bf0
static bool g_g2dRefreshingController;

class G2dRefreshScope {
public:
    G2dRefreshScope() { g_g2dRefreshingController = true; }
    ~G2dRefreshScope() { g_g2dRefreshingController = false; }
private:
    G2dRefreshScope(const G2dRefreshScope&);
    G2dRefreshScope& operator=(const G2dRefreshScope&);
};

// Retain the order of the three original per-window passes.
// FUNCTION: G2D 0x20698ca0
static int RefreshG2dControllerWindows(G2dControllerObserved* controller)
{
    void* apiController = ReadApiWindowControllerBoundary();
    if (G2dSlot<G2dFlagMethod>(apiController, 0)(apiController)) return 0;
    apiController = ReadApiWindowControllerBoundary();
    if (!G2dSlot<G2dFlagMethod>(apiController, 8)(apiController) || g_g2dRefreshingController)
        return 0;

    G2dRefreshScope refresh;
    apiController = ReadApiWindowControllerBoundary();
    controller->apiWindowState = apiController && G2dSlot<G2dFlagMethod>(apiController, 4)(apiController);
    controller->reportRefresh = 0;
    const size_t count = controller->windowsBegin ? controller->windowsEnd - controller->windowsBegin : 0;
    for (size_t index = 0; index < count; ++index) {
        void* window = controller->windowsBegin[index];
        if (!G2dSlot<G2dFlagMethod>(window, 0x48)(window))
            G2dSlot<G2dNotifyMethod>(window, 0xc4)(window);
        UpdateG2dWindowPlacementBoundary(window);
        G2dSlot<G2dNotifyMethod>(window, 0xac)(window);
    }

    std::vector<HWND> oldWindows;
    CollectG2dReplacementWindowsBoundary(controller, &oldWindows);
    NotifyApiGraphicsRefreshBoundary();
    for (size_t index = 0; index < count; ++index) {
        void* window = controller->windowsBegin[index];
        if (!G2dSlot<G2dFlagMethod>(window, 0x48)(window))
            G2dSlot<G2dNotifyMethod>(window, 0xc0)(window);
    }
    for (size_t index = 0; index < count; ++index) {
        void* window = controller->windowsBegin[index];
        if (!G2dSlot<G2dFlagMethod>(window, 0x48)(window))
            G2dSlot<G2dNotifyMethod>(window, 0xc8)(window);
    }
    for (size_t index = 0; index < oldWindows.size(); ++index)
        DestroyWindow(oldWindows[index]);
    if (controller->reportRefresh) ReportApiGraphicsRefreshBoundary(0x10, 0x181, 0);
    return 0;
}

// Slot +0x38.
// FUNCTION: G2D 0x20698c70
extern "C" int __fastcall RefreshG2dControllerSource(G2dControllerObserved* controller)
{
    if (QueryApiQuitBoundary()) return 0;
    if (controller->suspendGate) {
        controller->deferredRefresh = 1;
        return 0;
    }
    return RefreshG2dControllerWindows(controller);
}

static DWORD WINAPI ShowG2dFailureDialog(void* parameters)
{
    return static_cast<DWORD>(MessageBoxIndirectA(static_cast<MSGBOXPARAMSA*>(parameters)));
}

// Ordinal 65.
// FUNCTION: G2D 0x20699720
extern "C" void __cdecl ReportG2dStartupFailureSource()
{
    char title[256] = "Error starting graphics system";
    const char fallback[] =
        "Flight Simulator cannot communicate with your video card.\n"
        "This may be due to the drivers currently installed for your video card.\n\n"
        "Flight Simulator will now exit.";
    char message[2048] = {0};
    LoadApiGraphicsStringBoundary(0x9108, title, sizeof(title));
    if (!LoadApiGraphicsStringBoundary(0x9106, message, sizeof(message)))
        CopyApiGraphicsStringBoundary(message, fallback, sizeof(message));

    MSGBOXPARAMSA dialog = {0};
    dialog.cbSize = sizeof(dialog);
    dialog.lpszText = message;
    dialog.lpszCaption = title;
    dialog.dwStyle = 0x50030;
    DWORD threadId;
    HANDLE thread = CreateThread(NULL, 0, ShowG2dFailureDialog, &dialog, 0, &threadId);
    if (thread) {
        WaitForSingleObject(thread, INFINITE);
        DWORD exitCode;
        GetExitCodeThread(thread, &exitCode);
        CloseHandle(thread);
    }
    PostApiGraphicsCloseBoundary(1);
}

// Backend objects publish different interfaces at different offsets.
struct G2dBackendControllerObserved {
    G2dControllerObserved common;
    DWORD backendField20;
    void* backendField24;
    DWORD backendField28;
};
C_ASSERT(offsetof(G2dBackendControllerObserved, backendField24) == 0x24);

struct G2dDxgiControllerObserved {
    G2dBackendControllerObserved common;
    void* factory;
};
C_ASSERT(offsetof(G2dDxgiControllerObserved, factory) == 0x2c);

extern "C" int __stdcall SetApiGraphicsPreparationBoundary(int enabled); // api.dll ordinal 216
extern "C" void __cdecl PrepareG2dDesktopBoundary(); // 206bea50
extern "C" void __cdecl BeginG2dLegacyPreparationBoundary(); // 206edb60
extern "C" void __cdecl EndG2dLegacyPreparationBoundary(); // 206edc80

#include "window_construction.h"
#include "window_initialization.h"

// 20696b90 and 20683270 / slot +0x44. Only AL is defined by the originals.
extern "C" bool __fastcall QueryG2dDxgiRestartSource(G2dControllerObserved*)
{
    return false;
}

extern "C" bool __fastcall QueryG2dLegacyRestartSource(G2dControllerObserved*)
{
    return true;
}

// A zero result acquires the shared backend initialization gate.
// FUNCTION: G2D 0x206988d0
static bool BlockG2dBackendInitialization(G2dControllerObserved* controller)
{
    if (controller->suspendGate || QueryApiQuitBoundary() ||
        (controller->windowsBegin && controller->windowsBegin != controller->windowsEnd) ||
        !ReadApiWindowControllerBoundary()) return true;
    controller->suspendGate = 1;
    void* apiController = ReadApiWindowControllerBoundary();
    if (apiController) apiController = ReadApiWindowControllerBoundary();
    controller->apiWindowState = apiController && G2dSlot<G2dFlagMethod>(apiController, 4)(apiController);
    return false;
}

// Preserve the error even when no secondary windows need attention.
// FUNCTION: G2D 0x20698950
static int CompleteG2dBackendWindows(G2dControllerObserved* controller, int status, bool partial)
{
    if (controller->windowsBegin && controller->windowsBegin != controller->windowsEnd) {
        void* first = controller->windowsBegin[0];
        if (G2dSlot<G2dFlagMethod>(first, 0x48)(first)) {
            SuspendG2dWindows(controller);
            status = -1;
        }
    }
    if (partial) {
        for (size_t i = 1; controller->windowsBegin &&
            i < static_cast<size_t>(controller->windowsEnd - controller->windowsBegin); ++i) {
            void* window = controller->windowsBegin[i];
            G2dSlot<G2dWordMethod>(window, 0x8c)(window, 1);
        }
    }
    if (status == 0 && !controller->deferredSuspend) {
        if (controller->deferredRefresh) {
            RefreshG2dControllerWindows(controller);
            controller->deferredRefresh = 0;
        } else {
            CollectG2dReplacementWindowsBoundary(controller, NULL);
        }
    }
    return status;
}

// 20698a20 and the inline equivalent in 20689b80.
static int FinishG2dBackendInitialization(G2dControllerObserved* controller, int status)
{
    if (status && !QueryApiQuitBoundary()) ReportG2dStartupFailureSource();
    controller->suspendGate = 0;
    if (controller->deferredSuspend) {
        SuspendG2dControllerSource(controller);
        if (!status) status = 0x40002;
    }
    controller->deferredSuspend = 0;
    controller->deferredRefresh = 0;
    return status;
}

// D3D9 slot +0x4c.
// FUNCTION: G2D 0x20689b80
extern "C" int __fastcall InitializeG2dLegacyBackendSource(G2dBackendControllerObserved* backend)
{
    G2dControllerObserved* controller = &backend->common;
    if (BlockG2dBackendInitialization(controller)) return 0x40002;
    int status = 0;
    void* d3d = backend->backendField24;
    if (d3d) {
        int previous = SetApiGraphicsPreparationBoundary(1);
        PrepareG2dDesktopBoundary();
        BeginG2dLegacyPreparationBoundary();
        SetApiGraphicsPreparationBoundary(previous);

        typedef UINT (WINAPI *ReadAdapterCount)(void*);
        UINT count = G2dSlot<ReadAdapterCount>(d3d, 0x10)(d3d);
        if (count > 9) count = 9;
        if (count) {
            bool partial = false;
            for (UINT index = 0; index < count; ++index) {
                void* window = CreateG2dLegacyWindowSource(index);
                if (!window) {
                    status = -1;
                    break;
                }
                AppendG2dBackendWindowSource(controller, window);
                if (InitializeG2dLegacyWindowSource(window) != 0) {
                    partial = true;
                    break;
                }
            }
            status = CompleteG2dBackendWindows(controller, status, partial);
        }
    }
    EndG2dLegacyPreparationBoundary();
    return FinishG2dBackendInitialization(controller, status);
}

// DXGI slot +0x4c. The COM slot calls use stack-based receivers.
// FUNCTION: G2D 0x20693730
extern "C" int __fastcall InitializeG2dDxgiBackendSource(G2dDxgiControllerObserved* backend)
{
    G2dControllerObserved* controller = &backend->common.common;
    if (BlockG2dBackendInitialization(controller)) return 0x40002;

    typedef HRESULT (WINAPI *EnumerateGraphicsObject)(void*, UINT, void**);
    typedef HRESULT (WINAPI *ReadGraphicsDescriptor)(void*, void*);
    typedef ULONG (WINAPI *ReleaseGraphicsObject)(void*);
    UINT windowIndex = 0;
    int status = 0;
    bool partial = false;
    for (UINT adapterIndex = 0; windowIndex < 9 && !status; ++adapterIndex) {
        void* adapter = NULL;
        if (FAILED(G2dSlot<EnumerateGraphicsObject>(backend->factory, 0x1c)(
            backend->factory, adapterIndex, &adapter))) break;

        DWORD adapterDescriptor[0x128 / sizeof(DWORD)];
        G2dSlot<ReadGraphicsDescriptor>(adapter, 0x20)(adapter, adapterDescriptor);
        void* firstOutputWindow = NULL;
        for (UINT outputIndex = 0; windowIndex < 9; ++outputIndex) {
            void* output = NULL;
            if (FAILED(G2dSlot<EnumerateGraphicsObject>(adapter, 0x1c)(adapter, outputIndex, &output)))
                break;
            DWORD outputDescriptor[0x60 / sizeof(DWORD)];
            G2dSlot<ReadGraphicsDescriptor>(output, 0x1c)(output, outputDescriptor);
            void* window = CreateG2dDxgiWindowSource(adapterIndex, windowIndex, outputIndex,
                adapter, output, firstOutputWindow);
            if (!window) {
                status = -1;
                break;
            }
            if (outputIndex == 0) firstOutputWindow = window;
            status = InitializeG2dDxgiWindowSource(window);
            if (status) {
                G2dSlot<G2dWordMethod>(window, 0x9c)(window, 1);
                partial = true;
                break;
            }
            AppendG2dBackendWindowSource(controller, window);
            ++windowIndex;
        }
        G2dSlot<ReleaseGraphicsObject>(adapter, 8)(adapter);
    }
    if (!G2dSlot<G2dStatusMethod>(controller, 0x0c)(controller)) return 0x20001;
    return FinishG2dBackendInitialization(controller, CompleteG2dBackendWindows(controller, status, partial));
}
