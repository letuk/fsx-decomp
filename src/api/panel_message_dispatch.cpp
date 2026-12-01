#include <imm.h>

// API handler boundaries grouped by the subsystem that owns their bodies.
extern "C" LRESULT __stdcall PanelChildKeyboardSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 2013ff37
extern "C" LRESULT __stdcall PanelChildCommandSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20141853
extern "C" LRESULT __stdcall PanelChildSystemCommandSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20141095
extern "C" LRESULT __stdcall PanelChildMenuSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20141195
extern "C" LRESULT __stdcall PanelChildNotifySource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 2013ff66
extern "C" LRESULT __stdcall PanelChildMoveSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20140f65
extern "C" LRESULT __stdcall PanelChildSizeSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20140dc1
extern "C" LRESULT __stdcall PanelChildMinMaxSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20141131
extern "C" LRESULT __stdcall PanelChildExitSizeMoveSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 201410e0
extern "C" LRESULT __stdcall PanelChildRefreshSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 201401d3
extern "C" LRESULT __stdcall PanelChildAuxiliaryMessageSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20140153
extern "C" LRESULT __stdcall PanelChildRelatedSizeSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20141fd6
extern "C" LRESULT __stdcall PanelDialogKeyboardSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 2013f4fd
extern "C" LRESULT __stdcall PanelDialogMoveSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 2013f5ed
extern "C" LRESULT __stdcall PanelDialogAuxiliaryMessageSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 2013f499
extern "C" LRESULT __stdcall PanelPointerMessageSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20141d13
extern "C" LRESULT __stdcall PanelGeneralPointerSource(PanelUpdateContextObserved*, UINT, WPARAM, LPARAM); // 20141a0b
extern "C" LRESULT __stdcall PanelPointerAtClientPointSource(
    PanelUpdateContextObserved*, UINT, WPARAM, LPARAM, const POINT*); // 2012cb9d
extern "C" void __stdcall PreparePanelLeftButtonSource(HWND, WPARAM, LONG, LONG); // 2013d488
extern "C" void __stdcall RefreshPanelSurfaceSource(PanelUpdateContextObserved*); // 2012b9af

extern "C" void __stdcall SetPanelControlsCoordinates(float, float); // controls.dll 46
extern "C" void __stdcall PressPanelControlsButton(DWORD, DWORD); // controls.dll 47
extern "C" void __stdcall ReleasePanelControlsButton(DWORD, DWORD); // controls.dll 48
extern DWORD g_panelPointerDispatchBlocked; // 2020de48
extern DWORD g_panelForwardInputEnabled; // 201f7168
extern BYTE g_panelPointerClickState; // 201f7299
extern DWORD g_panelPendingPointerState; // 2020d128
extern void* g_mainWindowCommandCallbacks; // 2020bb70

static POINT UnpackPanelPoint(LPARAM lParam)
{
    POINT point = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
    return point;
}

static LRESULT DefaultPanelMessage(
    PanelUpdateContextObserved* context, UINT message, WPARAM wParam, LPARAM lParam)
{
    return DefWindowProcA(context->windowHandle, message, wParam, lParam);
}

static bool SendPanelControlsPoint()
{
    IdleControllerBoundary* controller = g_mainWindowController;
    if (controller == NULL) return true;
    POINT position;
    if (!GetCursorPos(&position) ||
        !ScreenToClient(ReadMainWindowSizingState(controller).window, &position)) return false;
    RECT bounds;
    GraphicsClipSlot<GraphicsClipRect>(controller, 0x34)(controller, &bounds);
    SetPanelControlsCoordinates(
        static_cast<float>(position.x * 2 - bounds.right) / bounds.right,
        static_cast<float>(position.y * 2 - bounds.bottom) / bounds.bottom);
    return true;
}

static bool PanelPointerEnabled()
{
    return GraphicsClipSlot<GraphicsClipFlag>(g_idleController, 0x20)(g_idleController);
}

