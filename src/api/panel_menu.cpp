extern "C" int __cdecl QueryPanelMenuMode34(); // window.dll ordinal 34
extern "C" int __cdecl QueryPanelMenuMode35(); // window.dll ordinal 35
extern "C" int __cdecl QueryPanelMenuMode36(); // window.dll ordinal 36

DWORD g_panelMenuOptionEnabled = 1; // 201f70b4
static char g_panelMenuText[MAX_PATH]; // 2020d770

static DWORD AllocatePanelMenuHandle(ClipWindowObserved* window)
{
    void* menu = FindPanelMenuInterface(window);
    if (menu == NULL) return 0;
    typedef HRESULT (__stdcall *AllocateMenu)(void*, ClipWindowObserved*, DWORD*);
    DWORD handle = 0;
    return SUCCEEDED(GraphicsClipSlot<AllocateMenu>(menu, 0x6c)(menu, window, &handle)) ? handle : 0;
}

// 2013ad62.
extern "C" void __stdcall AppendPanelMenuItem(
    ClipWindowObserved* window, DWORD handle, DWORD flags, DWORD item, const char* text)
{
    if (handle == 0) return;
    void* menu = FindPanelMenuInterface(window);
    if (menu == NULL) return;
    typedef void (__stdcall *AppendMenu)(void*, DWORD, DWORD, DWORD, const char*);
    GraphicsClipSlot<AppendMenu>(menu, 0x88)(menu, handle, flags, item, text);
}

static void SetPanelMenuItemState(PanelUpdateContextObserved* context,
    unsigned int slot, DWORD handle, DWORD item, DWORD state)
{
    void* menu = FindPanelMenuInterface(context->window);
    if (menu == NULL) return;
    typedef void (__stdcall *SetMenuState)(void*, DWORD, DWORD, DWORD);
    GraphicsClipSlot<SetMenuState>(menu, slot)(menu, handle, item, state);
}

static void AppendPanelMenuLabel(PanelUpdateContextObserved* context,
    DWORD handle, DWORD flags, DWORD item, UINT resource, char* text, int capacity)
{
    LoadSplashString(resource, text, capacity);
    AppendPanelMenuItem(context->window, handle, flags, item, text);
}

// 20141195. ESI is the context, with the menu handle on the stack.
static void RefreshPanelMenuState(PanelUpdateContextObserved* context, DWORD handle)
{
    SetPanelMenuItemState(context, 0x78, handle, 0x201, 0);
    SetPanelMenuItemState(context, 0x78, handle, 0x300, 0);
    if (context->window->panelKind == 3) {
        char text[MAX_PATH];
        void* view = *reinterpret_cast<void**>(reinterpret_cast<BYTE*>(context->window) + 0xd0);
        GraphicsClipSlot<GraphicsClipWord>(view, 0x84)(view, handle);
        AppendPanelMenuItem(context->window, handle, MF_SEPARATOR, 0, NULL);
        if (g_idleController != NULL && !g_idleController->QueryField38())
            AppendPanelMenuLabel(context, handle, 0, 0x201, 0x157b, text, 0x100);
        AppendPanelMenuLabel(context, handle, 0, 0x202, 0x157c, text, 0x100);
        AppendPanelMenuItem(context->window, handle, MF_SEPARATOR, 0, NULL);
        if (g_countedChildPanelWindows < 2) SetPanelMenuItemState(context, 0x7c, handle, 0x202, 1);
        LoadSplashString(0x1509, text, 0x100);
        int option = QueryPanelMenuMode36();
        AppendPanelMenuItem(context->window, handle, option != 0 ? MF_CHECKED : 0, 0x1509, text);

        DWORD submenu = AllocatePanelMenuHandle(context->window);
        int mode = QueryPanelMenuMode35();
        for (int i = 0; i < 4; ++i) {
            UINT item = 0x1558 + i;
            AppendPanelMenuLabel(context, submenu, mode == i ? MF_CHECKED : 0, item, item, text, 0x100);
            if (i == 0) AppendPanelMenuItem(context->window, submenu, MF_SEPARATOR, 0, NULL);
        }
        AppendPanelMenuLabel(context, handle, MF_POPUP, submenu, 0x150a, text, 0x100);

        submenu = AllocatePanelMenuHandle(context->window);
        mode = QueryPanelMenuMode34();
        const int displayModes[] = {1, 0, 2};
        for (int i = 0; i < 3; ++i) {
            UINT item = 0x150c + i;
            AppendPanelMenuLabel(context, submenu, mode == displayModes[i] ? MF_CHECKED : 0, item, item, text, 0x100);
        }
        AppendPanelMenuLabel(context, handle, MF_POPUP, submenu, 0x150b, text, 0x100);
        AppendPanelMenuItem(context->window, handle, MF_SEPARATOR, 0, NULL);
        AppendPanelMenuLabel(context, handle, 0, 0x300, 0x157d, text, 0x100);
        AppendPanelMenuItem(context->window, handle, MF_SEPARATOR, 0, NULL);
        int controls = QueryControlsCursorOverride();
        AppendPanelMenuLabel(context, handle, controls != 0 ? MF_CHECKED : 0, 0x400, 0x157e, text, 0x100);
    }
    if ((context->window->flags & 0x40000000) != 0)
        SetPanelMenuItemState(context, 0x78, handle, 0x201, MF_CHECKED);
    if (g_panelMenuOptionEnabled == 0)
        SetPanelMenuItemState(context, 0x78, handle, 0x300, MF_CHECKED);
    DWORD state = g_idleController->QueryField38() ? 1 : 0;
    SetPanelMenuItemState(context, 0x7c, handle, 0x201, state);
}

