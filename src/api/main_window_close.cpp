#include <mmsystem.h>

extern int g_messageQuitRequested; // 2020e044
extern int g_idleUnthrottled; // 2020e040
extern void (__cdecl *g_applicationIdleCallback)(); // 2020e02c
extern BOOL (WINAPI *g_unregisterDeviceNotification)(HDEVNOTIFY); // 2020e110
extern HDEVNOTIFY g_mainWindowDeviceNotification; // 2020e114
extern BOOL (WINAPI *g_mainWindowCloseHook)(HWND); // 2020d014, WTS unregister
extern UINT g_mainWindowTimerId; // 2020e018
extern UINT g_mainWindowTimerPeriod; // 2020e014
extern void (__cdecl *g_applicationCloseCallback)(); // 2020e038
extern DWORD g_applicationCloseCallbackEnabled; // 2020e048
extern "C" void __cdecl CallDemoCloseOrdinal7(); // api.dll IAT 200e123c

C_ASSERT(offsetof(MainWindowSizingState, modalDepth) == 0x4c - 4);
C_ASSERT(offsetof(MainWindowSizingState, closeOverride) == 0x50 - 4);

// 2012edbb. The original controller is passed in ESI.
extern "C" LRESULT __stdcall CloseMainWindow(
    IdleControllerBoundary* controller, WPARAM wParam, LPARAM lParam)
{
    MainWindowSizingState& state = ReadMainWindowSizingState(controller);
    if (state.modalDepth > 0 || (g_idleUnthrottled != 0 && state.closeOverride == 0)) {
        CallDemoCloseOrdinal7();
        return TerminateProcess(GetCurrentProcess(), 0);
    }

    if (g_unregisterDeviceNotification != NULL && g_mainWindowDeviceNotification != NULL)
        g_unregisterDeviceNotification(g_mainWindowDeviceNotification);
    if (g_mainWindowCloseHook != NULL) g_mainWindowCloseHook(state.window);
    timeKillEvent(g_mainWindowTimerId);
    timeEndPeriod(g_mainWindowTimerPeriod);
    bool alreadyQuitting = g_messageQuitRequested != 0;
    g_mainWindowEvent = NULL;
    g_applicationIdleCallback = NULL;
    if (!alreadyQuitting) {
        g_messageQuitRequested = 1;
        controller->Unknown24();
    }
    if (g_applicationCloseCallback != NULL && g_applicationCloseCallbackEnabled != 0)
        g_applicationCloseCallback();
    return DefWindowProcA(state.window, WM_CLOSE, wParam, lParam);
}

// 2012df8e, export 4. Hide precedes the synchronous WM_CLOSE.
extern "C" int __cdecl SendMainWindowClose()
{
    IdleControllerBoundary* controller = g_idleController;
    g_messageQuitRequested = 1;
    controller->Unknown24();
    SendMessageA(g_hookMainWindow, WM_CLOSE, 0, 0);
    return 1;
}

// 2012dfbd, export 5. The complete LPARAM is also the quit-flag condition.
extern "C" int __stdcall PostMainWindowCloseCommand(LPARAM commandData)
{
    if (commandData != 0) g_messageQuitRequested = 1;
    PostMessageA(g_hookMainWindow, WM_COMMAND, 0x110a, commandData);
    return 1;
}
