#include <windows.h>
extern "C" HWND g_startupWindow;
extern "C" HANDLE g_startupThread;
extern "C" HINSTANCE g_startupInstance;
extern "C" void __cdecl StopStartupWindow()
{
    if (g_startupWindow != NULL && IsWindow(g_startupWindow)) {
        PostMessageA(g_startupWindow, WM_CLOSE, 0, 0);
        WaitForSingleObject(g_startupThread, INFINITE);
    }
    if (g_startupThread != NULL) {
        CloseHandle(g_startupThread);
        g_startupThread = NULL;
    }
    UnregisterClassA("FlightSimSplash", g_startupInstance);
}
