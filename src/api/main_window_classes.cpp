#include <windows.h>
extern "C" HINSTANCE g_mainWindowInstance;
extern "C" LRESULT CALLBACK MainChildWindowProcedure(HWND, UINT, WPARAM, LPARAM);
extern "C" LRESULT CALLBACK MainWindowProcedure(HWND, UINT, WPARAM, LPARAM);
extern "C" LRESULT CALLBACK DialogPanelWindowProcedure(HWND, UINT, WPARAM, LPARAM);
ATOM g_dialogPanelWindowClassAtom; // 2020de84
extern "C" LRESULT CALLBACK PanelShadowWindowProcedure(HWND, UINT, WPARAM, LPARAM);
extern "C" LRESULT CALLBACK FloatingPanelWindowProcedure(HWND, UINT, WPARAM, LPARAM);

// FS98FLOAT registration block in 2012205d.
extern "C" bool __cdecl RegisterFloatingPanelWindowClass()
{
    WNDCLASSA windowClass = {0x4003, FloatingPanelWindowProcedure, 0, 0,
        g_mainWindowInstance, NULL, LoadCursorA(NULL, MAKEINTRESOURCEA(0x7f00)),
        static_cast<HBRUSH>(GetStockObject(4)), NULL, "FS98FLOAT"};
    return RegisterClassA(&windowClass) != 0;
}

extern "C" bool __cdecl RegisterPanelShadowWindowClass()
{
    WNDCLASSA windowClass = { 0x4003, PanelShadowWindowProcedure, 0, 0,
        g_mainWindowInstance, NULL, LoadCursorA(NULL, MAKEINTRESOURCEA(0x7f00)),
        static_cast<HBRUSH>(GetStockObject(4)), NULL, "FS98SHADOW" };
    return RegisterClassA(&windowClass) != 0;
}

// FS98DLG3D block in 2012205d.
extern "C" bool __cdecl RegisterDialogPanelWindowClass()
{
    WNDCLASSA windowClass = { 0x4003, DialogPanelWindowProcedure, 0, 0,
        g_mainWindowInstance, NULL, LoadCursorA(NULL, MAKEINTRESOURCEA(0x7f00)),
        static_cast<HBRUSH>(GetStockObject(4)), NULL, "FS98DLG3D" };
    g_dialogPanelWindowClassAtom = RegisterClassA(&windowClass);
    return g_dialogPanelWindowClassAtom != 0;
}

// FS98MAIN registration block of 2012205d. Caller owns error reporting.
extern "C" bool __cdecl RegisterMainWindowClass()
{
    WNDCLASSA windowClass;
    windowClass.style = 3;
    windowClass.lpfnWndProc = MainWindowProcedure;
    windowClass.cbClsExtra = 0;
    windowClass.cbWndExtra = 0;
    windowClass.hInstance = g_mainWindowInstance;
    windowClass.hIcon = LoadIconA(windowClass.hInstance, MAKEINTRESOURCEA(0x65));
    windowClass.hCursor = LoadCursorA(NULL, MAKEINTRESOURCEA(0x7f00));
    windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(4));
    windowClass.lpszMenuName = NULL;
    windowClass.lpszClassName = "FS98MAIN";
    return RegisterClassA(&windowClass) != 0;
}
extern "C" bool __cdecl RegisterMainChildClass()
{
    WNDCLASSA windowClass;
    windowClass.style = 0x4003;
    windowClass.lpfnWndProc = MainChildWindowProcedure;
    windowClass.cbClsExtra = 0;
    windowClass.cbWndExtra = 0;
    windowClass.hInstance = g_mainWindowInstance;
    windowClass.hIcon = NULL;
    windowClass.hCursor = LoadCursorA(NULL, MAKEINTRESOURCEA(0x7f00));
    windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(4));
    windowClass.lpszMenuName = NULL;
    windowClass.lpszClassName = "FS98CHILD";
    return RegisterClassA(&windowClass) != 0;
}

extern "C" DWORD __stdcall ReportPanelWindowError(DWORD code, DWORD argument, DWORD flags);

// Class registration phase of 2012205d. The enclosing startup owns its other phases.
extern "C" bool __cdecl RegisterStartupWindowClasses()
{
    if (!RegisterMainWindowClass()) {
        ReportPanelWindowError(0xf002, 0, 0);
        return false;
    }
    if (!RegisterMainChildClass() || !RegisterFloatingPanelWindowClass() ||
        !RegisterPanelShadowWindowClass() || !RegisterDialogPanelWindowClass()) {
        ReportPanelWindowError(0xf005, 0, 0);
        return false;
    }
    return true;
}
