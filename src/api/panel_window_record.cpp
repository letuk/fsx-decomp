typedef DWORD (__stdcall *PanelWindowErrorCallback)(DWORD, DWORD, const void*, DWORD, DWORD, HMODULE);
extern PanelWindowErrorCallback g_panelWindowErrorCallback; // 2020de78
extern BYTE g_panelWindowErrorContext[]; // 2020d468

// 201230da.
extern "C" DWORD __stdcall ReportPanelWindowError(DWORD code, DWORD argument, DWORD flags)
{
    if (g_panelWindowErrorCallback == NULL) return 0;
    return g_panelWindowErrorCallback(code, argument, g_panelWindowErrorContext,
        flags, 0x65, g_languageModule);
}

static ClipWindowLinkObserved* AllocatePanelWindowLink()
{
    if (g_heapInitialized == 0) InitializeHeapManager();
    void* memory = HeapAlloc(g_privateHeap, HEAP_ZERO_MEMORY, sizeof(ClipWindowLinkObserved));
    if (memory == NULL)
        memory = HeapAlloc(g_privateHeap, HEAP_ZERO_MEMORY, sizeof(ClipWindowLinkObserved));
    if (memory == NULL) {
        HMODULE module = g_languageModule;
        if (module == NULL) module = GetModuleHandleA(NULL);
        LoadStringA(module, 8, g_savedWindowLocation, MAX_PATH);
        MessageBoxA(NULL, g_savedWindowLocation, NULL, MB_ICONHAND);
        TerminateProcess(GetCurrentProcess(), 1);
    }
    return static_cast<ClipWindowLinkObserved*>(memory);
}

C_ASSERT(sizeof(ClipWindowLinkObserved) == 0x48);

// 2011cc66. EDI carries the panel record in the original.
extern "C" LONG __stdcall CreatePanelHostWindowRecordSource(ClipWindowObserved* window, HWND parent)
{
    if (window == NULL) return -1;
    ClipWindowLinkObserved* link = AllocatePanelWindowLink();
    window->link = link;
    link->updateRegion = CreateRectRgn(0, 0, 0, 0);
    link->overlapRegion = CreateRectRgn(0, 0, 0, 0);
    CallbackArrayObserved* hits = reinterpret_cast<CallbackArrayObserved*>(&link->field2c);
    hits->growth = 0x20;
    hits->stride = 0x14;

    DWORD mode = *reinterpret_cast<DWORD*>(window->unknown0c);
    if ((mode & 1) != 0) window->flags |= 0x40000000;
    else if ((mode & 2) != 0) window->flags &= ~0x40000000u;
    HWND childParent = (mode & 2) != 0 ? parent : g_mainWindowHandle;
    link->window = CreateWindowExA(0, "FS98CHILD", reinterpret_cast<LPCSTR>(window->unknown00),
        WS_CHILD, window->left, window->top, window->width, window->height,
        childParent, NULL, g_panelCursorModule, window);
    if (link->window == NULL) {
        ReportPanelWindowError(0xf004, 0, 0);
        FreePrivateHeapSlot(reinterpret_cast<void**>(&window->link));
        return -1;
    }
    ShowWindow(link->window, SW_HIDE);
    UpdateWindow(link->window);
    mode = *reinterpret_cast<DWORD*>(window->unknown0c);
    if ((mode & 1) != 0) {
        link->auxiliaryWindow = parent;
    } else if ((mode & 2) != 0) {
        link->auxiliaryWindow = NULL;
    } else {
        link->auxiliaryWindow = CreateWindowExA(0x80, "FS98FLOAT", reinterpret_cast<LPCSTR>(window->unknown00),
            0x84cc0000, 0, 0, 0, 0, g_mainWindowHandle, NULL, g_panelCursorModule, window);
        if (link->auxiliaryWindow == NULL) {
            ReportPanelWindowError(0xf004, 0, 0);
            FreePrivateHeapSlot(reinterpret_cast<void**>(&window->link));
            return -1;
        }
        ShowWindow(link->auxiliaryWindow, SW_HIDE);
        UpdateWindow(link->auxiliaryWindow);
    }
    RegisterClipWindow(window);
    SendMessageA(link->window, 0x467, 0, 0);
    return 0;
}

// 2011d262, API ordinal 25.
extern "C" void __stdcall FinalizePanelHostWindowRecordSource(ClipWindowObserved* window)
{
    if (window == NULL || g_messageQuitRequested != 0 || GetGraphicsControllerSource() == NULL)
        return;
    SendMessageA(window->link->window, 0x467, 0, 0);
    SetWindowTextA(window->link->window, reinterpret_cast<LPCSTR>(window->unknown00));
}
