typedef void (CALLBACK *ServicePipeWaitCallback)(void*, BOOLEAN);
typedef void (CALLBACK *ServiceIoCompletionCallback)(DWORD, DWORD, OVERLAPPED*);
extern "C" __declspec(dllimport) BOOL WINAPI RegisterWaitForSingleObject(
    PHANDLE, HANDLE, ServicePipeWaitCallback, void*, ULONG, ULONG);
extern "C" __declspec(dllimport) BOOL WINAPI UnregisterWait(HANDLE);
extern "C" __declspec(dllimport) BOOL WINAPI BindIoCompletionCallback(
    HANDLE, ServiceIoCompletionCallback, ULONG);

extern CRITICAL_SECTION g_serviceClientIndexLock; // 201f9830
extern BYTE g_serviceClientAcceptEnabled; // 2020d93b
extern "C" void __stdcall ResetServiceClientConnectionSource(BYTE*); // 2011a7ed
extern "C" void __stdcall CloseServiceClientConnectionSource(BYTE*, int, DWORD); // 2011a8d4
extern "C" bool __stdcall ReleaseServiceClientReferenceSource(BYTE*); // 20114b46
extern "C" void CALLBACK ServiceClientIoCompletionSource(DWORD, DWORD, OVERLAPPED*); // 2011ae51
extern "C" BOOL WINAPI AcceptServiceSocketSource(
    SOCKET, SOCKET, void*, DWORD, DWORD, DWORD, DWORD*, OVERLAPPED*); // mswsock.dll!AcceptEx
extern "C" BOOL WINAPI ConvertServicePipeSecuritySource(
    LPCSTR, DWORD, PSECURITY_DESCRIPTOR*, PULONG); // advapi32.dll IAT 200e1ccc

template<class Field>
static Field& ServiceClientField(BYTE* client, unsigned int offset)
{
    return *reinterpret_cast<Field*>(client + offset);
}

// 201151b0. The transport completion callback is a separate target.
extern "C" void CALLBACK OnServiceClientPipeReady(void* context, BOOLEAN)
{
    BYTE* client = static_cast<BYTE*>(context);
    if (ServiceClientField<DWORD>(client, 0x18) != 1 ||
        ReleaseServiceClientReferenceSource(client)) return;
    HANDLE pipe = ServiceClientField<HANDLE>(client, 8);
    if (pipe == INVALID_HANDLE_VALUE) return;
    DWORD transferred;
    if (!GetOverlappedResult(pipe, &ServiceClientField<OVERLAPPED>(client, 0x1e4), &transferred, FALSE)) {
        GetLastError();
        return;
    }
    if (BindIoCompletionCallback(pipe, ServiceClientIoCompletionSource, 0)) {
        typedef void (__thiscall *ActivateServiceClient)(void*);
        GraphicsClipSlot<ActivateServiceClient>(client, 0x10)(client);
    }
}

static void StartServiceClientSocketAccept(BYTE* client)
{
    SOCKET accepted = socket(ServiceClientField<int>(client, 0x174), SOCK_STREAM, 0);
    ServiceClientField<SOCKET>(client, 8) = accepted;
    DWORD& state = ServiceClientField<DWORD>(client, 0xc);
    if (accepted == INVALID_SOCKET) {
        state = 0;
        return;
    }
    if (client[0x178] != 0) {
        int enabled = 1;
        setsockopt(accepted, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&enabled), sizeof(enabled));
    }
    state = 1;
    InterlockedIncrement(&ServiceClientField<LONG>(client, 0x1d4));
    if (!AcceptServiceSocketSource(ServiceClientField<SOCKET>(client, 0x170), accepted,
        ServiceClientField<void*>(client, 0x3c), ServiceClientField<DWORD>(client, 0x168) - 0x120,
        0x90, 0x90, &ServiceClientField<DWORD>(client, 0x1c),
        &ServiceClientField<OVERLAPPED>(client, 0x17c)) && WSAGetLastError() != ERROR_IO_PENDING) {
        state = 0;
        ServiceClientField<SOCKET>(client, 8) = INVALID_SOCKET;
        closesocket(accepted);
        ReleaseServiceClientReferenceSource(client);
    }
}

