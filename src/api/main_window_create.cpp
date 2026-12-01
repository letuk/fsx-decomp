extern "C" void __cdecl InitializeSimPropSource(); // 200e13e0, simprop.dll
extern "C" void __cdecl StartMainWindowGraphicsSource(); // 200e1328, g2d.dll ordinal 1
extern "C" void __cdecl HandleMainWindowGraphicsFailureSource(); // 200e1324, g2d.dll ordinal 65
extern "C" void WINAPI InitializeStartupCommonControlsSource(); // 200e1c28, comctl32.dll ordinal 17
extern "C" void __cdecl ShutDownMainWindowServicesSource(); // 200f7c66
extern "C" void __cdecl ShutDownMainWindowGraphicsSource(); // 200e1320, g2d.dll ordinal 2
extern "C" void __cdecl ShutDownSimPropSource(); // 200e13dc, simprop.dll
extern "C" char g_startupWorkingDirectory[]; // 2020d360

typedef BOOL (WINAPI *RegisterStartupSession)(HWND, DWORD);
static RegisterStartupSession g_registerStartupSession; // 2020d01c
BOOL (WINAPI *g_mainWindowCloseHook)(HWND); // 2020d014
HMODULE g_startupSessionModule; // 2020de74

// Window creation and graphics startup phase of 2012205d.
extern "C" BOOL __stdcall CreateMainStartupWindow(const RECT* bounds)
{
    InitializeSimPropSource();
    HWND hwnd = CreateWindowExA(WS_EX_APPWINDOW, "FS98MAIN", "", WS_OVERLAPPEDWINDOW,
        20000, 20000, bounds->right - bounds->left, bounds->bottom - bounds->top,
        NULL, NULL, g_mainWindowInstance, NULL);
    // Both reconstruction names represent the original HWND at 2020e010.
    g_mainWindowHandle = hwnd;
    g_hookMainWindow = hwnd;
    if (hwnd == NULL) {
        ReportPanelWindowError(0xf001, 0, 0);
        return FALSE;
    }

    IdleControllerBoundary* controller = g_idleController;
    g_windowModeBoundary = reinterpret_cast<WindowModeBoundary*>(controller);
    typedef void (__thiscall *SetStartupBounds)(void*, RECT);
    GraphicsClipSlot<SetStartupBounds>(controller, 0x3c)(controller, *bounds);
    StartMainWindowGraphicsSource();
    if (g_messageQuitRequested != 0) return FALSE;

    void* graphics = GetGraphicsControllerSource();
    typedef int (__thiscall *QueryStartupGraphics)(void*);
    if (GraphicsClipSlot<QueryStartupGraphics>(graphics, 0x10)(graphics) == -1) {
        HandleMainWindowGraphicsFailureSource();
        return FALSE;
    }
    return TRUE;
}

// Completion phase of 2012205d, beginning at 20122587.
extern "C" BOOL __cdecl CompleteMainWindowStartup()
{
    g_registerStartupSession = NULL;
    g_mainWindowCloseHook = NULL;
    g_startupSessionModule = LoadLibraryA("WTSAPI32.DLL");
    if (g_startupSessionModule != NULL) {
        g_registerStartupSession = reinterpret_cast<RegisterStartupSession>(
            GetProcAddress(g_startupSessionModule, "WTSRegisterSessionNotification"));
        g_mainWindowCloseHook = reinterpret_cast<BOOL (WINAPI *)(HWND)>(
            GetProcAddress(g_startupSessionModule, "WTSUnRegisterSessionNotification"));
    }
    if (g_registerStartupSession != NULL && g_mainWindowCloseHook != NULL)
        g_registerStartupSession(g_mainWindowHandle, 0);

    InitializeStartupCommonControlsSource();
    g_keyboardHook = SetWindowsHookExA(WH_KEYBOARD, MainKeyboardHook, NULL, GetCurrentThreadId());
    return TRUE;
}

// 2012260f. The close handler owns WTS session unregistration.
extern "C" void __cdecl ShutDownApplicationModules()
{
    UnhookWindowsHookEx(g_keyboardHook);
    UnregisterClassA("FS98MAIN", g_mainWindowInstance);
    UnregisterClassA("FS98CHILD", g_mainWindowInstance);
    UnregisterClassA("FS98SHADOW", g_mainWindowInstance);
    UnregisterClassA("FS98DLG3D", g_mainWindowInstance);
    ShutDownMainWindowServicesSource();
    ShutDownMainWindowGraphicsSource();
    ShutDownSimPropSource();
    if (g_languageModule != NULL) {
        FreeLibrary(g_languageModule);
        g_languageModule = NULL;
    }
    if (g_startupSessionModule != NULL) {
        FreeLibrary(g_startupSessionModule);
        g_startupSessionModule = NULL;
    }
    SetCurrentDirectoryA(g_startupWorkingDirectory);
    ManageFontResources(0);
}
