static DWORD g_floatingPanelGeometryPending; // 2020e444
static HWND g_floatingPanelSizingWindow; // 2020e448

// 2012b579.
static bool CanResizeFloatingPanel(ClipWindowObserved* window)
{
    return window != NULL && ((window->flags & 0x80400) != 0 ||
        PanelGeometryField(window, 0x60) != PanelGeometryField(window, 0x68) ||
        PanelGeometryField(window, 0x64) != PanelGeometryField(window, 0x6c));
}

// 2013f199 and 2013f0d4.
static void UpdateFloatingPanelGeometry(HWND hwnd, ClipWindowObserved* window, UINT message)
{
    if (window == NULL || window->link == NULL || GetParent(window->link->window) != hwnd) return;
    ClipWindowLinkObserved* link = window->link;
    RECT bounds;
    if (message == WM_SIZE) {
        GetClientRect(hwnd, &bounds);
        MoveWindow(link->window, 0, 0, bounds.right, bounds.bottom, TRUE);
        GetWindowRect(hwnd, &bounds);
        PanelGeometryField(window, 0x58) = bounds.right - bounds.left;
        PanelGeometryField(window, 0x5c) = bounds.bottom - bounds.top;
    } else {
        GetWindowRect(hwnd, &bounds);
        PanelGeometryField(window, 0x50) = bounds.left;
        PanelGeometryField(window, 0x54) = bounds.top;
    }
    SendMessageA(link->window, message, 0, 0);
    GetClientRect(hwnd, &bounds);
    MapWindowPoints(hwnd, g_mainWindowHandle, reinterpret_cast<POINT*>(&bounds), 2);
    RECT controllerBounds;
    GraphicsClipSlot<GraphicsClipRect>(g_idleController, 0x34)(
        g_idleController, &controllerBounds);
    if (message == WM_MOVE) {
        window->left = bounds.left - controllerBounds.left;
        window->top = bounds.top - controllerBounds.top;
    }
    window->width = bounds.right - bounds.left;
    window->height = bounds.bottom - bounds.top;
}

static void UpdateFloatingPanelAndHost(HWND hwnd, ClipWindowObserved* window, UINT message)
{
    UpdateFloatingPanelGeometry(hwnd, window, message);
    void* menu = QueryPanelMenuHostSource(hwnd, &g_panelMenuInterfaceId);
    if (menu != NULL) {
        typedef ClipWindowObserved* (__stdcall *ReadHostRecord)(void*);
        ClipWindowObserved* record = GraphicsClipSlot<ReadHostRecord>(menu, 0x40)(menu);
        UpdateFloatingPanelGeometry(hwnd, record, message);
    }
}

static void ForwardFloatingPanelSizeMove(HWND hwnd, ClipWindowLinkObserved* link,
    UINT message, WPARAM wParam, LPARAM lParam)
{
    g_floatingPanelGeometryPending = 0;
    if (link != NULL) SendMessageA(link->window, message, wParam, lParam);
    void* menu = QueryPanelMenuHostSource(hwnd, &g_panelMenuInterfaceId);
    if (menu != NULL) {
        typedef HWND (__stdcall *ReadHostWindow)(void*);
        HWND host = GraphicsClipSlot<ReadHostWindow>(menu, 0x44)(menu);
        SendMessageA(host, message, wParam, lParam);
    }
}

static void AdjustFloatingPanelTrackSize(POINT& point, DWORD style, DWORD exStyle)
{
    RECT bounds = {0, 0, point.x, point.y};
    AdjustWindowRectEx(&bounds, style, FALSE, exStyle);
    point.x = bounds.right - bounds.left;
    point.y = bounds.bottom - bounds.top;
}

