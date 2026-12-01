struct ServiceQueueNodeObserved {
    ServiceQueueNodeObserved* next;
    void* payload;
    DWORD payloadBytes;
    DWORD generation;
    DWORD unknown10;
    const BYTE* client;
    DWORD dispatchArgument;
    DWORD timestampLow;
    DWORD timestampHigh;
};

struct ServiceQueueObserved {
    CRITICAL_SECTION* lock;
    ServiceQueueNodeObserved* head;
    ServiceQueueNodeObserved* tail;
    DWORD count;
    DWORD bytes;
};
C_ASSERT(sizeof(ServiceQueueObserved) == 0x14);
C_ASSERT(offsetof(ServiceQueueNodeObserved, payload) == 4);
C_ASSERT(offsetof(ServiceQueueNodeObserved, timestampLow) == 0x1c);

ServiceQueueObserved* g_serviceWindowQueue; // 2020d900
BYTE g_serviceWindowInitialized; // 2020d908
ATOM g_serviceWindowClass; // 2020d90c
HWND g_serviceWindow; // 2020d910
extern ServiceQueueObserved g_serviceDispatchQueue; // 2020e150
extern "C" void __stdcall ServiceWindowCallbackSource(ULONG_PTR, ULONG_PTR); // 200f724b
extern "C" void __cdecl ShutDownServiceClientsSource(); // 20115e3a

static ServiceQueueNodeObserved* DetachServiceQueue(ServiceQueueObserved* queue)
{
    EnterCriticalSection(queue->lock);
    ServiceQueueNodeObserved* head = queue->head;
    queue->head = NULL;
    queue->tail = NULL;
    queue->count = 0;
    queue->bytes = 0;
    LeaveCriticalSection(queue->lock);
    return head;
}

// 200f7793. The caller owns the detached chain.
extern "C" ServiceQueueNodeObserved* __cdecl DetachServiceWindowQueue()
{
    ServiceQueueObserved* queue = g_serviceWindowQueue;
    return queue != NULL ? DetachServiceQueue(queue) : NULL;
}

static void FreeServiceQueueChain(ServiceQueueNodeObserved* node)
{
    while (node != NULL) {
        ServiceQueueNodeObserved* next = node->next;
        if (node->payload != NULL) HeapFree(g_privateHeap, 0, node->payload);
        HeapFree(g_privateHeap, 0, node);
        node = next;
    }
}

typedef void (__stdcall *ServiceQueueDispatchCallback)(DWORD, void*, DWORD);
ServiceQueueDispatchCallback g_serviceQueueDispatchCallback; // 2020d904
DWORD g_serviceDispatchTimestampLow, g_serviceDispatchTimestampHigh; // 2020bbe0, 2020bbe4
static BYTE g_serviceWindowDispatching; // 2020e2c1
static BYTE g_mainWindowServiceDispatching; // 2020e2c0
BYTE g_mainWindowServiceDispatchEnabled; // 2020d909
struct ServiceListenerConfigurationObserved;
extern "C" void __stdcall InitializeServiceClientsSource(
    const ServiceListenerConfigurationObserved* configuration); // 20115d07

// 200f7107.
static void AppendServiceQueueNode(ServiceQueueObserved* queue, ServiceQueueNodeObserved* node)
{
    EnterCriticalSection(queue->lock);
    if (queue->head == NULL) queue->head = node;
    else queue->tail->next = node;
    queue->tail = node;
    ++queue->count;
    queue->bytes += node->payloadBytes;
    LeaveCriticalSection(queue->lock);
}

// 200f76d7. EAX carries the node in the original.
extern "C" void __stdcall RouteServiceQueueNode(ServiceQueueNodeObserved* node)
{
    if (g_serviceWindowQueue == NULL) return;
    if (node->payloadBytes > 0xf) {
        DWORD kind = static_cast<const DWORD*>(node->payload)[2];
        if (kind == 0xf0000003) {
            LARGE_INTEGER timestamp;
            if (QueryPerformanceCounter(&timestamp)) {
                node->timestampLow = timestamp.LowPart;
                node->timestampHigh = timestamp.HighPart;
            }
        } else if (kind == 0xf000000b && node->payloadBytes == 0x1c && g_serviceWindow != NULL) {
            AppendServiceQueueNode(&g_serviceDispatchQueue, node);
            PostMessageA(g_serviceWindow, WM_USER, 0, 0);
            return;
        }
    }
    AppendServiceQueueNode(g_serviceWindowQueue, node);
    PostMessageA(g_mainWindowHandle, WM_COMMAND, 0x2002a, 0);
}