static bool DispatchInlinePanelInput(
    PanelUpdateContextObserved* context, UINT message, WPARAM wParam, LPARAM lParam, POINT point)
{
    if (!PanelPointerEnabled() || g_panelPointerDispatchBlocked != 0) return false;
    PanelInputMessage input = { context->windowHandle, message, wParam, lParam, point };
    bool handled = DispatchPanelInput(context->window, &input, NULL, context->window) != 0;
    if (context->link->hoverNotificationWindow != NULL && g_panelForwardInputEnabled != 0) {
        MSG copy;
        copy.hwnd = context->windowHandle;
        copy.message = message;
        copy.wParam = wParam;
        copy.lParam = lParam;
        copy.time = GetMessageTime();
        copy.pt = UnpackPanelPoint(GetMessagePos());
        SendMessageA(context->link->hoverNotificationWindow, 0x407, 0, reinterpret_cast<LPARAM>(&copy));
    }
    return handled;
}

static LRESULT HandleChildNonclientButton(
    PanelUpdateContextObserved* context, UINT message, WPARAM wParam, LPARAM lParam)
{
    g_cursorSuppressed = 100;
    if (message == 0xa1 || message == 0xa4) RaiseClipWindowInGroup(context->window);
    POINT point = UnpackPanelPoint(lParam);
    ScreenToClient(context->windowHandle, &point);
    int controls = QueryControlsCursorOverride();
    if (controls != 0 && message != 0xa4 && message != 0xa5) {
        if (!SendPanelControlsPoint()) return 0;
        if (message == 0xa1) PressPanelControlsButton(0, 0);
        if (message == 0xa2) ReleasePanelControlsButton(0, 0);
        return DefaultPanelMessage(context, message, wParam, lParam);
    }
    if (message == 0xa1 && wParam == 0x14) {
        if (g_mainWindowEvent != NULL)
            g_mainWindowEvent(0x2000a, reinterpret_cast<DWORD>(context->window), 0);
        return 0;
    }
    if (message == 0xa1) PreparePanelLeftButtonSource(context->windowHandle, wParam, point.x, point.y);
    ReconcileTimerInteraction(0);
    if (message == 0xa1 || message == 0xa4) g_panelPointerClickState = 2;
    PanelPointerEnabled();
    bool handled = DispatchInlinePanelInput(context, message, wParam, lParam, point);
    ReconcileTimerInteraction(1);
    return handled ? 0 : DefaultPanelMessage(context, message, wParam, lParam);
}

static LRESULT HandleDialogInlinePointer(
    PanelUpdateContextObserved* context, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_MOUSEMOVE) g_cursorSuppressed = 100;
    POINT point = UnpackPanelPoint(lParam);
    if (QueryControlsCursorOverride() != 0)
        return SendPanelControlsPoint() ? DefaultPanelMessage(context, message, wParam, lParam) : 0;
    ReconcileTimerInteraction(0);
    bool mode = PanelPointerEnabled();
    if (message == 0x46a && mode) {
        if (g_panelPendingPointerState != 0) {
            DispatchCallbackListSource(&g_mainWindowCommandCallbacks, 400, 0);
            g_panelPendingPointerState = 0;
        }
        return 0;
    }
    bool handled = DispatchInlinePanelInput(context, message, wParam, lParam, point);
    if (message == 0x46a) ReconcileTimerInteraction(1);
    return handled ? 0 : DefaultPanelMessage(context, message, wParam, lParam);
}

// 20141f7c.
static LRESULT RefreshPanelMessageSurface(
    PanelUpdateContextObserved* context, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (context->window != NULL && *reinterpret_cast<DWORD*>(
        reinterpret_cast<BYTE*>(context->window) + 0x18) != 0)
        RefreshPanelSurfaceSource(context);
    return DefaultPanelMessage(context, message, wParam, lParam);
}

struct PanelOwnedInputPacket {
    PanelInputMessage input;
    DWORD mode;
    DWORD group;
};
C_ASSERT(offsetof(PanelOwnedInputPacket, mode) == 0x18);

