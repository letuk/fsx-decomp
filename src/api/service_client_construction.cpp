static DWORD g_serviceNextTransportClientKey; // 2020de1c
static int g_serviceTransportAuxiliaryCapacity; // 201f9814

extern "C" void WINAPI GetServiceAcceptAddressesBoundary(
    void*, DWORD, DWORD, DWORD, sockaddr**, int*, sockaddr**, int*); // GetAcceptExSockaddrs

// 20114dbd, derived slot +0x10.
static void __fastcall ActivateServiceListenerClient(BYTE* client, void*)
{
    DWORD& state = ServiceClientField<DWORD>(client, 0xc);
    if (state != 1) return;
    DWORD transport = ServiceClientField<DWORD>(client, 0x18);
    if (transport == 0) {
        sockaddr* local = NULL;
        sockaddr* remote = NULL;
        int localLength = 0;
        int remoteLength = 0;
        GetServiceAcceptAddressesBoundary(ServiceClientField<void*>(client, 0x3c),
            ServiceClientField<DWORD>(client, 0x168) - 0x120,
            0x90, 0x90, &local, &localLength, &remote, &remoteLength);
        memcpy(client + 0x68, local, 0x80);
        memcpy(client + 0xe8, remote, 0x80);
        if (BindIoCompletionCallback(ServiceClientField<HANDLE>(client, 8),
            ServiceClientIoCompletionSource, 0))
            state = 2;
    } else if (transport == 1) {
        state = 2;
        ContinueServiceClientReadSource(client);
    }
}

static void DestroyServiceClientBase(BYTE* client)
{
    InterlockedDecrement(&g_serviceLiveTransportClients);
    ServiceQueueObserved& queue = ServiceClientField<ServiceQueueObserved>(client, 0x20);
    if (queue.lock != NULL) {
        DeleteCriticalSection(queue.lock);
        FreeServiceClientMemory(0, 0, queue.lock);
        queue.lock = NULL;
    }
    queue.count = queue.bytes = 0;
}

// The __fastcall adapters use ECX for the receiver and ignore EDX.
static BYTE* __fastcall DeleteServiceListenerClient(BYTE* client, void*, DWORD flags)
{
    if (ServiceClientField<DWORD>(client, 0x18) == 1) {
        HANDLE& wait = ServiceClientField<HANDLE>(client, 0x1f8);
        if (wait != INVALID_HANDLE_VALUE) {
            HANDLE registeredWait = wait;
            wait = INVALID_HANDLE_VALUE;
            UnregisterWait(registeredWait);
        }
        HANDLE& event = ServiceClientField<HANDLE>(client, 0x1f4);
        if (event != NULL && event != INVALID_HANDLE_VALUE) CloseHandle(event);
        event = INVALID_HANDLE_VALUE;
    }
    DestroyServiceClientBase(client);
    if ((flags & 1) != 0) FreeServiceClientMemory(0, 0, client);
    return client;
}

static void __fastcall StartServiceListenerClientSlot(BYTE* client, void*)
{
    StartServiceClientAccept(client);
}

static void __fastcall StopServiceListenerClientSlot(BYTE* client, void*, int reportError, DWORD reason)
{
    StopServiceClientAccept(client, reportError, reason);
}

// Five slots verified at 200f23d4. The callback ABI is checked per slot.
static void* g_serviceListenerClientTable[] = {
    reinterpret_cast<void*>(&DeleteServiceListenerClient),
    reinterpret_cast<void*>(&StartServiceListenerClientSlot),
    reinterpret_cast<void*>(&StopServiceListenerClientSlot),
    reinterpret_cast<void*>(&DeliverServiceReceivedMessage),
    reinterpret_cast<void*>(&ActivateServiceListenerClient)
};

// 20116ee1 / 20116fc5. Entries own the heap buffer once a pipe client adopts it.
static bool RegisterServicePipeName(char* name)
{
    for (int i = 0; i < g_serviceTransportAuxiliaryCount; ++i) {
        if (g_serviceTransportAuxiliaryEntries[i] == name) return true;
    }
    if (g_serviceTransportAuxiliaryCount == g_serviceTransportAuxiliaryCapacity) {
        int capacity = g_serviceTransportAuxiliaryCapacity;
        if (capacity > 0x0fffffff) return false;
        capacity = capacity == 0 ? 5 : capacity * 2;
        void** storage = static_cast<void**>(AllocateServiceClientMemory(0, 0, capacity * sizeof(*storage)));
        if (storage == NULL) return false;
        if (g_serviceTransportAuxiliaryCount != 0)
            memcpy(storage, g_serviceTransportAuxiliaryEntries, g_serviceTransportAuxiliaryCount * sizeof(*storage));
        FreeServiceClientMemory(0, 0, g_serviceTransportAuxiliaryEntries);
        g_serviceTransportAuxiliaryEntries = storage;
        g_serviceTransportAuxiliaryCapacity = capacity;
    }
    g_serviceTransportAuxiliaryEntries[g_serviceTransportAuxiliaryCount++] = name;
    return true;
}