static void StartServiceClientPipeAccept(BYTE* client)
{
    HANDLE event = ServiceClientField<HANDLE>(client, 0x1f4);
    ResetEvent(event);
    HANDLE& wait = ServiceClientField<HANDLE>(client, 0x1f8);
    if (wait != INVALID_HANDLE_VALUE) {
        HANDLE oldWait = wait;
        wait = INVALID_HANDLE_VALUE;
        if (!UnregisterWait(oldWait)) GetLastError();
    }
    if (!RegisterWaitForSingleObject(&wait, event, OnServiceClientPipeReady, client, INFINITE, 0x18)) {
        GetLastError();
        return;
    }

    SECURITY_ATTRIBUTES security = {sizeof(security), NULL, FALSE};
    if (client[0x1e1] == 0 &&
        !ConvertServicePipeSecuritySource(
            "D:P(D;OICI;GA;;;S-1-5-2)(A;OICI;GA;;;SY)(A;OICI;GA;;;CO)(A;OICI;GA;;;BA)(A;OICI;GA;;;IU)",
            1, &security.lpSecurityDescriptor, NULL))
        GetLastError();
    LPCSTR name = ServiceClientField<LPCSTR>(client, 0x1fc);
    if (name == NULL) name = "\\\\.\\pipe\\Microsoft Flight Simulator\\SimConnect";
    HANDLE pipe = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 0,
        PIPE_UNLIMITED_INSTANCES, 0x2000, 0x2000, 5000, security.lpSecurityDescriptor != NULL ? &security : NULL);
    ServiceClientField<HANDLE>(client, 8) = pipe;
    if (security.lpSecurityDescriptor != NULL) LocalFree(security.lpSecurityDescriptor);
    if (pipe == INVALID_HANDLE_VALUE) {
        GetLastError();
        return;
    }

    DWORD& state = ServiceClientField<DWORD>(client, 0xc);
    state = 1;
    InterlockedIncrement(&ServiceClientField<LONG>(client, 0x1d4));
    if (!ConnectNamedPipe(pipe, &ServiceClientField<OVERLAPPED>(client, 0x1e4)) &&
        GetLastError() == ERROR_IO_PENDING) {
        DWORD status = GetLastError();
        if (status == ERROR_PIPE_CONNECTED) {
            if (!SetEvent(event)) GetLastError();
        } else if (status != ERROR_IO_PENDING) {
            GetLastError();
        }
        return;
    }
    state = 0;
    ServiceClientField<HANDLE>(client, 8) = INVALID_HANDLE_VALUE;
    CloseHandle(pipe);
    ReleaseServiceClientReferenceSource(client);
    GetLastError();
}

// 20114ee9. Original receiver in ECX.
extern "C" void __stdcall StartServiceClientAccept(BYTE* client)
{
    DWORD key = ServiceClientField<DWORD>(client, 0x1cc);
    EnterCriticalSection(&g_serviceClientIndexLock);
    RemoveServiceClientIndexEntry(&key);
    LeaveCriticalSection(&g_serviceClientIndexLock);
    ResetServiceClientConnectionSource(client);
    key = ServiceClientField<DWORD>(client, 0x1cc);
    EnterCriticalSection(&g_serviceClientIndexLock);
    bool indexed = InsertServiceClientIndexEntry(key, client);
    LeaveCriticalSection(&g_serviceClientIndexLock);
    client[0x1e0] = 0;
    if (!indexed || g_serviceClientAcceptEnabled == 0) return;

    DWORD transport = ServiceClientField<DWORD>(client, 0x18);
    if (transport == 0) StartServiceClientSocketAccept(client);
    else if (transport == 1) StartServiceClientPipeAccept(client);
}

// 20114e71. The original receiver is in ECX.
extern "C" void __stdcall StopServiceClientAccept(BYTE* client, int reportError, DWORD reason)
{
    HANDLE& pipe = ServiceClientField<HANDLE>(client, 8);
    if (ServiceClientField<DWORD>(client, 0x18) == 1 && pipe != INVALID_HANDLE_VALUE) {
        HANDLE connected = pipe;
        pipe = INVALID_HANDLE_VALUE;
        if (!DisconnectNamedPipe(connected)) GetLastError();
        CloseHandle(connected);
    }
    DWORD key = ServiceClientField<DWORD>(client, 0x1cc);
    EnterCriticalSection(&g_serviceClientIndexLock);
    RemoveServiceClientIndexEntry(&key);
    LeaveCriticalSection(&g_serviceClientIndexLock);
    CloseServiceClientConnectionSource(client, reportError, reason);
}