// 20141fae. ESI originally carries the owned packet, EAX the panel context.
static LRESULT DispatchOwnedPanelInputPacket(PanelUpdateContextObserved* context, LPARAM lParam)
{
    PanelOwnedInputPacket* packet = reinterpret_cast<PanelOwnedInputPacket*>(lParam);
    if (packet != NULL) {
        DispatchPanelContextClick(reinterpret_cast<ClipGeometryLinkObserved*>(context),
            &packet->input, packet->group, packet->mode);
        HeapFree(g_privateHeap, 0, packet);
    }
    return 0;
}

// 20142211.
extern "C" LRESULT __stdcall DispatchChildPanelMessage(
    PanelUpdateContextObserved* context, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE:
        RegisterPanelSurface(context);
        ImmAssociateContext(context->windowHandle, NULL);
        break;
    case WM_PAINT: return HandlePanelPaint(context);
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: return HandlePanelSetCursor(context, wParam, lParam);
    case 0x22: ReorderClipWindows(); break;
    case WM_KEYDOWN: return MainWindowProcedure(g_hookMainWindow, message, wParam, lParam);
    case 0x101: case 0x102: case 0x104: case 0x105: case 0x106:
        return PanelChildKeyboardSource(context, message, wParam, lParam);
    case WM_COMMAND: return PanelChildCommandSource(context, message, wParam, lParam);
    case WM_SYSCOMMAND: return PanelChildSystemCommandSource(context, message, wParam, lParam);
    case 0x116: return PanelChildMenuSource(context, message, wParam, lParam);
    case WM_NOTIFY: return PanelChildNotifySource(context, message, wParam, lParam);
    case WM_MOVE: return PanelChildMoveSource(context, message, wParam, lParam);
    case WM_SIZE: return PanelChildSizeSource(context, message, wParam, lParam);
    case WM_GETMINMAXINFO: return PanelChildMinMaxSource(context, message, wParam, lParam);
    case WM_EXITSIZEMOVE: return PanelChildExitSizeMoveSource(context, message, wParam, lParam);
    case 0x85: case 0x86: return 0;
    case 0xa1: case 0xa2: case 0xa3: case 0xa4: case 0xa5: case 0xa6:
        return HandleChildNonclientButton(context, message, wParam, lParam);
    case 0xab:
        g_cursorSuppressed = 100;
        RaiseClipWindowInGroup(context->window);
        return PanelGeneralPointerSource(context, message, wParam, lParam);
    case 0xa7: case 0xa8: case 0xa9: case 0xac: case 0xad: case 0x20a:
        g_cursorSuppressed = 100;
        // fall through
    case 0x84: case 0xa0:
        return PanelGeneralPointerSource(context, message, wParam, lParam);
    case 0x201: case 0x202: case 0x203: case 0x204: case 0x205: case 0x206:
    case 0x207: case 0x208: case 0x209: case 0x20b: case 0x20c: case 0x20d:
        g_cursorSuppressed = 100;
        // fall through
    case 0x200: case 0x46a:
        return PanelPointerMessageSource(context, message, wParam, lParam);
    case 0x466: return HandlePanelBitmapMessage(context, wParam, lParam);
    case 0x467: return PanelChildRefreshSource(context, message, wParam, lParam);
    case 0x46c: return RefreshPanelMessageSurface(context, message, wParam, lParam);
    case 0x475: case 0x47a: return PanelChildAuxiliaryMessageSource(context, message, wParam, lParam);
    case 0x478: return DispatchOwnedPanelInputPacket(context, lParam);
    case 0x479:
        if ((context->window->flags & 0x100) == 0) return 0;
        return PanelChildRelatedSizeSource(context, message, wParam, lParam);
    case 0x47c: context->skipNextPaint = 1; break;
    }
    return DefaultPanelMessage(context, message, wParam, lParam);
}