extern "C" LRESULT __stdcall PanelChildMenuSource(
    PanelUpdateContextObserved* context, UINT, WPARAM wParam, LPARAM)
{
    RefreshPanelMenuState(context, static_cast<DWORD>(wParam));
    return 0;
}

// 2012b637. The original context arrives in EAX.
extern "C" void __stdcall BuildPanelMenuSource(PanelUpdateContextObserved* context)
{
    ReleasePanelContextGraphicsSource(context->window, context->contextField44);
    context->contextField44 = 0;
    DWORD handle = AllocatePanelMenuHandle(context->window);
    context->contextField44 = handle;
    if (handle == 0) return;
    if (context->window->panelKind != 3) {
        bool hasFirstItem = g_idleController != NULL && !g_idleController->QueryField38();
        if (hasFirstItem) {
            LoadSplashString(0x157b, g_panelMenuText, sizeof(g_panelMenuText));
            AppendPanelMenuItem(context->window, context->contextField44, 0, 0x201, g_panelMenuText);
        }
        bool hasSecondItem = (context->window->flags & 0x200000) == 0;
        if (hasSecondItem) {
            LoadSplashString(0x157c, g_panelMenuText, sizeof(g_panelMenuText));
            AppendPanelMenuItem(context->window, context->contextField44, 0, 0x202, g_panelMenuText);
        }
        if (hasFirstItem || hasSecondItem)
            AppendPanelMenuItem(context->window, context->contextField44, MF_SEPARATOR, 0, NULL);
        LoadSplashString(0x157d, g_panelMenuText, sizeof(g_panelMenuText));
        AppendPanelMenuItem(context->window, context->contextField44, 0, 0x300, g_panelMenuText);
    }
    RefreshPanelMenuState(context, context->contextField44);
}

DWORD g_panelMenuOptionNormal; // 2020e01c
DWORD g_panelMenuOptionAlternate = 1; // 201f716c
DWORD g_panelMenuOptionOverride; // 2020e020

// 20141853. Original command in EAX, context in EDX and LPARAM in ESI.
extern "C" LRESULT __stdcall PanelChildCommandSource(
    PanelUpdateContextObserved* context, UINT, WPARAM wParam, LPARAM lParam)
{
    DWORD command = static_cast<DWORD>(wParam);
    if (command >= 0x7801 && command <= 0x7eff) {
        typedef void (__stdcall *MenuCommand)(DWORD);
        if (context->contextField44 != 0 && lParam != 0)
            reinterpret_cast<MenuCommand>(lParam)(command);
        return 0;
    }
    switch (command) {
    case 0x201:
    case 0x202:
        if (g_mainWindowEvent != NULL)
            g_mainWindowEvent(command == 0x201 ? 0x20009 : 0x2000a,
                reinterpret_cast<DWORD>(context->window), 0);
        return 0;
    case 0x300:
        if (g_idleController->QueryField38()) {
            g_panelMenuOptionAlternate = g_panelMenuOptionAlternate == 0;
            g_panelMenuOptionEnabled =
                g_panelMenuOptionAlternate == 0 && g_panelMenuOptionOverride == 0;
        } else {
            g_panelMenuOptionNormal = g_panelMenuOptionNormal == 0;
            g_panelMenuOptionEnabled = g_panelMenuOptionNormal == 0;
        }
        return 0;
    case 0x500:
        DispatchCallbackListSource(&g_mainWindowCommandCallbacks, 400, 0);
        return 0;
    case 0x400: case 0x1509: case 0x150c: case 0x150d: case 0x150e:
    case 0x1558: case 0x1559: case 0x155a: case 0x155b:
        if (g_mainWindowEvent != NULL) g_mainWindowEvent(command, 0, 0);
        return 0;
    default:
        return DefaultPanelMessage(context, WM_COMMAND, wParam, lParam);
    }
}

