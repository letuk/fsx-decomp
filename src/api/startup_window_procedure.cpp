#include <windows.h>
extern "C" HDC g_startupMemoryDc;
extern "C" HGDIOBJ g_startupImage;
extern "C" HGDIOBJ g_startupPreviousObject;
extern "C" HWND g_startupWindow;
// Original2013b19a takes rectangle in EAX; explicit source-only ABI boundary.
extern "C" void __stdcall GetSplashRectangleSourceBoundary(RECT*);
extern "C" LRESULT CALLBACK StartupWindowProcedure(HWND window, UINT message,
                                                       WPARAM word, LPARAM parameter)
{
    switch (message) {
    case WM_CREATE: {
        HDC dc = GetDC(window);
        g_startupMemoryDc = CreateCompatibleDC(dc);
        g_startupPreviousObject = SelectObject(g_startupMemoryDc, g_startupImage);
        ReleaseDC(window, dc);
        break;
    }
    case WM_DESTROY:
        SelectObject(g_startupMemoryDc, g_startupPreviousObject);
        DeleteObject(g_startupImage);
        DeleteDC(g_startupMemoryDc);
        g_startupPreviousObject = NULL;
        g_startupImage = NULL;
        g_startupMemoryDc = NULL;
        g_startupWindow = NULL;
        PostQuitMessage(0);
        break;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        BitBlt(dc, paint.rcPaint.left, paint.rcPaint.top,
            paint.rcPaint.right - paint.rcPaint.left,
            paint.rcPaint.bottom - paint.rcPaint.top, g_startupMemoryDc,
            paint.rcPaint.left, paint.rcPaint.top, SRCCOPY);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_ERASEBKGND: return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATEANDEAT;
    case WM_DISPLAYCHANGE:
        if (IsWindowVisible(window)) {
            RECT bounds;
            GetSplashRectangleSourceBoundary(&bounds);
            SetWindowPos(window, NULL, bounds.left, bounds.top, 800, 600, 0x2455);
        }
        break;
    case WM_NCCALCSIZE:
        if (word != 0) {
            NCCALCSIZE_PARAMS* bounds = reinterpret_cast<NCCALCSIZE_PARAMS*>(parameter);
            bounds->rgrc[2] = bounds->rgrc[0];
        }
        return 0;
    case WM_NCHITTEST: return HTCLIENT;
    }
    return DefWindowProcA(window, message, word, parameter);
}
