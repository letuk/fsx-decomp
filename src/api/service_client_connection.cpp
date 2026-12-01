static DWORD g_serviceConnectionGeneration; // 2020de20
static volatile LONG g_serviceConnectionStatusPending; // 2020de28
static DWORD g_serviceConnectionPollCounter; // 2020e2c4

extern "C" void __stdcall RemoveServiceConnectionRegistrationBoundary(DWORD); // 200fe4cc

static HANDLE CreateServicePipeIoEvent()
{
    HANDLE event = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (event == NULL) printf("CreateEvent failed with %d.\n", GetLastError());
    return event;
}

// 2011a7ed.
extern "C" void __stdcall ResetServiceClientConnectionSource(BYTE* client)
{
    ServiceQueueObserved& queue = ServiceClientField<ServiceQueueObserved>(client, 0x20);
    FreeServiceQueueChain(DetachServiceQueue(&queue));
    CRITICAL_SECTION* lock = client[0x4c] == 0 ? NULL :
        &ServiceClientField<CRITICAL_SECTION>(client, 0x50);
    if (lock != NULL) EnterCriticalSection(lock);
    void*& activeWrite = ServiceClientField<void*>(client, 0x1c0);
    FreeServiceClientMemory(0, 0, activeWrite);
    activeWrite = NULL;
    client[0x34] = 0;
    if (++g_serviceConnectionGeneration == 0) g_serviceConnectionGeneration = 1;
    ServiceClientField<DWORD>(client, 0x1cc) = g_serviceConnectionGeneration;
    ServiceClientField<DWORD>(client, 0x1dc) = 0xffffffff;
    if (lock != NULL) LeaveCriticalSection(lock);

    BYTE* receiveBuffer = ServiceClientField<BYTE*>(client, 0x3c);
    ServiceClientField<BYTE*>(client, 0x44) = receiveBuffer;
    ServiceClientField<BYTE*>(client, 0x48) = receiveBuffer;
    if (ServiceClientField<DWORD>(client, 0x18) == 1) {
        ServiceClientField<HANDLE>(client, 0x1b4) = CreateServicePipeIoEvent();
        ServiceClientField<HANDLE>(client, 0x18c) = CreateServicePipeIoEvent();
    }
}

static void CloseServiceClientHandle(HANDLE& handle)
{
    if (handle == INVALID_HANDLE_VALUE) return;
    HANDLE previous = handle;
    handle = INVALID_HANDLE_VALUE;
    if (previous != NULL) CloseHandle(previous);
}

// 2011a8d4.
extern "C" void __stdcall CloseServiceClientConnectionSource(BYTE* client, int reportError, DWORD reason)
{
    CRITICAL_SECTION* lock = client[0x4c] == 0 ? NULL :
        &ServiceClientField<CRITICAL_SECTION>(client, 0x50);
    if (lock != NULL) EnterCriticalSection(lock);
    DWORD& state = ServiceClientField<DWORD>(client, 0xc);
    DWORD previousState = state;
    state = 0;
    ServiceClientField<DWORD>(client, 0x1cc) = 0;
    if (lock != NULL) LeaveCriticalSection(lock);

    DWORD transport = ServiceClientField<DWORD>(client, 0x18);
    if (previousState != 0 && transport == 0) {
        if (reportError != 0) {
            ServiceClientField<DWORD>(client, 0x10) = WSAGetLastError();
            ServiceClientField<DWORD>(client, 0x14) = reason;
        }
        SOCKET& socket = ServiceClientField<SOCKET>(client, 8);
        if (previousState == 2) {
            shutdown(socket, SD_BOTH);
            CancelIo(reinterpret_cast<HANDLE>(socket));
        }
        SOCKET previous = socket;
        socket = INVALID_SOCKET;
        closesocket(previous);
    } else if (previousState != 0 && transport == 1) {
        if (reportError != 0) {
            ServiceClientField<DWORD>(client, 0x10) = GetLastError();
            ServiceClientField<DWORD>(client, 0x14) = reason;
        }
        CloseServiceClientHandle(ServiceClientField<HANDLE>(client, 8));
        CloseServiceClientHandle(ServiceClientField<HANDLE>(client, 0x18c));
        CloseServiceClientHandle(ServiceClientField<HANDLE>(client, 0x1b4));
    }
    ServiceClientField<LONG>(client, 0x1d8) = reportError;
    if (reportError != 0) InterlockedExchange(&g_serviceConnectionStatusPending, 1);
}

// 20116120. Consume one report from the listener groups.
static bool ReadServiceConnectionStatus(bool force, DWORD& key, LONG& status, DWORD& reason)
{
    const int connectTimeOption = 0x700c; // SO_CONNECT_TIME in the original.
    LONG pending = InterlockedExchange(&g_serviceConnectionStatusPending, 0);
    ServiceClientGroupsObserved* groups = g_serviceClientGroups;
    if ((!force && pending == 0) || groups == NULL) return false;
    for (ServiceClientGroupObserved** group = groups->begin; group != groups->end; ++group) {
        for (BYTE** entry = (*group)->begin; entry != (*group)->end; ++entry) {
            BYTE* client = *entry;
            bool timedOut = false;
            if (ServiceClientField<DWORD>(client, 0x18) == 0 &&
                ServiceClientField<DWORD>(client, 0xc) == 1) {
                DWORD seconds = 0;
                int size = sizeof(seconds);
                if (getsockopt(ServiceClientField<SOCKET>(client, 8), SOL_SOCKET,
                    connectTimeOption, reinterpret_cast<char*>(&seconds), &size) == 0 &&
                    seconds != 0xffffffff && seconds > 3) {
                    typedef void (__thiscall *StopClient)(void*, int, DWORD);
                    GraphicsClipSlot<StopClient>(client, 8)(client, 7, 0xc000013f);
                    timedOut = true;
                }
            }
            LONG& report = ServiceClientField<LONG>(client, 0x1d8);
            if (report != 0 || timedOut) {
                key = ServiceClientField<DWORD>(client, 4);
                status = InterlockedExchange(&report, 0);
                reason = ServiceClientField<DWORD>(client, 0x14);
                return true;
            }
        }
    }
    return false;
}

// 200f7a62. Connection state is polled by application callbacks.
static void DispatchServiceConnectionStatus(bool force)
{
    DWORD key;
    LONG status;
    DWORD reason;
    while (ReadServiceConnectionStatus(force, key, status, reason)) {
        if (g_servicePacketLogLevel < 4) {
            const char* format = "I/O Error! (%d, %08X)";
            if (status == 4 || status == 5) format = "Disconnected! (%d, %08X)";
            else if (status == 7) format = "Inactive! (%d, %08X)";
            LogServicePacketSource(key, 0, format, status, reason);
        }
        RemoveServiceConnectionRegistrationBoundary(key);
        BYTE* client = FindServiceTransportClient(static_cast<LONG>(key));
        if (client != NULL) GraphicsClipSlot<GraphicsClipNotify>(client, 4)(client);
    }
}

extern "C" void __cdecl MainServiceCallback7b7b(ULONG_PTR, ULONG_PTR)
{
    DispatchServiceConnectionStatus((g_serviceConnectionPollCounter & 3) == 0);
    ++g_serviceConnectionPollCounter;
}

extern "C" void __cdecl MainServiceCallback7b95(ULONG_PTR, ULONG_PTR)
{
    DispatchServiceConnectionStatus(false);
}

extern "C" void __cdecl MainServiceCallback7b9f(ULONG_PTR, ULONG_PTR)
{
    DispatchServiceConnectionStatus(true);
}