DWORD g_panelContextClickEnabled = 1; // 201f7170
DWORD g_panelContextClickPhase = 1; // 201f9550
DWORD g_panelPendingPointerState; // 2020d128
LONG g_panelPendingPointerX, g_panelPendingPointerY; // 2020d12c, 2020d130

extern "C" void __stdcall DispatchSpecialPanelContextClick(DWORD, DWORD); // 2012cfc5
extern "C" void* __stdcall CreateAuxiliaryPanelMenuHostSource(HWND); // 2013a534, HWND in EDI
extern "C" void* __stdcall CreateRootPanelMenuHostSource(HWND); // 2013a5be, HWND in EDI
extern "C" void __stdcall PrepareWindowPanelMenuSource(DWORD); // window.dll ordinal 4

static void PositionPanelMenuHost(PanelUpdateContextObserved* context)
{
    ClipWindowObserved* window = context->window;
    void* menu = NULL;
    if ((window->flags & 0x40000000) != 0) {
        menu = FindPanelMenuInterface(window);
        if (menu == NULL && window->link->auxiliaryWindow != NULL)
            menu = CreateAuxiliaryPanelMenuHostSource(window->link->auxiliaryWindow);
    } else if (g_idleController->QueryField38()) {
        HWND hwnd = window->link != NULL ? window->link->window : NULL;
        HWND root = GetAncestor(hwnd, GA_ROOT);
        if (ReadMainWindowSizingState(g_mainWindowController).window != root) {
            menu = FindPanelMenuInterface(context->window);
            if (menu == NULL) menu = CreateRootPanelMenuHostSource(root);
        }
    }
    if (menu != NULL) {
        typedef HWND (__stdcall *ReadMenuWindow)(void*);
        HWND hwnd = GraphicsClipSlot<ReadMenuWindow>(menu, 0x44)(menu);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    }
}

// 2013ad98 with the fixed arguments of the context-click caller.
static void ShowPanelContextMenu(PanelUpdateContextObserved* context, const POINT& point)
{
    DWORD handle = context->contextField44;
    if (handle == 0) return;
    ClipWindowObserved* window = context->window;
    HWND hwnd = context->windowHandle;
    void* menu = FindPanelMenuInterface(window);
    if (menu == NULL) return;
    typedef void (__stdcall *ShowMenu)(void*, DWORD, ClipWindowObserved*, DWORD,
        LONG, LONG, DWORD, HWND, DWORD);
    GraphicsClipSlot<ShowMenu>(menu, 0x8c)(menu, handle, window, 0, point.x, point.y, 0, hwnd, 0);
}

// 2012d08c. EAX carries the group and ECX the mode.
extern "C" void __stdcall DispatchPanelContextClick(
    ClipGeometryLinkObserved* link, const PanelInputMessage* input, DWORD group, DWORD mode)
{
    if (input == NULL || g_panelContextClickEnabled == 0) return;
    PanelUpdateContextObserved* context = reinterpret_cast<PanelUpdateContextObserved*>(link);
    DWORD flags = context->window->flags;
    if ((flags & 0x2000) != 0) {
        DispatchSpecialPanelContextClick(mode, group);
        return;
    }
    if ((flags & 0x20000) != 0) return;
    UINT message = input->message;
    bool screenCoordinates = message == WM_NCHITTEST || (message >= 0xa0 && message <= 0xa9) ||
        message == PanelMouseWheelMessage;
    if (!screenCoordinates && (message < 0x200 || message > 0x209)) return;
    POINT point = { static_cast<short>(LOWORD(input->lParam)), static_cast<short>(HIWORD(input->lParam)) };
    if (screenCoordinates) ScreenToClient(input->window, &point);
    if (group != 0) {
        g_panelPendingPointerState = group;
        g_panelPendingPointerX = point.x;
        g_panelPendingPointerY = point.y;
    }
    if (g_mainWindowEvent != NULL) g_mainWindowEvent(0x20017, 0, 0);
    if (g_panelContextClickPhase != 2) g_panelContextClickPhase = 1;
    if (g_mainWindowEvent != NULL) g_mainWindowEvent(0x20002, 0, 0);
    if (g_panelContextClickPhase != 2) g_panelContextClickPhase = 0;
    if (g_applicationReady != 0 && g_idleController->QueryField38())
        PrepareWindowPanelMenuSource(1);
    PositionPanelMenuHost(context);
    BuildPanelMenuSource(context);
    ShowPanelContextMenu(context, point);
    if (g_mainWindowEvent != NULL) {
        g_mainWindowEvent(0x20003, 0, 0);
        if (g_mainWindowEvent != NULL) g_mainWindowEvent(0x20018, 0, 0);
    }
}