// 2013e9a8.
extern "C" LRESULT CALLBACK FloatingPanelWindowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    ClipWindowObserved* window = static_cast<ClipWindowObserved*>(GetPropA(hwnd, PanelWindowProperty()));
    ClipWindowLinkObserved* link = window != NULL ? window->link : NULL;
    switch (message) {
    case WM_CREATE: {
        CREATESTRUCTA* creation = reinterpret_cast<CREATESTRUCTA*>(lParam);
        if (creation->lpCreateParams == NULL) RemovePropA(hwnd, PanelWindowProperty());
        else SetPropA(hwnd, PanelWindowProperty(), creation->lpCreateParams);
        break;
    }
    case WM_DESTROY:
        RemovePropA(hwnd, PanelWindowProperty());
        break;
    case WM_MOVE:
    case WM_SIZE:
        if (g_floatingPanelSizingWindow == hwnd)
            g_floatingPanelGeometryPending |= message == WM_MOVE ? 1 : 2;
        else UpdateFloatingPanelAndHost(hwnd, window, message);
        break;
    case WM_ACTIVATE:
        if (LOWORD(wParam) != WA_INACTIVE && g_mainWindowEvent != NULL)
            g_mainWindowEvent(0x20007, reinterpret_cast<DWORD>(window), 0);
        break;
    case WM_SETFOCUS:
        if (link != NULL && GetParent(link->window) == hwnd && GetFocus() != link->window)
            SetFocus(link->window);
        break;
    case WM_PAINT: {
        if (link == NULL || GetParent(link->window) != hwnd) return 1;
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        RECT outer, child;
        GetClientRect(hwnd, &outer);
        GetClientRect(link->window, &child);
        PatBlt(dc, child.right, 0, outer.right - child.right, outer.bottom, BLACKNESS);
        PatBlt(dc, 0, child.top, child.right, outer.bottom, BLACKNESS);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_CLOSE:
        if (window != NULL) {
            if (g_mainWindowEvent != NULL)
                g_mainWindowEvent(0x2000a, reinterpret_cast<DWORD>(window), 0);
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_GETMINMAXINFO:
        if (link != NULL) {
            DWORD style = GetWindowLongA(hwnd, GWL_STYLE), exStyle = GetWindowLongA(hwnd, GWL_EXSTYLE);
            SendMessageA(link->window, message, wParam, lParam);
            MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(lParam);
            AdjustFloatingPanelTrackSize(limits->ptMaxTrackSize, style, exStyle);
            AdjustFloatingPanelTrackSize(limits->ptMinTrackSize, style, exStyle);
        }
        break;
    case WM_NCHITTEST: {
        LRESULT hit = DefWindowProcA(hwnd, message, wParam, lParam);
        if (link != NULL && (hit == HTCLIENT || (hit >= HTLEFT && hit <= HTBOTTOMRIGHT &&
            !CanResizeFloatingPanel(window)))) return HTCAPTION;
        return hit;
    }
    case WM_NCACTIVATE:
        if (g_idleController->QueryField34()) return 1;
        break;
    case WM_NCRBUTTONDOWN:
        if (link != NULL && wParam == HTCAPTION) return SendMessageA(link->window, message, wParam, lParam);
        break;
    case WM_ENTERSIZEMOVE:
        g_floatingPanelSizingWindow = hwnd;
        ForwardFloatingPanelSizeMove(hwnd, link, message, wParam, lParam);
        break;
    case WM_EXITSIZEMOVE:
        if ((g_floatingPanelGeometryPending & 2) != 0) UpdateFloatingPanelAndHost(hwnd, window, WM_SIZE);
        if ((g_floatingPanelGeometryPending & 1) != 0) UpdateFloatingPanelAndHost(hwnd, window, WM_MOVE);
        g_floatingPanelSizingWindow = NULL;
        ForwardFloatingPanelSizeMove(hwnd, link, message, wParam, lParam);
        break;
    case 0x467:
        if (link != NULL) {
            DWORD style = GetWindowLongA(hwnd, GWL_STYLE), exStyle = GetWindowLongA(hwnd, GWL_EXSTYLE);
            if (CanResizeFloatingPanel(window)) {
                if ((exStyle & WS_EX_CLIENTEDGE) != 0) {
                    SetWindowLongA(hwnd, GWL_STYLE, style | WS_THICKFRAME);
                    SetWindowLongA(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_CLIENTEDGE);
                }
            } else if ((exStyle & WS_EX_CLIENTEDGE) == 0) {
                SetWindowLongA(hwnd, GWL_STYLE, style & ~WS_THICKFRAME);
                SetWindowLongA(hwnd, GWL_EXSTYLE, exStyle | WS_EX_CLIENTEDGE);
            }
            if (g_idleUnthrottled == 0 && g_idleController->QueryMode() != 2) {
                bool visible = GetParent(link->window) == hwnd && (window->flags & 0x80000000) != 0;
                ShowWindow(hwnd, visible ? SW_SHOWNA : SW_HIDE);
                UpdateWindow(hwnd);
            }
        }
        break;
    case 0x475:
    case 0x47a:
        if (link != NULL) SendMessageA(link->window, message, wParam, lParam);
        break;
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}