// 2013f6c3.
extern "C" LRESULT __stdcall DispatchDialogPanelMessage(
    PanelUpdateContextObserved* context, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_MOVE: return PanelDialogMoveSource(context, message, wParam, lParam);
    case WM_SETFOCUS: ImmAssociateContext(context->windowHandle, NULL); break;
    case WM_PAINT: return HandlePanelPaint(context);
    case WM_SETCURSOR: return HandlePanelSetCursor(context, wParam, lParam);
    case WM_GETDLGCODE: return 0x81;
    case WM_KEYDOWN: return PanelDialogKeyboardSource(context, message, wParam, lParam);
    case WM_CHAR: return 0;
    case 0xa1: case 0xa2: case 0xa3: case 0xa4: case 0xa5: case 0xa6:
    case 0xa7: case 0xa8: case 0xa9: case 0x20a:
        g_cursorSuppressed = 100;
        RaiseClipWindowInGroup(context->window);
        // fall through
    case 0x84: case 0xa0: {
        POINT point = UnpackPanelPoint(lParam);
        ScreenToClient(context->windowHandle, &point);
        return PanelPointerAtClientPointSource(context, message, wParam, lParam, &point);
    }
    case 0x200: case 0x46a: return HandleDialogInlinePointer(context, message, wParam, lParam);
    case 0x201: case 0x202: case 0x203: case 0x204: case 0x205: case 0x206:
    case 0x207: case 0x208: case 0x209:
        g_cursorSuppressed = 100;
        return PanelPointerMessageSource(context, message, wParam, lParam);
    case 0x466: return HandleFocusedPanelBitmapMessage(context, wParam, lParam);
    case 0x46c: return RefreshPanelMessageSurface(context, 0x466, wParam, lParam);
    case 0x474: return PanelDialogAuxiliaryMessageSource(context, message, wParam, lParam);
    case 0x478: return DispatchOwnedPanelInputPacket(context, lParam);
    }
    return DefaultPanelMessage(context, message, wParam, lParam);
}

extern void* g_panelContextTable[]; // 200f30b0
// Historical source symbol retained. The handle belongs to the menu interface.
extern "C" void __stdcall ReleasePanelContextGraphicsSource(ClipWindowObserved*, DWORD); // 20138f47 and slot +0x70
extern DWORD g_countedChildPanelWindows; // 2020dee4
typedef void (__stdcall *RelatedPanelSurfaceCallback)(void*, ClipWindowObserved*);
extern "C" void __stdcall RegisterRelatedPanelSurfaceCallback(RelatedPanelSurfaceCallback); // 200f6451, owner 2020bb94
extern "C" void __stdcall UnregisterRelatedPanelSurfaceCallback(DWORD, RelatedPanelSurfaceCallback); // 200f658f

static LPCSTR PanelWindowProperty()
{
    if (g_simAWindowPropertyAtom == 0) g_simAWindowPropertyAtom = GlobalAddAtomA("SimAWind");
    return MAKEINTATOM(g_simAWindowPropertyAtom);
}

// 2012b5e7 and 2013f246 share the same final field values.
static PanelUpdateContextObserved* AllocatePanelContext(HWND hwnd, ClipWindowObserved* window,
    ClipWindowLinkObserved* link)
{
    void* memory;
    AllocatePrivateHeapMemory(1, sizeof(PanelUpdateContextObserved), &memory, g_factoryZeroInitializeBoundary);
    if (memory == NULL) return NULL;
    PanelUpdateContextObserved* context = static_cast<PanelUpdateContextObserved*>(memory);
    context->unknown00 = reinterpret_cast<DWORD>(g_panelContextTable);
    context->windowHandle = hwnd;
    context->window = window;
    context->link = link;
    ZeroMemory(context->unknown10, sizeof(context->unknown10));
    context->bitmapDrawPending = 0;
    context->skipNextPaint = 0;
    context->contextField44 = 0;
    return context;
}

// 2013f296, target of table slot zero. Placement in that table remains external.
extern "C" PanelUpdateContextObserved* __stdcall DestroyPanelContext(
    PanelUpdateContextObserved* context, DWORD flags)
{
    DWORD graphicsHandle = context->contextField44;
    context->unknown00 = reinterpret_cast<DWORD>(g_panelContextTable);
    if (graphicsHandle != 0) ReleasePanelContextGraphicsSource(context->window, graphicsHandle);
    context->contextField44 = 0;
    if ((flags & 1) != 0) HeapFree(g_privateHeap, 0, context);
    return context;
}