// 200f71c2.
extern "C" void __stdcall DispatchDetachedServiceQueue(ServiceQueueNodeObserved* node)
{
    while (node != NULL) {
        g_serviceDispatchTimestampLow = node->timestampLow;
        g_serviceDispatchTimestampHigh = node->timestampHigh;
        if (static_cast<LONG>(node->payloadBytes) > 0) {
            DWORD size = *static_cast<const DWORD*>(node->payload);
            if (size >= 0x10 && g_serviceQueueDispatchCallback != NULL) {
                DWORD generation = node->client != NULL ?
                    *reinterpret_cast<const DWORD*>(node->client + 0x1cc) : 0;
                if (generation == node->generation)
                    g_serviceQueueDispatchCallback(node->dispatchArgument, node->payload, size);
            }
        }
        ServiceQueueNodeObserved* next = node->next;
        if (node->payload != NULL) HeapFree(g_privateHeap, 0, node->payload);
        HeapFree(g_privateHeap, 0, node);
        node = next;
    }
}

// 200f7426.
extern "C" LRESULT CALLBACK ServiceWindowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message != WM_USER) return DefWindowProcA(hwnd, message, wParam, lParam);
    if (g_serviceWindowDispatching == 0) {
        g_serviceWindowDispatching = 1;
        DispatchDetachedServiceQueue(DetachServiceQueue(&g_serviceDispatchQueue));
        g_serviceWindowDispatching = 0;
    }
    return 0;
}

extern int g_serviceDispatchExportsCount; // 201f96b8
extern FARPROC* g_serviceDispatchExports; // 201f96c4
extern BYTE g_serviceClientRegistrationDisabled; // 2020da5c
extern "C" void __stdcall AppendServiceDispatchExportSource(const FARPROC*); // 200f7829
extern "C" void __stdcall SetServiceClientRegistrationSource(DWORD, DWORD, DWORD); // 201164e2
extern "C" void* __stdcall AllocateServiceClientMemory(DWORD, DWORD, DWORD); // 200f7137
extern "C" void __stdcall FreeServiceClientMemory(DWORD, DWORD, void*); // 200f7158
extern "C" void __stdcall DispatchServiceClientDataSource(DWORD, DWORD, DWORD, DWORD); // 200f7177

struct ServiceClientRegistrationObserved {
    DWORD size;
    DWORD version;
    DWORD client;
    DWORD context;
    void* (__stdcall *allocate)(DWORD, DWORD, DWORD);
    void (__stdcall *release)(DWORD, DWORD, void*);
    void (__stdcall *dispatch)(DWORD, DWORD, DWORD, DWORD);
    void (__stdcall *releaseAlternate)(DWORD, DWORD, void*);
};
C_ASSERT(sizeof(ServiceClientRegistrationObserved) == 0x20);

static void RegisterServiceClientDescriptor(const DWORD* descriptor)
{
    if (g_serviceClientRegistrationDisabled != 0 ||
        descriptor[0] != 0x18 || descriptor[1] != 1 ||
        descriptor[2] == 0 || descriptor[3] == 0 || descriptor[4] == 0 || descriptor[5] == 0)
        return;
    ServiceClientRegistrationObserved registration = {
        0x20, 2, descriptor[2], descriptor[3], AllocateServiceClientMemory,
        FreeServiceClientMemory, DispatchServiceClientDataSource, FreeServiceClientMemory
    };
    typedef BOOL (__stdcall *AcceptRegistration)(ServiceClientRegistrationObserved*);
    if (reinterpret_cast<AcceptRegistration>(descriptor[4])(&registration))
        SetServiceClientRegistrationSource(descriptor[2], descriptor[3], descriptor[5]);
}

