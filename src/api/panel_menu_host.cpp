// API-side menu host lookup. These names are reconstructed.
void* g_defaultPanelMenuHost; // 2020e090, populated by menu-host creation
static ATOM g_panelMenuHostAtom; // 2020e094
static const GUID g_panelMenuInterfaceId = {
    0x4875a937, 0xdebd, 0x43d4, {0xbf, 0x61, 0x37, 0xe3, 0x4b, 0x59, 0x51, 0xd8}
}; // 200f3614

static const GUID g_panelMenuHostClassId = {
    0x8be5831f, 0xa49b, 0x4726, {0x99, 0x24, 0xe6, 0xef, 0x6e, 0x2e, 0x7a, 0xfe}
}; // 200f3604

static LPCSTR PanelMenuHostProperty()
{
    if (g_panelMenuHostAtom == 0) g_panelMenuHostAtom = GlobalAddAtomA("MenuHostWindow");
    return MAKEINTATOM(g_panelMenuHostAtom);
}

// 20138ee1. Original HWND in EAX and requested interface ID in EDI.
extern "C" void* __stdcall QueryPanelMenuHostSource(HWND hwnd, const GUID* interfaceId)
{
    void* host = g_defaultPanelMenuHost;
    if (hwnd != NULL) {
        HWND root = GetAncestor(hwnd, GA_ROOT);
        host = GetPropA(root, PanelMenuHostProperty());
    }
    if (host == NULL) return NULL;
    typedef HRESULT (__stdcall *QueryInterface)(void*, const GUID*, void**);
    void* result;
    HRESULT status = GraphicsClipSlot<QueryInterface>(host, 0)(host, interfaceId, &result);
    return SUCCEEDED(status) ? result : NULL;
}

// 20138f47. The original panel pointer arrives in EAX.
extern "C" void* __stdcall FindPanelMenuInterface(ClipWindowObserved* window)
{
    if (window == NULL) return QueryPanelMenuHostSource(NULL, &g_panelMenuInterfaceId);
    if (window->link == NULL || window->link->window == NULL) return NULL;
    return QueryPanelMenuHostSource(window->link->window, &g_panelMenuInterfaceId);
}

// 20139211. Keep an existing root-window property.
extern "C" HANDLE __stdcall AttachPanelMenuHostSource(HWND hwnd, HANDLE host)
{
    HWND root = GetAncestor(hwnd, GA_ROOT);
    HANDLE current = GetPropA(root, PanelMenuHostProperty());
    if (current == NULL && IsWindow(root)) {
        SetPropA(root, PanelMenuHostProperty(), host);
        return host;
    }
    return current;
}

// 2013928e. Removal returns the value observed before RemovePropA.
extern "C" HANDLE __stdcall DetachPanelMenuHostSource(HWND hwnd)
{
    HWND root = GetAncestor(hwnd, GA_ROOT);
    HANDLE host = GetPropA(root, PanelMenuHostProperty());
    if (host != NULL) RemovePropA(root, PanelMenuHostProperty());
    return host;
}

// API caller sequence in 2013f296 and 201401d3.
extern "C" void __stdcall ReleasePanelContextGraphicsSource(ClipWindowObserved* window, DWORD handle)
{
    if (handle == 0) return;
    void* menu = FindPanelMenuInterface(window);
    if (menu == NULL) return;
    typedef void (__stdcall *ReleaseMenuHandle)(void*, DWORD);
    GraphicsClipSlot<ReleaseMenuHandle>(menu, 0x70)(menu, handle);
}

typedef HRESULT (__stdcall *PanelMenuHostFactory)(const GUID*, void**);
struct PanelMenuHostCreateObserved {
    DWORD fields;
    PanelMenuHostFactory factory;
    const GUID* classId;
    DWORD reserved[4];
    HWND parent;
};
C_ASSERT(sizeof(PanelMenuHostCreateObserved) == 0x20);
C_ASSERT(offsetof(PanelMenuHostCreateObserved, parent) == 0x1c);

struct PanelMenuHostInstanceObserved {
    void** table;
    void* base;
    DWORD field08;
    DWORD field0c;
    DWORD field10;
};
C_ASSERT(sizeof(PanelMenuHostInstanceObserved) == 0x14);

extern void* g_defaultPanelMenuHostTable[]; // 200f3370
extern void* g_windowPanelMenuHostTable[]; // 200f3410
extern "C" HRESULT __stdcall CreateSimXuiPanelHostSource(const PanelMenuHostCreateObserved*, void**);
extern "C" HRESULT __stdcall CreateSimXuiPanelHostBaseSource(const GUID*, void**);

