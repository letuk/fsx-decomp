#include <malloc.h>

// 2012d2f1. The original context is in ECX and output rectangle in EAX.
extern "C" void __stdcall ReadPanelSurfaceBounds(PanelUpdateContextObserved* context, RECT* output)
{
    ClipWindowObserved* window = context->window;
    if ((window->flags & 0x60000000) == 0) {
        output->left = window->left;
        output->top = window->top;
    } else {
        output->left = 0;
        output->top = 0;
    }
    output->right = output->left + window->surfaceWidth;
    output->bottom = output->top + window->surfaceHeight;
}

// 2011ee97. The optional rectangle is in window-local coordinates.
extern "C" void __stdcall RequestPanelGraphicsUpdate(ClipWindowObserved* window, const RECT* bounds)
{
    ClipWindowLinkObserved* link = window->link;
    if (link == NULL || window->cachedGraphicsWindow == NULL) return;
    RECT local, surface;
    ReadPanelSurfaceBounds(reinterpret_cast<PanelUpdateContextObserved*>(link->geometryLink), &local);
    ReadPanelSurfaceBounds(reinterpret_cast<PanelUpdateContextObserved*>(link->geometryLink), &surface);
    LONG width = bounds == NULL ? local.right - local.left : bounds->right - bounds->left;
    LONG height = bounds == NULL ? local.bottom - local.top : bounds->bottom - bounds->top;
    if (width <= 0 || height <= 0) return;
    local.left = bounds == NULL ? 0 : bounds->left;
    local.top = bounds == NULL ? 0 : bounds->top;
    local.right = local.left + width;
    local.bottom = local.top + height;
    surface.left += local.left;
    surface.top += local.top;
    surface.right = surface.left + width;
    surface.bottom = surface.top + height;

    HWND root = GetAncestor(link->window, GA_ROOT);
    HWND child = link->window;
    if (root != child) MapWindowPoints(child, root, reinterpret_cast<POINT*>(&local), 2);
    bool wholeWindow = g_idleController->QueryField38();
    void* graphics = window->cachedGraphicsWindow;
    typedef void (__thiscall *GraphicsPanelRequest)(void*, const RECT*, const RECT*, HWND, DWORD);
    GraphicsClipSlot<GraphicsPanelRequest>(graphics, 0x84)(
        graphics, wholeWindow ? NULL : &surface, wholeWindow ? NULL : &local, root, 0);
}

// 2012c719. The original handles stack overflow only during the dynamic
// allocation and returns from that handler before restoring the selection.
extern "C" void __fastcall DrawPanelBitmapSource(PanelUpdateContextObserved* context)
{
    ClipWindowObserved* window = context->window;
    DWORD flags = window->flags;
    if ((flags & 0x380) != 0) return;

    if ((flags & 0x40000000) == 0) {
        context->bitmapDrawPending = 1;
    } else if (window->regionUnionFlag != 0) {
        RequestPanelGraphicsUpdate(window, NULL);
        context->bitmapDrawPending = 0;
    } else {
        RECT client;
        GetClientRect(context->link->window, &client);
        window = context->window;
        if (window->surfaceWidth != client.right - client.left ||
            window->surfaceHeight != client.bottom - client.top) return;

        if ((window->flags & 0x10000000) == 0) {
            HDC destination = GetDC(context->link->window);
            StretchPanelBitmap(context, destination);
            ReleaseDC(context->link->window, destination);
        } else if (context->link->bitmap == NULL) {
            RequestPanelGraphicsUpdate(window, NULL);
            context->bitmapDrawPending = 0;
        } else {
            HGDIOBJ previous = SelectObject(g_panelMemoryDc, context->link->bitmap);
            DWORD bytes = GetRegionData(context->link->updateRegion, 0, NULL);
            if (bytes != 0) {
                RGNDATA* data;
                __try {
                    data = static_cast<RGNDATA*>(_alloca(bytes));
                } __except (GetExceptionCode() == EXCEPTION_STACK_OVERFLOW ?
                    EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
                    _resetstkoflw();
                    return;
                }
                if (GetRegionData(context->link->updateRegion, bytes, data) != 0 &&
                    data->rdh.dwSize == 0x20 && data->rdh.iType == 1) {
                    HDC destination = GetDC(context->link->window);
                    const RECT* rectangles = reinterpret_cast<const RECT*>(data->Buffer);
                    for (DWORD i = 0; i < data->rdh.nCount; ++i)
                        StretchPanelRectangle(&rectangles[i], destination);
                    ReleaseDC(context->link->window, destination);
                }
            }
            SelectObject(g_panelMemoryDc, previous);
        }
    }
    if ((context->window->flags & 0x10000000) != 0)
        SetRectRgn(context->link->updateRegion, 0, 0, 0, 0);
}

