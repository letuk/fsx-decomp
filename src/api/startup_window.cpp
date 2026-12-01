#include <windows.h>
extern "C" HGDIOBJ __cdecl CreateStartupImage();
extern "C" DWORD WINAPI StartupWindowThread(void*);
extern "C" HGDIOBJ g_startupImage;
extern "C" HANDLE g_startupThread;
extern "C" HWND g_startupWindow;
extern "C" HWND __cdecl StartStartupWindow()
{
    HANDLE readyEvent = NULL;
    readyEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (readyEvent == NULL) return NULL;
    g_startupImage = CreateStartupImage();
    if (g_startupImage != NULL) {
        DWORD threadId;
        g_startupThread = CreateThread(NULL, 0, StartupWindowThread,
                                           &readyEvent, 0, &threadId);
        if (g_startupThread != NULL) {
            HANDLE handles[2] = { g_startupThread, readyEvent };
            DWORD waitResult = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
            if (waitResult != WAIT_OBJECT_0 + 1) {
                if (waitResult != WAIT_OBJECT_0)
                    PostThreadMessageA(threadId, WM_QUIT, 0, 0);
                CloseHandle(g_startupThread);
                g_startupThread = NULL;
            }
        }
    }
    if (readyEvent != NULL) CloseHandle(readyEvent);
    if (g_startupThread == NULL) {
        if (g_startupImage != NULL) {
            DeleteObject(g_startupImage);
            g_startupImage = NULL;
        }
        return NULL;
    }
    return g_startupWindow;
}