// 20142031. FS98CHILD is registered with this procedure.
extern "C" LRESULT CALLBACK MainChildWindowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    PanelUpdateContextObserved* context = NULL;
    if (message == WM_NCCREATE) {
        ClipWindowObserved* window = *reinterpret_cast<ClipWindowObserved**>(lParam);
        ClipWindowLinkObserved* link = window->link;
        link->window = hwnd;
        SetPropA(hwnd, PanelWindowProperty(), window);
        if (window->panelKind == 3 && ++g_countedChildPanelWindows == 1)
            RegisterRelatedPanelSurfaceCallback(NotifyRelatedPanelSurfaces);
        context = reinterpret_cast<PanelUpdateContextObserved*>(link->geometryLink);
        if (context == NULL) {
            context = AllocatePanelContext(hwnd, window, link);
            link->geometryLink = reinterpret_cast<ClipGeometryLinkObserved*>(context);
            link->contextState = 0xffffffffu;
        }
    } else {
        ClipWindowObserved* window = static_cast<ClipWindowObserved*>(GetPropA(hwnd, PanelWindowProperty()));
        if (window == NULL) return DefWindowProcA(hwnd, message, wParam, lParam);
        if (message == WM_NCDESTROY) {
            if (window->panelKind == 3 && --g_countedChildPanelWindows == 0)
                UnregisterRelatedPanelSurfaceCallback(0x19, NotifyRelatedPanelSurfaces);
            ClipWindowLinkObserved* link = window->link;
            if (link != NULL) {
                context = reinterpret_cast<PanelUpdateContextObserved*>(link->geometryLink);
                if (context != NULL) {
                    UnregisterPanelSurface(context);
                    typedef void (__thiscall *DeletePanelContext)(void*, DWORD);
                    GraphicsClipSlot<DeletePanelContext>(context, 0)(context, 1);
                }
                link->geometryLink = NULL;
            }
            RemovePropA(hwnd, PanelWindowProperty());
            context = NULL;
        } else if (window->link != NULL) {
            context = reinterpret_cast<PanelUpdateContextObserved*>(window->link->geometryLink);
        }
    }
    if (context != NULL && g_messageQuitRequested == 0)
        return DispatchChildPanelMessage(context, message, wParam, lParam);
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

// 2013f2e5. 0x467 creates the FS98DLG3D context from the LPARAM window.
extern "C" LRESULT CALLBACK DialogPanelWindowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == 0x467) {
        ClipWindowObserved* window = reinterpret_cast<ClipWindowObserved*>(lParam);
        ClipWindowLinkObserved* link = window->link;
        PanelUpdateContextObserved* context = AllocatePanelContext(hwnd, window, link);
        if (context == NULL) return 0;
        link->geometryLink = reinterpret_cast<ClipGeometryLinkObserved*>(context);
        SetPropA(hwnd, PanelWindowProperty(), window);
        window->flags |= 0xc8000000;
        BYTE* storage = reinterpret_cast<BYTE*>(window);
        *reinterpret_cast<DWORD*>(storage + 0x100) = 1;
        ZeroMemory(storage + 0x60, 0x10);
        window->regionUnionFlag = *reinterpret_cast<DWORD*>(storage + 0x18) != 0;
        RegisterPanelSurface(context);
        RefreshPanelSurfaceSource(context);
    } else {
        ClipWindowObserved* window = static_cast<ClipWindowObserved*>(GetPropA(hwnd, PanelWindowProperty()));
        if (window != NULL) {
            PanelUpdateContextObserved* context =
                reinterpret_cast<PanelUpdateContextObserved*>(window->link->geometryLink);
            if (context != NULL) return DispatchDialogPanelMessage(context, message, wParam, lParam);
        }
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}