extern BYTE g_panelGraphicsNotificationPending; // 2020de87

// 2012c588. The original DC arrives in EDI and context on the stack.
extern "C" BOOL __stdcall PaintPanelClip(PanelUpdateContextObserved* context, HDC dc)
{
    RECT clip;
    GetClipBox(dc, &clip);
    if (clip.top == clip.bottom || clip.left == clip.right) return TRUE;

    if ((context->window->flags & 0x200) == 0 && g_idleController->QueryMode() != 2) {
        ClipWindowObserved* window = context->window;
        if ((window->flags & 0x40000000) != 0) {
            if (window->regionUnionFlag == 0 && context->link->bitmap != NULL) {
                StretchPanelBitmap(context, dc);
                return TRUE;
            }
        } else {
            if ((g_idleController->QueryField38() && g_idleController->QueryMode() != 0) ||
                g_idleController->QueryField34()) return FALSE;

            if (context->bitmapDrawPending != 0) {
                window = context->window;
                if (clip.left < 0) clip.left = 0;
                if (clip.top < 0) clip.top = 0;
                if (clip.right > window->surfaceWidth) clip.right = window->surfaceWidth;
                if (clip.bottom > window->surfaceHeight) clip.bottom = window->surfaceHeight;
                RequestPanelGraphicsUpdate(window, &clip);
                return TRUE;
            }
        }
    }
    PatBlt(dc, clip.left, clip.top, clip.right - clip.left, clip.bottom - clip.top, BLACKNESS);
    return TRUE;
}

// 20140d00. Both original WM_PAINT dispatchers pass context in ESI.
extern "C" LRESULT __stdcall HandlePanelPaint(PanelUpdateContextObserved* context)
{
    LRESULT result = 1;
    g_idleController->RefreshVisibleWindows();
    PAINTSTRUCT paint;
    BeginPaint(context->windowHandle, &paint);
    if (ReadMainWindowSizingState(g_mainWindowController).inSizeMove != 0)
        context->skipNextPaint = 1;
    else if (context->skipNextPaint != 0)
        context->skipNextPaint = 0;
    else
        result = PaintPanelClip(context, paint.hdc);
    EndPaint(context->windowHandle, &paint);
    return result;
}

static void NotifyPanelGraphicsController()
{
    g_panelGraphicsNotificationPending = 0;
    void* graphics = GetGraphicsControllerSource();
    GraphicsClipSlot<GraphicsClipNotify>(graphics, 0x38)(graphics);
}

// 20140d7b and 2013f3ec. The original message context is in ESI.
extern "C" LRESULT __stdcall HandlePanelBitmapMessage(
    PanelUpdateContextObserved* context, WPARAM wParam, LPARAM lParam)
{
    if (g_panelGraphicsNotificationPending != 0) NotifyPanelGraphicsController();
    DrawPanelBitmapSource(context);
    return DefWindowProcA(context->windowHandle, 0x466, wParam, lParam);
}

extern "C" LRESULT __stdcall HandleFocusedPanelBitmapMessage(
    PanelUpdateContextObserved* context, WPARAM wParam, LPARAM lParam)
{
    void* entry = context->window->cachedGraphicsWindow;
    if (entry != NULL && GraphicsClipSlot<GraphicsClipFlag>(entry, 0x44)(entry))
        NotifyPanelGraphicsController();
    DrawPanelBitmapSource(context);
    HWND window = context->windowHandle;
    if (GetFocus() == window) {
        HDC dc = GetDC(window);
        RECT rect;
        SetRect(&rect, 0, 0, context->window->surfaceWidth, context->window->surfaceHeight);
        HBRUSH brush = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        FrameRect(dc, &rect, brush);
        ReleaseDC(context->windowHandle, dc);
    }
    return DefWindowProcA(context->windowHandle, 0x466, wParam, lParam);
}
