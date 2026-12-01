#include <vector>

extern "C" bool __cdecl QueryGraphicsTransitionReadyBoundary(); // g2d.dll ordinal 61
extern "C" void __cdecl HandleMainWindowGraphicsFailureSource(); // g2d.dll ordinal 65
extern "C" void __stdcall ReadTransitionWindowsBoundary(
    ClipWindowObserved*** windows, DWORD* count, DWORD selector); // window.dll ordinal 15
extern "C" void __stdcall ReleaseTransitionWindowsBoundary(
    ClipWindowObserved*** windows); // window.dll ordinal 16

C_ASSERT(offsetof(MainWindowSizingState, controllerOperationDepth) == 0x34 - 4);
C_ASSERT(offsetof(MainWindowSizingState, graphicsTransitionFlag) == 0x3c - 4);
C_ASSERT(offsetof(ClipWindowLinkObserved, contextState) == 0x10);

typedef HWND (__thiscall *GraphicsTransitionWindow)(void*, DWORD);
typedef void* (__thiscall *GraphicsTransitionLookup)(void*, HWND);

static HWND ReadGraphicsTransitionWindow(DWORD index)
{
    void* graphics = GetGraphicsControllerSource();
    return GraphicsClipSlot<GraphicsTransitionWindow>(graphics, 4)(graphics, index);
}

// 20126346. Record the graphics parent index before temporarily moving the HWND.
static void MoveTransitionWindowsToMain()
{
    ClipWindowObserved** windows = NULL;
    DWORD count = 0;
    ReadTransitionWindowsBoundary(&windows, &count, 0);
    for (DWORD i = 0; i < count; ++i) {
        ClipWindowObserved* window = windows[i];
        if (!window || !window->link) continue;
        ClipWindowLinkObserved& link = *window->link;
        link.contextState = 0xffffffffu;
        if ((window->flags & 0x40000000) == 0 && window->cachedGraphicsWindow &&
            GetParent(link.window) != g_mainWindowHandle) {
            void* graphicsWindow = window->cachedGraphicsWindow;
            link.contextState = GraphicsClipSlot<GraphicsClipIndex>(graphicsWindow, 0x30)(graphicsWindow);
            SetParent(link.window, g_mainWindowHandle);
        }
    }
    ReleaseTransitionWindowsBoundary(&windows);
}

// 201263e4. Release the window array before sending any synchronous refresh.
static void RestoreTransitionWindowParents()
{
    std::vector<HWND> restoredWindows;
    ClipWindowObserved** windows = NULL;
    DWORD count = 0;
    ReadTransitionWindowsBoundary(&windows, &count, 0);
    for (DWORD i = 0; i < count; ++i) {
        ClipWindowObserved* window = windows[i];
        if (!window || !window->link || (window->flags & 0x40000000) != 0) continue;
        ClipWindowLinkObserved& link = *window->link;
        if (link.contextState == 0xffffffffu) continue;
        HWND parent = ReadGraphicsTransitionWindow(link.contextState);
        if (parent) {
            SetParent(link.window, parent);
            restoredWindows.push_back(link.window);
        }
        link.contextState = 0xffffffffu;
    }
    ReleaseTransitionWindowsBoundary(&windows);
    for (size_t i = 0; i < restoredWindows.size(); ++i)
        SendMessageA(restoredWindows[i], 0x467, 0, 0);
}

// 201252a6.
static BOOL CALLBACK RefreshGraphicsTransitionChild(HWND window, LPARAM)
{
    SendMessageA(window, 0x46c, 0, 0);
    return TRUE;
}

static void ApplyGraphicsTransition()
{
    void* graphics = GetGraphicsControllerSource();
    if (GraphicsClipSlot<GraphicsClipIndex>(graphics, 0x10)(graphics) != 0)
        HandleMainWindowGraphicsFailureSource();
}

static void CompleteGraphicsTransition()
{
    void* graphics = GetGraphicsControllerSource();
    GraphicsClipSlot<GraphicsClipNotify>(graphics, 0x38)(graphics);
}

// 2012f4f7. DefWindowProcA supplies the result on all branches.
static LRESULT HandleMainWindowGraphicsTransition(IdleControllerBoundary* controller,
    WPARAM wParam, LPARAM lParam)
{
    MainWindowSizingState& state = ReadMainWindowSizingState(controller);
    ControllerModeState& mode = ReadControllerModeState(controller);
    // Slot +0x0c, target 2012543c. The import's low byte is also stored at +0x39.
    mode.clipRefreshEnabled = static_cast<BYTE>(QueryGraphicsTransitionReadyBoundary());
    if (!mode.clipRefreshEnabled) {
        if (GetGraphicsControllerSource()) {
            if (mode.modeCallbacksEnabled) MoveTransitionWindowsToMain();
            void* graphics = GetGraphicsControllerSource();
            GraphicsClipSlot<GraphicsClipNotify>(graphics, 0x14)(graphics);
        }
        state.graphicsTransitionFlag = 1;
    } else if (!mode.clipRefreshOverride) {
        state.graphicsTransitionFlag = 1;
    } else {
        if (mode.modeCallbacksEnabled) {
            bool suspendedModal = mode.mode == 2;
            if (suspendedModal) controller->LeaveModalWindow();
            if (g_mainWindowEvent) g_mainWindowEvent(0x20025, wParam, 0);
            MoveTransitionWindowsToMain();
            state.controllerOperationDepth = static_cast<LONG>(static_cast<DWORD>(state.controllerOperationDepth) + 1);
            ApplyGraphicsTransition();
            state.controllerOperationDepth = static_cast<LONG>(static_cast<DWORD>(state.controllerOperationDepth) - 1);
            CompleteGraphicsTransition();
            RestoreTransitionWindowParents();
            if (g_mainWindowEvent) g_mainWindowEvent(0x20026, wParam, 0);
            SetCursorOverride(1);
            void* graphics = GetGraphicsControllerSource();
            DWORD count = GraphicsClipSlot<GraphicsClipIndex>(graphics, 0x0c)(graphics);
            for (DWORD i = 0; i < count; ++i) {
                HWND window = ReadGraphicsTransitionWindow(i);
                if (window) PostMessageA(window, WM_SIZE, 0, 0);
            }
            ReorderClipWindows();
            SetCursorOverride(0);
            if (suspendedModal) controller->EnterModalWindow();
        } else {
            ApplyGraphicsTransition();
            CompleteGraphicsTransition();
            EnumChildWindows(state.window, RefreshGraphicsTransitionChild, 0);
        }
        state.graphicsTransitionFlag = 0;
        controller->RefreshVisibleWindows();
    }
    return DefWindowProcA(state.window, 0x46f, wParam, lParam);
}

// 2012f694 and the 0x470 dispatch gate at 2012fccc.
static LRESULT HandleMainWindowGraphicsCursor(IdleControllerBoundary* controller)
{
    if (!ReadMainWindowSizingState(controller).modeCallbacksEnabled ||
        !GetGraphicsControllerSource()) return 0;
    void* graphics = GetGraphicsControllerSource();
    void* window = GraphicsClipSlot<GraphicsTransitionLookup>(graphics, 0x1c)(
        graphics, g_mainWindowHandle);
    if (window) {
        SetCursor(LoadCursorA(NULL, IDC_WAIT));
        GraphicsClipSlot<GraphicsClipWord>(window, 0x88)(window, 1);
    }
    return 0;
}
