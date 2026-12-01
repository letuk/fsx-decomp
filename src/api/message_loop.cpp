#include "application_boundary.h"
#include "window_controller.h"
// Included after main_keyboard_hook.cpp: shared observed mode interface/global.
// Original globals, names reconstructed; storage and final linking remain open.
extern HHOOK g_foregroundIdleHook;              // 2020d010
extern int g_idleHookEnabled;                  // 2020e04c
extern int g_legacyWindowsPlatform;             // 201f9954, initially -1
extern int g_messageStartupMode;               // 201f9500
extern int g_messageQuitRequested;             // 2020e044
extern unsigned int g_idleIterationCount;      // 2020e2e8
extern int g_idleReentrancy;                   // 2020e2e4
extern int g_idleUnthrottled;                  // 2020e040
extern unsigned int g_idleClockFlags;          // 2020e674
extern DWORD g_idleLastTick;                   // 2020e670
extern int g_cursorSuppressed;                 // 201f7160
extern int g_cursorSuppressionEnabled;         // 201f7164
extern void (__cdecl *g_applicationIdleCallback)(); // 2020e02c
extern void* g_messageStartupCallbacks;        // 2020bba8
extern void __stdcall DispatchCallbackListSource(void**, unsigned int, unsigned int); // 200f67bd
extern int __stdcall FilterApplicationMessage(MSG*); // 2013a766
extern "C" __declspec(dllimport) int __stdcall UI_PreTranslateMessage(MSG*);
extern "C" __declspec(dllimport) bool __stdcall ImeUi_IgnoreHotKey(MSG*);
extern CurrentMessageCallbackBoundary g_currentMessageCallback;

// Original 2012294b. Reentrant result -1 remains distinct from no work (0).
extern "C" int __cdecl RunApplicationIdle()
{
    if (g_idleReentrancy != 0) return -1;
    g_idleReentrancy = 1;
    bool dispatch = g_idleController != NULL && g_idleController->QueryActive();
    if (!dispatch) {
        dispatch = g_idleUnthrottled != 0;
        if (!dispatch) {
            if ((g_idleClockFlags & 1) == 0) {
                g_idleClockFlags |= 1;
                g_idleLastTick = GetTickCount();
            }
            if (GetTickCount() - g_idleLastTick >= 32) {
                g_idleLastTick = GetTickCount();
                dispatch = true;
            }
        }
    }
    int result = 0;
    if (dispatch && g_applicationIdleCallback != NULL) {
        g_applicationIdleCallback();
        result = 1;
    }
    --g_idleReentrancy;
    if (g_windowModeBoundary->QueryCursorState() == 0 &&
        g_cursorSuppressed == 0 && g_cursorSuppressionEnabled != 0 &&
        GetCapture() == NULL) {
        g_cursorSuppressed = -1;
        SetCursor(NULL);
    }
    return result;
}

// Original 20122a0b. EAX from CallNextHookEx survives cookie check and RET12.
extern "C" LRESULT CALLBACK ForegroundIdleHook(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == 0 && g_idleHookEnabled != 0 && IsWindowEnabled(g_hookMainWindow)) {
        MSG message;
        while (!PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE)) RunApplicationIdle();
        if (g_legacyWindowsPlatform == -1) {
            OSVERSIONINFOA version;
            version.dwOSVersionInfoSize = sizeof(version);
            GetVersionExA(&version);
            g_legacyWindowsPlatform = version.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS;
        }
        if (g_legacyWindowsPlatform == 0) PostMessageA(NULL, 0, 0, 0);
    }
    return CallNextHookEx(g_foregroundIdleHook, code, wParam, lParam);
}

// Original 20122ae1..20122c49. No application replacement/runtime claim.
int __cdecl RunApplicationMessageLoopBody()
{
    g_foregroundIdleHook = SetWindowsHookExA(WH_FOREGROUNDIDLE, ForegroundIdleHook,
        NULL, GetCurrentThreadId());
    DispatchCallbackListSource(&g_messageStartupCallbacks, 0, 0);
    if (g_messageStartupMode == 0) {
        g_messageQuitRequested = 1;
        PostMessageA(g_hookMainWindow, WM_COMMAND, 0x110a, 1);
    }
    for (;;) {
        MSG localMessage;
        MSG* message = g_currentMessageCallback == NULL ? NULL : g_currentMessageCallback();
        if (message == NULL) message = &localMessage;
        while (PeekMessageA(message, NULL, 0, 0, PM_REMOVE)) {
            if (message->message == WM_QUIT) {
                ClipCursor(NULL);
                UnhookWindowsHookEx(g_foregroundIdleHook);
                return 0;
            }
            if (FilterApplicationMessage(message) == 0 &&
                UI_PreTranslateMessage(message) == 0 && !ImeUi_IgnoreHotKey(message)) {
                TranslateMessage(message);
                DispatchMessageA(message);
            }
        }
        if (g_messageQuitRequested != 0) PostQuitMessage(0);
        if (RunApplicationIdle() == 0) Sleep(20);
        else if (!g_windowModeBoundary->QueryBusy()) Sleep(0);
        if (!g_windowModeBoundary->QueryBusy() && ++g_idleIterationCount > 30) {
            g_windowModeBoundary->IdleMaintenance();
            g_idleIterationCount = 0;
        }
    }
}
