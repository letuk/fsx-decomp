struct ServiceTransportTreeNodeObserved {
    ServiceTransportTreeNodeObserved* left;
    ServiceTransportTreeNodeObserved* parent;
    ServiceTransportTreeNodeObserved* right;
    LONG key;
    BYTE* client;
    BYTE color;
    BYTE sentinel;
};
struct ServiceTransportTreeObserved {
    DWORD unknown00;
    ServiceTransportTreeNodeObserved* head;
    DWORD count;
};
C_ASSERT(offsetof(ServiceTransportTreeNodeObserved, sentinel) == 0x15);
extern ServiceTransportTreeObserved* g_serviceTransportTree; // 2020db68

// 20116676, reduced to its exact-key lookup result.
static BYTE* FindServiceTransportClient(LONG key)
{
    if (g_serviceTransportTree == NULL) return NULL;
    ServiceTransportTreeNodeObserved* head = g_serviceTransportTree->head;
    ServiceTransportTreeNodeObserved* candidate = head;
    for (ServiceTransportTreeNodeObserved* node = head->parent; node->sentinel == 0;) {
        if (node->key < key) {
            node = node->right;
        } else {
            candidate = node;
            node = node->left;
        }
    }
    return candidate != head && candidate->key == key ? candidate->client : NULL;
}

// 2011639f.
extern "C" DWORD __stdcall ReadServicePacketTransportGenerationSource(DWORD clientId)
{
    if (g_serviceClientRegistrationDisabled != 0) return 0;
    BYTE* client = FindServiceTransportClient(static_cast<LONG>(clientId));
    return client != NULL ? ServiceClientField<DWORD>(client, 0x1cc) : 0;
}

// 2011a9d8. Client state and queue use distinct locks.
static void QueueServiceTransportWrite(BYTE* client, ServiceQueueNodeObserved* node)
{
    CRITICAL_SECTION* lock = &ServiceClientField<CRITICAL_SECTION>(client, 0x50);
    bool locked = client[0x4c] != 0;
    if (locked) EnterCriticalSection(lock);
    if (ServiceClientField<DWORD>(client, 0xc) == 2) {
        AppendServiceQueueNode(&ServiceClientField<ServiceQueueObserved>(client, 0x20), node);
        ContinueServiceClientWriteSource(client, 0);
        if (locked) LeaveCriticalSection(lock);
        return;
    }
    if (locked) LeaveCriticalSection(lock);
    FreeServiceQueueChain(node);
}

// 2011628d. Ownership is transferred to the callback or write queue.
extern "C" void __stdcall SendServicePacketBufferSource(DWORD clientId, void* payload, DWORD bytes)
{
    BYTE* client = FindServiceTransportClient(static_cast<LONG>(clientId));
    if (client == NULL) {
        FreeServiceClientMemory(0, 0, payload);
        return;
    }
    typedef void (__stdcall *SendCallback)(DWORD, DWORD, DWORD, void*);
    SendCallback send = ServiceClientField<SendCallback>(client, 0x204);
    DWORD generation = ServiceClientField<DWORD>(client, 0x1cc);
    if (send != NULL && ServiceClientField<DWORD>(client, 0xc) != 0) {
        send(generation, ServiceClientField<DWORD>(client, 0x200), bytes, payload);
        return;
    }
    const DWORD nodeBytes = offsetof(ServiceQueueNodeObserved, client);
    C_ASSERT(offsetof(ServiceQueueNodeObserved, client) == 0x14);
    ServiceQueueNodeObserved* node = static_cast<ServiceQueueNodeObserved*>(
        AllocateServiceClientMemory(0, 0, nodeBytes));
    if (node == NULL) {
        FreeServiceClientMemory(0, 0, payload);
        return;
    }
    node->next = NULL;
    node->payload = payload;
    node->payloadBytes = bytes;
    node->generation = generation;
    node->unknown10 = 0;
    QueueServiceTransportWrite(client, node);
}