static HRESULT AllocatePanelMenuHostInstance(const GUID* classId, void** output, void** table)
{
    void* memory;
    AllocatePrivateHeapMemory(1, sizeof(PanelMenuHostInstanceObserved),
        &memory, g_factoryZeroInitializeBoundary);
    PanelMenuHostInstanceObserved* host = static_cast<PanelMenuHostInstanceObserved*>(memory);
    if (host != NULL) {
        host->base = NULL;
        host->field08 = 0;
        host->field0c = 1;
        host->field10 = 0;
        host->table = table;
    }
    *output = host;
    if (host == NULL) return E_OUTOFMEMORY;
    HRESULT status = CreateSimXuiPanelHostBaseSource(classId, &host->base);
    if (FAILED(status))
        GraphicsClipSlot<GraphicsClipWord>(host, 0x98)(host, 1);
    return status;
}

// 2013aeab and 2013af2f use distinct tables.
static HRESULT __stdcall CreateDefaultPanelMenuHostInstance(const GUID* classId, void** output)
{
    return AllocatePanelMenuHostInstance(classId, output, g_defaultPanelMenuHostTable);
}

static HRESULT __stdcall CreateWindowPanelMenuHostInstance(const GUID* classId, void** output)
{
    return AllocatePanelMenuHostInstance(classId, output, g_windowPanelMenuHostTable);
}

static void* QueryCreatedPanelMenuHost(void* host, const GUID& id)
{
    typedef HRESULT (__stdcall *QueryInterface)(void*, const GUID*, void**);
    void* result;
    if (SUCCEEDED(GraphicsClipSlot<QueryInterface>(host, 0)(host, &id, &result)))
        return result;
    typedef void (__stdcall *HostPair)(void*, void*);
    typedef void (__stdcall *HostMethod)(void*);
    GraphicsClipSlot<HostPair>(host, 0x58)(host, host);
    GraphicsClipSlot<HostMethod>(host, 0x28)(host);
    return NULL;
}

// 2013a20b. The owner remains responsible for clearing the published host.
extern "C" void* __cdecl GetOrCreateDefaultPanelMenuHostSource()
{
    void* host = g_defaultPanelMenuHost;
    if (host == NULL) {
        PanelMenuHostCreateObserved request = {
            0x3b, CreateDefaultPanelMenuHostInstance, &g_panelMenuHostClassId, {0}, NULL
        };
        CreateSimXuiPanelHostSource(&request, &host);
        g_defaultPanelMenuHost = host;
        typedef HWND (__stdcall *ReadHostWindow)(void*);
        HWND hwnd = GraphicsClipSlot<ReadHostWindow>(host, 0x44)(host);
        AttachPanelMenuHostSource(hwnd, host);
    }
    return QueryCreatedPanelMenuHost(host, g_panelMenuHostClassId);
}

// 2013a5be. The original parent arrives in EDI.
extern "C" void* __stdcall CreateRootPanelMenuHostSource(HWND parent)
{
    PanelMenuHostCreateObserved request = {
        0x3b, CreateWindowPanelMenuHostInstance, &g_panelMenuHostClassId, {0}, parent
    };
    void* host;
    CreateSimXuiPanelHostSource(&request, &host);
    AttachPanelMenuHostSource(parent, host);
    return QueryCreatedPanelMenuHost(host, g_panelMenuInterfaceId);
}

// 2013a534 adds a graphics controller notification after the same creation flow.
extern "C" void* __stdcall CreateAuxiliaryPanelMenuHostSource(HWND parent)
{
    void* result = CreateRootPanelMenuHostSource(parent);
    void* graphics = GetGraphicsControllerSource();
    GraphicsClipSlot<GraphicsClipNotify>(graphics, 0x38)(graphics);
    return result;
}

extern "C" void __stdcall DestroyPanelMenuXuiObjectSource(DWORD); // 20149253
extern "C" void __stdcall UnregisterPanelMenuXuiClassSource(const wchar_t*); // 2014927d
DWORD g_defaultPanelMenuRegistration; // 2020e09c

// 20138f9b, slot zero in both tables.
extern "C" HRESULT __stdcall QueryPanelMenuHostInstance(
    PanelMenuHostInstanceObserved* host, const GUID* id, void** output)
{
    *output = NULL;
    if (memcmp(id, &g_panelMenuHostClassId, sizeof(*id)) != 0 &&
        memcmp(id, &g_panelMenuInterfaceId, sizeof(*id)) != 0)
        return E_NOINTERFACE;
    *output = host;
    return S_OK;
}