// 2011a549 followed by 20114b77 or its socket-only inline equivalent.
static BYTE* ConstructServiceListenerClient(BYTE* client, bool pipe, char* pipeName)
{
    CRITICAL_SECTION* queueLock = static_cast<CRITICAL_SECTION*>(
        AllocateServiceClientMemory(0, 0, sizeof(CRITICAL_SECTION)));
    if (queueLock == NULL) return NULL;
    InitializeCriticalSection(queueLock);
    ServiceClientField<void**>(client, 0) = g_serviceListenerClientTable;
    ServiceClientField<SOCKET>(client, 8) = INVALID_SOCKET;
    ServiceClientField<DWORD>(client, 0xc) = 0;
    ServiceClientField<DWORD>(client, 0x10) = 0;
    ServiceClientField<DWORD>(client, 0x14) = 0;
    ServiceClientField<DWORD>(client, 0x18) = pipe ? 1 : 0;
    ServiceQueueObserved& queue = ServiceClientField<ServiceQueueObserved>(client, 0x20);
    queue.lock = queueLock;
    queue.head = queue.tail = NULL;
    queue.count = queue.bytes = 0;
    client[0x34] = 0;
    ServiceClientField<void*>(client, 0x3c) = NULL;
    ServiceClientField<DWORD>(client, 0x40) = 0;
    ServiceClientField<void*>(client, 0x44) = NULL;
    ServiceClientField<void*>(client, 0x48) = NULL;
    client[0x4c] = 0;
    ServiceClientField<ServiceReceivedMessageObserved*>(client, 0x16c) = NULL;
    ServiceClientField<SOCKET>(client, 0x170) = INVALID_SOCKET;
    client[0x178] = 0;
    ServiceClientField<HANDLE>(client, 0x18c) = INVALID_HANDLE_VALUE;
    ServiceClientField<DWORD>(client, 0x198) = 0;
    ServiceClientField<HANDLE>(client, 0x1b4) = INVALID_HANDLE_VALUE;
    ServiceClientField<void*>(client, 0x1c0) = NULL;
    ServiceClientField<DWORD>(client, 0x1cc) = 0;
    ServiceClientField<DWORD>(client, 0x1d0) = 0x400;
    ServiceClientField<LONG>(client, 0x1d4) = 1;
    ServiceClientField<DWORD>(client, 0x1d8) = 0;
    ServiceClientField<DWORD>(client, 0x1dc) = 0xffffffff;
    client[0x1e0] = client[0x1e1] = 0;
    ServiceClientField<HANDLE>(client, 0x1f8) = INVALID_HANDLE_VALUE;
    ServiceClientField<char*>(client, 0x1fc) = NULL;
    ServiceClientField<DWORD>(client, 0x200) = 0;
    ServiceClientField<DWORD>(client, 0x204) = 0;
    if (pipe) {
        ZeroMemory(client + 0x1e4, 0x10);
        HANDLE event = CreateEventA(NULL, TRUE, FALSE, NULL);
        ServiceClientField<HANDLE>(client, 0x1f4) = event;
        if (event != NULL && pipeName != NULL && RegisterServicePipeName(pipeName))
            ServiceClientField<char*>(client, 0x1fc) = pipeName;
    }
    InterlockedIncrement(&g_serviceLiveTransportClients);
    return client;
}

// 2011a66f. ECX supplies addrinfo::ai_family for sockets and zero for pipes.
static bool ConfigureServiceListenerClient(BYTE* client, int family, DWORD option74,
    SOCKET listener, bool noDelay)
{
    ServiceClientField<int>(client, 0x174) = family;
    ServiceClientField<DWORD>(client, 0x1d0) = option74;
    ServiceClientField<SOCKET>(client, 0x170) = listener;
    client[0x178] = noDelay;
    BYTE* receiveBuffer = AllocateServiceBuffer(0x800);
    ServiceClientField<BYTE*>(client, 0x3c) = receiveBuffer;
    ServiceClientField<DWORD>(client, 0x168) = 0x800;
    ZeroMemory(client + 0x17c, sizeof(OVERLAPPED));
    ZeroMemory(client + 0x1a4, sizeof(OVERLAPPED));
    ServiceClientField<BYTE*>(client, 0x190) = client;
    ServiceClientField<BYTE*>(client, 0x1b8) = client;
    client[0x194] = 0;
    client[0x195] = client[0x1bc] = client[0x1bd] = 1;
    ServiceReceivedMessageObserved* message = static_cast<ServiceReceivedMessageObserved*>(
        AllocateServiceClientMemory(0, 0, sizeof(ServiceReceivedMessageObserved)));
    if (message != NULL) ZeroMemory(message, sizeof(*message));
    ServiceClientField<ServiceReceivedMessageObserved*>(client, 0x16c) = message;
    InitializeCriticalSection(&ServiceClientField<CRITICAL_SECTION>(client, 0x50));
    client[0x4c] = 1;
    ServiceClientField<DWORD>(client, 4) = g_serviceNextTransportClientKey++;
    return receiveBuffer != NULL && message != NULL;
}
