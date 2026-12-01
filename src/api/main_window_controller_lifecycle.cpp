// The original table and remaining message dispatcher are source boundaries.
extern void* g_mainWindowControllerTable[]; // 200f2ce0
extern "C" LRESULT __stdcall DispatchRemainingMainWindowMessage(
    UINT message, WPARAM wParam, LPARAM lParam); // 2012f93d

struct MainWindowControllerStorage {
    void** table;
    MainWindowSizingState state;
};
C_ASSERT(sizeof(MainWindowControllerStorage) == 0x6c);
C_ASSERT(offsetof(MainWindowSizingState, ownedBlock) == 0x60 - 4);
C_ASSERT(offsetof(MainWindowSizingState, allowRemoteSession) == 0x40 - 4);

static void ReleaseMainWindowOwnedBlock(MainWindowSizingState& state)
{
    if (state.ownedBlock != NULL) HeapFree(g_privateHeap, 0, state.ownedBlock);
    state.ownedBlock = NULL;
    state.unknown64 = 0;
    state.unknown68 = 0;
}

// 20125350. Initialization order preserves the original configuration call boundary.
extern "C" IdleControllerBoundary* __stdcall InitializeMainWindowController(
    MainWindowControllerStorage* storage, HWND window)
{
    storage->table = g_mainWindowControllerTable;
    MainWindowSizingState& state = storage->state;
    state.window = window;
    state.snapshot = NULL;
    state.controllerOperationDepth = 0;
    state.modeCallbacksEnabled = 0;
    ZeroMemory(state.unknown39, sizeof(state.unknown39));
    state.graphicsTransitionFlag = 0;
    state.inSizeMove = 0;
    state.modalWindowFlag = 0;
    state.unknown3f = 0;
    state.allowRemoteSession = 0;
    ZeroMemory(state.unknown44, sizeof(state.unknown44));
    state.modalDepth = 0;
    state.closeOverride = 0;
    state.modalSavedFocus = NULL;
    state.unknown58 = 0;
    state.ownedBlock = NULL;
    state.unknown64 = 0;
    state.unknown68 = 0;
    __try {
        // The original signed >= 0 or <= 2 test accepts every returned value.
        g_savedControllerWindowMode = GetPrivateProfileIntA(
            "MAIN", "Maximized", g_savedControllerWindowMode, g_configurationFile);
        ReadSelectedConfigurationInt("MAIN", "ALLOW_REMOTE_SESSION", &state.allowRemoteSession, NULL, 0);
        ZeroMemory(&state.clientBounds, sizeof(state.clientBounds));
        ZeroMemory(state.unknown18, sizeof(state.unknown18));
        state.snapshotWidth = 0;
        state.snapshotHeight = 0;
    } __finally {
        if (AbnormalTermination()) ReleaseMainWindowOwnedBlock(state);
    }
    return reinterpret_cast<IdleControllerBoundary*>(storage);
}

// 2012e506. The original receiver is in ESI and is returned after free.
extern "C" IdleControllerBoundary* __stdcall DestroyMainWindowController(
    IdleControllerBoundary* controller)
{
    MainWindowControllerStorage* storage = reinterpret_cast<MainWindowControllerStorage*>(controller);
    storage->table = g_mainWindowControllerTable;
    DeleteMainWindowSnapshot(storage->state);
    ReleaseMainWindowOwnedBlock(storage->state);
    HeapFree(g_privateHeap, 0, storage);
    return controller;
}

// 2012e413. Publish both aliases only after the constructor completes.
extern "C" LRESULT CALLBACK MainWindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    IdleControllerBoundary* controller = g_mainWindowController;
    if (message == WM_NCDESTROY) {
        if (controller != NULL) DestroyMainWindowController(controller);
        g_mainWindowController = NULL;
        g_idleController = NULL;
        controller = NULL;
    }
    if (controller == NULL && g_messageQuitRequested == 0) {
        void* memory;
        AllocatePrivateHeapMemory(1, sizeof(MainWindowControllerStorage),
            &memory, g_factoryZeroInitializeBoundary);
        __try {
            if (memory != NULL)
                controller = InitializeMainWindowController(
                    static_cast<MainWindowControllerStorage*>(memory), window);
        } __finally {
            if (AbnormalTermination() && memory != NULL) HeapFree(g_privateHeap, 0, memory);
        }
        g_mainWindowController = controller;
        g_idleController = controller;
    }
    if (controller == NULL) return DefWindowProcA(window, message, wParam, lParam);

    switch (message) {
    case WM_SETCURSOR: return HandleMainWindowSetCursor(controller, wParam, lParam);
    case WM_CLOSE: return CloseMainWindow(controller, wParam, lParam);
    case WM_COMMAND: return HandleMainWindowCommand(controller, wParam, lParam);
    case WM_PAINT: return PaintMainWindowSizeMove(controller, wParam, lParam);
    case WM_ENTERSIZEMOVE: return EnterMainWindowSizeMove(controller, wParam, lParam);
    case WM_EXITSIZEMOVE: return ExitMainWindowSizeMove(controller, wParam, lParam);
    case 0x465: return HandleMainWindowTimerMessage(controller, wParam, lParam);
    case 0x46b: return RefreshFloatingWindowsMessage(controller, wParam, lParam);
    case 0x46f: return HandleMainWindowGraphicsTransition(controller, wParam, lParam);
    case 0x470: return HandleMainWindowGraphicsCursor(controller);
    default: return DispatchRemainingMainWindowMessage(message, wParam, lParam);
    }
}