// 200f724b. The second argument points to the application's event record.
extern "C" void __stdcall ServiceWindowCallbackSource(ULONG_PTR event, ULONG_PTR eventRecord)
{
    if (event != 0x2002a) return;
    ULONG_PTR candidate = reinterpret_cast<const ULONG_PTR*>(eventRecord)[3];
    if (candidate == 0) {
        if (g_mainWindowServiceDispatchEnabled != 0 && g_mainWindowServiceDispatching == 0) {
            g_mainWindowServiceDispatching = 1;
            DispatchDetachedServiceQueue(DetachServiceWindowQueue());
            g_mainWindowServiceDispatching = 0;
        }
        return;
    }
    HMODULE module = reinterpret_cast<HMODULE>(candidate);
    char path[MAX_PATH + 1];
    DWORD length = GetModuleFileNameA(module, path, MAX_PATH);
    if (length == 0) {
        RegisterServiceClientDescriptor(reinterpret_cast<const DWORD*>(candidate));
        return;
    }
    path[length] = '\0';
    if (strstr(path, "SimConnect.dll") == NULL) return;
    FARPROC dispatch = GetProcAddress(module, "SimConnect_CallDispatch");
    if (dispatch == NULL) return;
    for (int i = 0; i < g_serviceDispatchExportsCount; ++i) {
        if (g_serviceDispatchExports[i] == dispatch) return;
    }
    AppendServiceDispatchExportSource(&dispatch);
}

// 200f7809, API ordinal 323.
extern "C" void __cdecl EnableMainWindowServiceDispatch()
{
    g_mainWindowServiceDispatchEnabled = 1;
    PostMessageA(g_mainWindowHandle, WM_COMMAND, 0x2002a, 0);
}

// 200f74ab and the queue-header constructor at 200f70ba.
extern "C" void __stdcall InitializeServiceWindowSource(
    const ServiceListenerConfigurationObserved* configuration)
{
    if (g_serviceWindowInitialized == 0) {
        g_serviceWindowInitialized = 1;
        void* memory;
        AllocatePrivateHeapMemory(1, sizeof(ServiceQueueObserved), &memory, g_factoryZeroInitializeBoundary);
        ServiceQueueObserved* queue = static_cast<ServiceQueueObserved*>(memory);
        if (queue != NULL) {
            queue->head = queue->tail = NULL;
            queue->count = queue->bytes = 0;
            AllocatePrivateHeapMemory(1, sizeof(CRITICAL_SECTION), &memory, g_factoryZeroInitializeBoundary);
            queue->lock = static_cast<CRITICAL_SECTION*>(memory);
            if (queue->lock != NULL) InitializeCriticalSection(queue->lock);
        }
        g_serviceWindowQueue = queue;
        RegisterCallbackListOwnerBoundary(&g_serviceWindowCallbacks,
            reinterpret_cast<RegisteredCallbackBoundary>(ServiceWindowCallbackSource), 0, 0, 0);
        WNDCLASSA windowClass = {0};
        windowClass.lpfnWndProc = ServiceWindowProcedure;
        windowClass.lpszClassName = "CD7CFFA8-06F0-416c-A0C7-9061C125D353.FSX";
        g_serviceWindowClass = RegisterClassA(&windowClass);
        g_serviceWindow = CreateWindowExA(0, MAKEINTATOM(g_serviceWindowClass), "",
            0, 0, 0, 0, 0, reinterpret_cast<HWND>(-3), NULL, NULL, NULL);
    }
    InitializeServiceClientsSource(configuration);
}

// 200f757e. Producers are shut down before either queue is drained.
extern "C" void __cdecl ShutDownServiceWindowSource()
{
    ShutDownServiceClientsSource();
    RemoveMainCallbackListEntry(&g_serviceWindowCallbacks,
        reinterpret_cast<RegisteredCallbackBoundary>(ServiceWindowCallbackSource), 0, 0, 0);
    DestroyWindow(g_serviceWindow);
    g_serviceWindow = NULL;
    UnregisterClassA(MAKEINTATOM(g_serviceWindowClass), NULL);
    g_serviceWindowClass = 0;

    FreeServiceQueueChain(DetachServiceWindowQueue());
    FreeServiceQueueChain(DetachServiceQueue(&g_serviceDispatchQueue));
    ServiceQueueObserved* queue = g_serviceWindowQueue;
    if (queue != NULL) {
        if (queue->lock != NULL) {
            DeleteCriticalSection(queue->lock);
            HeapFree(g_privateHeap, 0, queue->lock);
        }
        queue->lock = NULL;
        queue->count = 0;
        queue->bytes = 0;
        HeapFree(g_privateHeap, 0, queue);
    }
    g_serviceWindowInitialized = 0;
    g_serviceWindowQueue = NULL;
}
