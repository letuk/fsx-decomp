#include <windows.h>
extern "C" HWND g_startupWindow;
extern "C" HINSTANCE g_startupInstance;
extern "C" HMONITOR g_startupMonitor;
extern "C" LRESULT CALLBACK StartupWindowProcedure(HWND, UINT, WPARAM, LPARAM);
extern "C" DWORD WINAPI StartupWindowThread(void* parameter)
{
    RECT bounds;
    MSG message;
    WNDCLASSA windowClass = {0};
    windowClass.style = 0x40;
    windowClass.lpfnWndProc = StartupWindowProcedure;
    windowClass.hInstance = g_startupInstance;
    windowClass.hCursor = LoadCursorA(NULL, MAKEINTRESOURCEA(0x7f02));
    windowClass.hbrBackground = NULL;
    windowClass.lpszClassName = "FlightSimSplash";
    RegisterClassA(&windowClass);
    g_startupWindow = CreateWindowExA(0x08000000, "FlightSimSplash", NULL,
        0, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, GetDesktopWindow(),
        NULL, g_startupInstance, NULL);
    if (g_startupWindow != NULL) {
        SetWindowLongA(g_startupWindow, GWL_STYLE, static_cast<LONG>(WS_POPUP));
        GetWindowRect(g_startupWindow, &bounds);
        g_startupMonitor = MonitorFromRect(&bounds, 2);
        if (SetEvent(*static_cast<HANDLE*>(parameter))) {
            while (GetMessageA(&message, NULL, 0, 0) > 0) {
                TranslateMessage(&message);
                DispatchMessageA(&message);
            }
            if (g_startupWindow != NULL && IsWindow(g_startupWindow))
                DestroyWindow(g_startupWindow);
            return 0;
        }
    }
    return 1;
}
