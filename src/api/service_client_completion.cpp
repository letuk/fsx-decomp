extern "C" BOOL __stdcall ContinueServiceClientWriteSource(BYTE*, DWORD); // 2011ac24
extern "C" int __stdcall InspectServiceClientReceiveBufferSource(BYTE*, void*); // 2011aa7f
extern "C" void __stdcall ContinueServiceClientReadSource(BYTE*); // 2011ad8b

// 2011a782. Its embedded queue is drained by 2011a4eb.
static void DestroyServiceClientIoStorage(BYTE* client)
{
    ServiceQueueObserved* queue = &ServiceClientField<ServiceQueueObserved>(client, 0x20);
    FreeServiceQueueChain(DetachServiceQueue(queue));
    void* receiveBuffer = ServiceClientField<void*>(client, 0x3c);
    if (receiveBuffer != NULL) HeapFree(g_privateHeap, 0, receiveBuffer);
    BYTE* message = ServiceClientField<BYTE*>(client, 0x16c);
    if (message != NULL) {
        void* data = ServiceClientField<void*>(message, 8);
        if (data != NULL) HeapFree(g_privateHeap, 0, data);
        HeapFree(g_privateHeap, 0, message);
    }
    ServiceClientField<void*>(client, 0x44) = NULL;
    ServiceClientField<void*>(client, 0x48) = NULL;
    if (client[0x4c] != 0) {
        DeleteCriticalSection(&ServiceClientField<CRITICAL_SECTION>(client, 0x50));
        client[0x4c] = 0;
    }
}

// 20114b46. The original client arrives in EAX and the bool returns in AL.
extern "C" bool __stdcall ReleaseServiceClientReferenceSource(BYTE* client)
{
    if (InterlockedDecrement(&ServiceClientField<LONG>(client, 0x1d4)) != 0) return false;
    DestroyServiceClientIoStorage(client);
    GraphicsClipSlot<GraphicsClipWord>(client, 0)(client, 1);
    return true;
}

static void ReportServiceClientCompletion(BYTE* client, DWORD reason, DWORD status)
{
    typedef void (__thiscall *ClientError)(void*, DWORD, DWORD);
    GraphicsClipSlot<ClientError>(client, 8)(client, reason, status);
}

static void CompleteServiceClientRead(BYTE* client, DWORD transferred)
{
    if (ServiceClientField<DWORD>(client, 0xc) == 1)
        GraphicsClipSlot<GraphicsClipNotify>(client, 0x10)(client);
    ServiceClientField<DWORD>(client, 0x44) += transferred;
    ServiceClientField<DWORD>(client, 0x1c) = transferred;
    DWORD& firstTransfer = ServiceClientField<DWORD>(client, 0x1dc);
    if (firstTransfer == 0xffffffffu) firstTransfer = transferred;

    void*& message = ServiceClientField<void*>(client, 0x16c);
    int result = InspectServiceClientReceiveBufferSource(client, message);
    while (result == 0) {
        typedef void (__thiscall *DeliverServiceMessage)(void*, void*);
        GraphicsClipSlot<DeliverServiceMessage>(client, 0xc)(client, message);
        result = InspectServiceClientReceiveBufferSource(client, message);
    }
    switch (result) {
    case 2: ReportServiceClientCompletion(client, 1, 0x80004004u); break;
    case 3: ReportServiceClientCompletion(client, 2, 0x80004004u); break;
    case 4: ReportServiceClientCompletion(client, 3, 0x8007000eu); break;
    default: ContinueServiceClientReadSource(client); break;
    }
}

// 2011ae51. The native OVERLAPPED record is followed by the client and operation byte.
extern "C" void CALLBACK ServiceClientIoCompletionSource(DWORD status, DWORD transferred, OVERLAPPED* operation)
{
    if (operation == NULL) return;
    BYTE* storage = reinterpret_cast<BYTE*>(operation);
    BYTE* client = ServiceClientField<BYTE*>(storage, 0x14);
    if (status != 0 && (status != 0x80000005u || ServiceClientField<DWORD>(client, 0x18) != 1)) {
        DWORD reason = 9;
        switch (status) {
        case 0xc0000120u: reason = 8; break;
        case 0xc000013cu: case 0xc000014bu: case 0xc000020du: reason = 5; break;
        }
        ReportServiceClientCompletion(client, reason, status);
    } else if (transferred == 0) {
        ReportServiceClientCompletion(client, 4, 0xc000013eu);
    } else if (storage[0x18] == 0) {
        CompleteServiceClientRead(client, transferred);
    } else if (ServiceClientField<DWORD>(client, 0xc) == 2) {
        CRITICAL_SECTION* lock = &ServiceClientField<CRITICAL_SECTION>(client, 0x50);
        if (client[0x4c] != 0) EnterCriticalSection(lock);
        ContinueServiceClientWriteSource(client, 1);
        if (client[0x4c] != 0) LeaveCriticalSection(lock);
    }
    ReleaseServiceClientReferenceSource(client);
}
