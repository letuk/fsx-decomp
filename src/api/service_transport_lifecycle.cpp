template <class Entry>
struct ServiceTransportVectorObserved {
    DWORD unknown00;
    Entry* begin;
    Entry* end;
    Entry* capacity;
};

typedef ServiceTransportVectorObserved<BYTE*> ServiceClientGroupObserved;
typedef ServiceTransportVectorObserved<ServiceClientGroupObserved*> ServiceClientGroupsObserved;
C_ASSERT(sizeof(ServiceClientGroupsObserved) == 0x10);
C_ASSERT(offsetof(ServiceClientGroupsObserved, begin) == 4);
C_ASSERT(sizeof(ServiceTransportTreeObserved) == 0xc);
C_ASSERT(sizeof(ServiceTransportTreeNodeObserved) == 0x18);

struct ServiceListenerConfigurationObserved {
    std::string transport;
    std::string scope;
    std::string address;
    DWORD maxClients;
    std::string endpoint;
    DWORD clientOption74;
    DWORD clientOption78;
};
C_ASSERT(sizeof(std::string) == 0x1c);

BYTE g_serviceClientRegistrationDisabled; // 2020da5c
BYTE g_serviceClientAcceptEnabled; // 2020d93b
ServiceTransportTreeObserved* g_serviceTransportTree; // 2020db68
static BYTE g_serviceTransportInitialized; // 2020da5d
static ServiceClientGroupsObserved* g_serviceClientGroups; // 2020da64

BYTE g_serviceWinsockStarted; // 2020da5e
BYTE g_servicePublishedIpv4Port; // 2020da5f
BYTE g_servicePublishedIpv6Port; // 2020db6c
DWORD g_serviceListenerSocketCount; // 2020da60
SOCKET g_serviceListenerSockets[64]; // 2020da68
static volatile LONG g_serviceLiveTransportClients; // 2020de24
static int g_serviceTransportAuxiliaryCount; // 201f9810
static void** g_serviceTransportAuxiliaryEntries; // 201f981c

extern void StartServiceSocketListenersBoundary(const ServiceListenerConfigurationObserved*); // 20115689
extern void StartServicePipeListenersBoundary(const ServiceListenerConfigurationObserved*); // 20115ad8
extern void SetServiceListenerRegistryStateBoundary(const char* name, DWORD port, BYTE* published); // 2011523c

// 20110614 and 20115d99–20115db6.
static ServiceTransportTreeObserved* CreateServiceTransportTree()
{
    ServiceTransportTreeObserved* tree = static_cast<ServiceTransportTreeObserved*>(
        AllocateServiceClientMemory(0, 0, sizeof(ServiceTransportTreeObserved)));
    if (tree == NULL) return NULL;
    ServiceTransportTreeNodeObserved* head = static_cast<ServiceTransportTreeNodeObserved*>(
        AllocateServiceClientMemory(0, 0, sizeof(ServiceTransportTreeNodeObserved)));
    if (head == NULL) {
        FreeServiceClientMemory(0, 0, tree);
        return NULL;
    }
    head->left = head->parent = head->right = head;
    head->color = head->sentinel = 1;
    tree->head = head;
    tree->count = 0;
    return tree;
}

// 20115d07. The original takes the configuration in ECX.
extern "C" void __stdcall InitializeServiceClientsSource(
    const ServiceListenerConfigurationObserved* configuration)
{
    if (g_serviceTransportInitialized == 0) {
        g_serviceTransportInitialized = 1;
        g_serviceClientGroups = static_cast<ServiceClientGroupsObserved*>(
            AllocateServiceClientMemory(0, 0, sizeof(ServiceClientGroupsObserved)));
        if (g_serviceClientGroups != NULL) {
            g_serviceClientGroups->begin = NULL;
            g_serviceClientGroups->end = NULL;
            g_serviceClientGroups->capacity = NULL;
        }
        g_serviceTransportTree = CreateServiceTransportTree();
        int disabled = g_serviceClientRegistrationDisabled != 0;
        ReadSelectedConfigurationInt("SimConnect", "InprocDisable", &disabled, NULL, 0);
        g_serviceClientRegistrationDisabled = disabled != 0;
    }
    if (configuration->transport == "Pipe")
        StartServicePipeListenersBoundary(configuration);
    else
        StartServiceSocketListenersBoundary(configuration);
}

// 201112ae. The tree indexes clients owned by the group vectors.
static void FreeServiceTransportSubtree(ServiceTransportTreeNodeObserved* node)
{
    while (node->sentinel == 0) {
        FreeServiceTransportSubtree(node->right);
        ServiceTransportTreeNodeObserved* left = node->left;
        FreeServiceClientMemory(0, 0, node);
        node = left;
    }
}

static void ClearServicePublishedPort(BYTE& published, const char* name)
{
    if (published == 0) return;
    SetServiceListenerRegistryStateBoundary(name, 0, NULL);
    published = 0;
}

static void ReleaseServiceTransportClients(ServiceClientGroupsObserved* groups)
{
    if (groups == NULL) return;
    g_serviceClientAcceptEnabled = 0;
    typedef void (__thiscall *ClientShutdown)(void*, DWORD, DWORD);
    for (ServiceClientGroupObserved** entry = groups->begin; entry != groups->end; ++entry) {
        ServiceClientGroupObserved* group = *entry;
        for (BYTE** client = group->begin; client != group->end; ++client) {
            GraphicsClipSlot<ClientShutdown>(*client, 8)(*client, 0, 0);
            ReleaseServiceClientReferenceSource(*client);
        }
        FreeServiceClientMemory(0, 0, group->begin);
        FreeServiceClientMemory(0, 0, group);
    }
}

// 20115e3a. Client shutdown precedes socket closure and worker quiescence.
extern "C" void __cdecl ShutDownServiceClientsSource()
{
    ClearServicePublishedPort(g_servicePublishedIpv4Port, "SimConnect_Port_IPv4");
    ClearServicePublishedPort(g_servicePublishedIpv6Port, "SimConnect_Port_IPv6");

    ServiceTransportTreeObserved* tree = g_serviceTransportTree;
    if (tree != NULL) {
        FreeServiceTransportSubtree(tree->head->parent);
        FreeServiceClientMemory(0, 0, tree->head);
        FreeServiceClientMemory(0, 0, tree);
    }
    g_serviceTransportTree = NULL;

    ReleaseServiceTransportClients(g_serviceClientGroups);
    for (DWORD i = 0; i < g_serviceListenerSocketCount; ++i) {
        if (g_serviceListenerSockets[i] != INVALID_SOCKET)
            closesocket(g_serviceListenerSockets[i]);
    }
    for (int i = 0; i < 20 && g_serviceLiveTransportClients != 0; ++i)
        Sleep(250);
    if (g_serviceWinsockStarted != 0) {
        WSACleanup();
        g_serviceWinsockStarted = 0;
    }
    if (g_serviceClientGroups != NULL) {
        FreeServiceClientMemory(0, 0, g_serviceClientGroups->begin);
        FreeServiceClientMemory(0, 0, g_serviceClientGroups);
    }
    g_serviceClientGroups = NULL;
    for (int i = 0; i < g_serviceTransportAuxiliaryCount; ++i) {
        FreeServiceClientMemory(0, 0, g_serviceTransportAuxiliaryEntries[i]);
        g_serviceTransportAuxiliaryEntries[i] = NULL;
    }
}
