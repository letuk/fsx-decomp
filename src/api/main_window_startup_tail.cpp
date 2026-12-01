extern DWORD g_applicationReady; // 2020dea0
extern void (WINAPI *g_applicationReadyCallback)(int); // 2020e034
extern int g_timerCursorGate; // 2020e03c
extern int g_cursorSuppressed; // 201f7160

struct ApplicationVersionState {
    DWORD size, major, minor, build, extra;
};
extern ApplicationVersionState g_applicationVersionState; // 2020e0c8
extern void __cdecl OnStartupVersionEvent(ULONG_PTR, ULONG_PTR); // 2013e44a

// 2013e4d4. Reuse the owner also used by the Initialize wrapper.
static void PublishStartupVersion()
{
    g_applicationVersionState.size = 0x48;
    g_applicationVersionState.major = 10;
    g_applicationVersionState.minor = 0;
    g_applicationVersionState.build = 0xf0c5;
    g_applicationVersionState.extra = 0;
    g_initializeCallbackRegistryBoundary.Register(&OnStartupVersionEvent, 0, 0, 0);
}

// 201228f0. The original uses RET 0x14, matching the multimedia callback.
extern "C" void CALLBACK MainWindowMultimediaTimer(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR)
{
    if (g_windowModeBoundary->QueryCursorState() <= 1 &&
        (g_timerActivityFirst != NULL || g_timerActivitySecond != NULL)) {
        PostMessageA(g_hookMainWindow, 0x465, 0, 0);
    }
    if (g_timerCursorGate == 0 && g_cursorSuppressed != 0 && g_cursorSuppressed != -1)
        g_cursorSuppressed = static_cast<int>(static_cast<DWORD>(g_cursorSuppressed) - 1);
}

// 20120d8d. Called after the original pre-readiness cancellation check.
extern "C" int __cdecl FinishApplicationStartup()
{
    g_applicationReady = 1;
    PublishStartupVersion();
    g_applicationCloseCallbackEnabled = 1;
    g_applicationReadyCallback(1);
    bool quitRequested = g_messageQuitRequested != 0;
    g_idleUnthrottled = 0;
    if (quitRequested) return 1;

    if (!g_windowModeBoundary->QueryMode()) g_idleController->Unknown28();
    UpdateWindow(g_hookMainWindow);
    SetActiveWindow(g_hookMainWindow);
    SetFocus(g_hookMainWindow);

    TIMECAPS caps;
    bool timerSupported = timeGetDevCaps(&caps, sizeof(caps)) == TIMERR_NOERROR;
    if (timerSupported) {
        UINT period = caps.wPeriodMin > 50 ? caps.wPeriodMin : 50;
        if (period >= caps.wPeriodMax) period = caps.wPeriodMax;
        g_mainWindowTimerPeriod = period;
        timerSupported = period == 50;
    }
    if (timerSupported) {
        timeBeginPeriod(50);
        g_mainWindowTimerId = timeSetEvent(50, 20, MainWindowMultimediaTimer, 0, TIME_PERIODIC);
    } else {
        PostMainWindowCloseCommand(1);
    }
    PostMessageA(g_hookMainWindow, 0x46b, 0, 0);
    return 1;
}

static LRESULT HandleMainWindowTimerMessage(
    IdleControllerBoundary* controller, WPARAM wParam, LPARAM lParam)
{
    ProcessMainWindowTimerWork();
    return DefWindowProcA(ReadMainWindowSizingState(controller).window, 0x465, wParam, lParam);
}

static BOOL CALLBACK RefreshFloatingStartupWindow(HWND window, LPARAM)
{
    char name[256];
    GetClassNameA(window, name, sizeof(name));
    if (_stricmp(name, "FS98FLOAT") == 0) SendMessageA(window, 0x467, 0, 0);
    return TRUE;
}

// 2012f3e8 and visitor 20125085.
static LRESULT RefreshFloatingWindowsMessage(
    IdleControllerBoundary* controller, WPARAM wParam, LPARAM lParam)
{
    EnumThreadWindows(GetCurrentThreadId(), RefreshFloatingStartupWindow, 0);
    return DefWindowProcA(ReadMainWindowSizingState(controller).window, 0x46b, wParam, lParam);
}