// 20138c2c, slot +0x44 in both tables.
extern "C" HWND __stdcall ReadPanelMenuHostWindow(PanelMenuHostInstanceObserved* host)
{
    typedef HWND (__stdcall *ReadWindow)(void*);
    void* base = host->base;
    return GraphicsClipSlot<ReadWindow>(base, 0x44)(base);
}

static void DetachPanelMenuHostInstance(PanelMenuHostInstanceObserved* host, DWORD reason)
{
    if (host->field08 != 0) {
        DestroyPanelMenuXuiObjectSource(host->field08);
        host->field08 = 0;
    }
    DetachPanelMenuHostSource(ReadPanelMenuHostWindow(host));
    void* base = host->base;
    typedef void (__stdcall *DetachHost)(void*, DWORD);
    GraphicsClipSlot<DetachHost>(base, 0x58)(base, reason);
}

// 201395e9 and 2013a1ac, distinct slot +0x58 targets.
extern "C" void __stdcall DetachWindowPanelMenuHostInstance(
    PanelMenuHostInstanceObserved* host, DWORD reason)
{
    DetachPanelMenuHostInstance(host, reason);
}

extern "C" void __stdcall DetachDefaultPanelMenuHostInstance(
    PanelMenuHostInstanceObserved* host, DWORD reason)
{
    DetachPanelMenuHostInstance(host, reason);
    g_defaultPanelMenuHost = NULL;
    UnregisterPanelMenuXuiClassSource(L"FSXMenuBar");
    g_defaultPanelMenuRegistration = 0;
}

// 2013afb3. Original receiver in ECX, flags on the stack.
extern "C" PanelMenuHostInstanceObserved* __stdcall DeletePanelMenuHostInstance(
    PanelMenuHostInstanceObserved* host, DWORD flags)
{
    host->table = g_windowPanelMenuHostTable;
    if ((flags & 1) != 0) HeapFree(g_privateHeap, 0, host);
    return host;
}

// 20138b76, slot +0x28 in both tables.
extern "C" void __stdcall ReleasePanelMenuHostInstance(PanelMenuHostInstanceObserved* host)
{
    void* base = host->base;
    host->base = NULL;
    GraphicsClipSlot<GraphicsClipWord>(host, 0x98)(host, 1);
    if (base != NULL) {
        typedef void (__stdcall *ReleaseBase)(void*);
        GraphicsClipSlot<ReleaseBase>(base, 0x28)(base);
    }
}

typedef DWORD (__stdcall *PanelHostFocusCallback)(DWORD, DWORD, DWORD, DWORD);
typedef void (__stdcall *PanelHostChainCallback)(UINT, void*, void*, void*);
extern "C" void __stdcall SimXuiPanelHostChainMessageSource(UINT, void*, void*, void*);
extern "C" void __stdcall RegisterPanelHostChainSource(
    void**, PanelHostChainCallback, DWORD, void*, DWORD); // 200f6451
extern "C" void __stdcall RegisterPanelHostFocusSource(PanelHostFocusCallback);
extern "C" int __stdcall IsPanelHostElementDescendantSource(DWORD, DWORD);
extern "C" HRESULT __stdcall CreatePanelHostCanvasSource(DWORD*);
extern "C" void __stdcall SetPanelHostCanvasWindowSource(DWORD, HWND);
extern "C" void __stdcall SetPanelHostCanvasBoundsSource(DWORD, float, float);
extern "C" void __stdcall ReleasePanelHostWindowRecordSource(ClipWindowObserved**); // window.dll ordinal 14
extern "C" LONG __stdcall CreatePanelHostWindowRecordSource(ClipWindowObserved*, HWND); // 2011cc66
extern "C" int __stdcall ScalePanelHostDimensionsSource(ClipWindowObserved*, const SIZE*, SIZE*); // 2011d4cd
extern "C" void __stdcall FinalizePanelHostWindowRecordSource(ClipWindowObserved*); // 2011d262

