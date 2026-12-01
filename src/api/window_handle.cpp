#include "application_boundary.h"
HWND ApplicationBoundary::GetWindowHandle(int windowId)
{
    HWND window = NULL;
    if (windowId == 0)
        window = g_mainWindowHandle;
    return window;
}
