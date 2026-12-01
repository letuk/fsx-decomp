extern "C" char g_savedWindowLocation[]; // Shared scratch 2020d770.
extern void* g_mainWindowCommandCallbacks; // 2020bb70
extern void __stdcall DispatchCallbackListSource(void**, unsigned int, unsigned int);

// 2012e130, export 11. The synthetic WM_SIZE is posted in both modes.
extern "C" int __cdecl RequestMainWindowDefaultSize()
{
    RECT bounds = { 0, 0, 1024, 720 };
    if (!g_idleController->QueryField38()) {
        DWORD exStyle = GetWindowLongA(g_hookMainWindow, GWL_EXSTYLE);
        BOOL hasMenu = GetMenu(g_hookMainWindow) != NULL;
        DWORD style = GetWindowLongA(g_hookMainWindow, GWL_STYLE);
        AdjustWindowRectEx(&bounds, style, hasMenu, exStyle);
        SetWindowPos(g_hookMainWindow, NULL, 0, 0, bounds.right - bounds.left,
            bounds.bottom - bounds.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    PostMessageA(g_hookMainWindow, WM_SIZE, 0, 0);
    return 0;
}

// 2012fded. The original receives the command in ECX and controller in ESI.
static bool PreprocessMainWindowCommand(
    IdleControllerBoundary* controller, WORD command, LPARAM lParam)
{
    unsigned int resource;
    switch (command) {
    case 0x1103:
        if (GetKeyState(VK_SHIFT) < 0) RequestMainWindowDefaultSize();
        return false;
    case 0x110a:
        if (g_mainWindowEvent != NULL) g_mainWindowEvent(0x100c4, lParam, 0);
        return true;
    case 0x1601: resource = 0xf60c; break;
    case 0x1603: resource = 0xf60b; break;
    case 0x1604: resource = 0xf60d; break;
    case 0x166a: {
        char target[0x824];
        LoadSplashString(0xf609, target, sizeof(target));
        g_savedWindowLocation[0] = '\0';
        if (QueryProductTextSource(0, 0x102, g_savedWindowLocation, MAX_PATH) >= 0 &&
            g_savedWindowLocation[0] != '\0') {
            char* suffix = static_cast<char*>(memchr(target, '\0', sizeof(target)));
            if (suffix != NULL)
                CopyPathSourceBoundary(g_savedWindowLocation, suffix, sizeof(target) - (suffix - target));
        }
        IdleControllerBoundary* receiver = g_idleController;
        typedef HINSTANCE (__thiscall *LaunchCommandTarget)(
            void*, HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, int);
        GraphicsClipSlot<LaunchCommandTarget>(receiver, 0x64)(
            receiver, ReadMainWindowSizingState(controller).window, NULL, target, NULL, NULL, SW_SHOWNORMAL);
        return true;
    }
    default:
        return false;
    }
    LoadSplashString(resource, g_savedWindowLocation, MAX_PATH);
    DispatchCallbackListSource(&g_mainWindowCommandCallbacks, 400,
        reinterpret_cast<unsigned int>(g_savedWindowLocation));
    return true;
}

// 2012e96f. Original ECX holds packed WPARAM, EDX the controller.
extern "C" LRESULT __stdcall HandleMainWindowCommand(
    IdleControllerBoundary* controller, WPARAM wParam, LPARAM lParam)
{
    WPARAM command = wParam & 0xffffff;
    if ((command >> 16) <= 1 && PreprocessMainWindowCommand(controller, LOWORD(command), lParam))
        return 0;
    if (g_mainWindowEvent != NULL && g_mainWindowEvent(command, lParam, wParam >> 24) != 0)
        return 0;
    return DefWindowProcA(ReadMainWindowSizingState(controller).window, WM_COMMAND, command, lParam);
}