// 201392f6. The callback pops four words and uses the first and third.
extern "C" DWORD __stdcall ReconcilePanelMenuHostFocus(
    DWORD previousElement, DWORD, DWORD nextElement, DWORD)
{
    ClipWindowObserved* window = NULL;
    DWORD rootElement = 0;
    void* host = g_defaultPanelMenuHost;
    if (host != NULL) {
        typedef ClipWindowObserved* (__stdcall *ReadWindowRecord)(void*);
        window = GraphicsClipSlot<ReadWindowRecord>(host, 0x40)(host);
        host = g_defaultPanelMenuHost;
        if (host != NULL) {
            typedef DWORD (__stdcall *ReadElement)(void*);
            rootElement = GraphicsClipSlot<ReadElement>(host, 0x3c)(host);
        }
    }
    DWORD element = nextElement != 0 ? nextElement : previousElement;
    if (window == NULL || element == 0 ||
        IsPanelHostElementDescendantSource(rootElement, element) == 0)
        return 0;
    HWND hwnd = window->link != NULL ? window->link->window : NULL;
    if (nextElement != 0) {
        if (hwnd != NULL) SetFocus(hwnd);
    } else if (GetFocus() == hwnd) {
        HWND parent = GetParent(hwnd);
        if (parent != NULL) {
            SetFocus(NULL);
            SetFocus(parent);
        }
    }
    return 0;
}

typedef void* (__stdcall *PreparePanelHostRecord)(
    void*, void*, const PanelMenuHostCreateObserved*, ClipWindowObserved**);

// 201391d1. The original leaves the base call's EAX intact.
extern "C" void* __stdcall PreparePanelMenuHostRecordTarget(
    PanelMenuHostInstanceObserved* host, void* instance,
    const PanelMenuHostCreateObserved* request, ClipWindowObserved** output)
{
    void* base = host->base;
    ClipWindowObserved* window = reinterpret_cast<ClipWindowObserved*>(host);
    void* result = GraphicsClipSlot<PreparePanelHostRecord>(base, 8)(base, instance, request, &window);
    if (output != NULL) *output = window;
    window->flags = 0x830e4000;
    window->groupKey = 0x6000;
    return result;
}

// 20138fee, slot +4 in both host tables.
extern "C" void* __stdcall InitializePanelMenuHost(
    PanelMenuHostInstanceObserved* host, void* instance, const PanelMenuHostCreateObserved* request)
{
    ClipWindowObserved* window;
    void* result = GraphicsClipSlot<PreparePanelHostRecord>(host, 8)(host, instance, request, &window);
    if (result != NULL) return result;

    HWND parent = g_mainWindowHandle; // 2020e010
    if ((request->fields & 0x20) != 0 && IsWindow(request->parent)) {
        DWORD& flags = *reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(window) + 0xc);
        flags |= GetPropA(request->parent, PanelWindowProperty()) != NULL ? 1 : 2;
        if ((flags & 3) != 0) parent = request->parent;
    }
    LONG status = CreatePanelHostWindowRecordSource(window, parent);
    if (status != 0) {
        ReleasePanelHostWindowRecordSource(&window);
        return reinterpret_cast<void*>(status);
    }

    HWND hwnd = window != NULL && window->link != NULL ? window->link->window : NULL;
    RECT bounds = {0, 0, 0, 0};
    GetClientRect(GetParent(hwnd), &bounds);
    LONG width = bounds.right - bounds.left;
    LONG height = bounds.bottom - bounds.top;
    const SIZE dimensions = {width, height};
    SIZE scaled = {0, 0};
    ScalePanelHostDimensionsSource(window, &dimensions, &scaled);
    BYTE* record = reinterpret_cast<BYTE*>(window);
    *reinterpret_cast<SIZE*>(record + 0x28) = scaled;
    const RECT client = {0, 0, width, height};
    *reinterpret_cast<RECT*>(record + 0xac) = client;
    *reinterpret_cast<RECT*>(record + 0xbc) = client;

    typedef void (__stdcall *AttachHostWindow)(void*, HWND, void*);
    GraphicsClipSlot<AttachHostWindow>(instance, 0xc)(instance, hwnd, instance);
    FinalizePanelHostWindowRecordSource(window);
    RegisterPanelHostChainSource(&g_mainWindowCommandCallbacks,
        SimXuiPanelHostChainMessageSource, 1, instance, 0);
    RegisterPanelHostFocusSource(ReconcilePanelMenuHostFocus);
    if (SUCCEEDED(CreatePanelHostCanvasSource(&host->field08))) {
        SetPanelHostCanvasWindowSource(host->field08, hwnd);
        SetPanelHostCanvasBoundsSource(host->field08, static_cast<float>(width), static_cast<float>(height));
    }
    return NULL;
}
