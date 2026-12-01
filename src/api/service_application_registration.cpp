// 2020d920. Application registrations own protocol clients. The signed-key
// transport tree at 2020db68 stores references to separate listener clients.
typedef std::map<DWORD, BYTE*> ServicePacketRegistrations;
static ServicePacketRegistrations g_servicePacketRegistrations;

// 2010c714.
extern "C" BYTE** __stdcall FindOrInsertServicePacketClientSlotSource(const DWORD* key)
{
    return &g_servicePacketRegistrations[*key];
}

// 200fe54f / 2010c798.
extern "C" const BYTE* __stdcall FindServicePacketClientSource(DWORD key)
{
    ServicePacketRegistrations::iterator entry = g_servicePacketRegistrations.find(key);
    return entry == g_servicePacketRegistrations.end() ? NULL : entry->second;
}

static void EraseServicePacketRegistration(ServicePacketRegistrations::iterator entry)
{
    BYTE* client = entry->second;
    if (client != NULL) {
        DestroyServicePacketClientSource(client);
        FreeServiceClientMemory(0, 0, client);
    }
    g_servicePacketRegistrations.erase(entry);
}

// 200fe4cc.
extern "C" void __stdcall RemoveServiceConnectionRegistrationBoundary(DWORD key)
{
    ServicePacketRegistrations::iterator entry = g_servicePacketRegistrations.find(key);
    if (entry != g_servicePacketRegistrations.end()) EraseServicePacketRegistration(entry);
}

// Registration loop in 200fe28e. Remaining object shutdown is delegated.
static void ShutDownServicePacketRegistrations()
{
    while (!g_servicePacketRegistrations.empty()) {
        ServicePacketRegistrations::iterator entry = g_servicePacketRegistrations.begin();
        DWORD transportKey = entry->second != NULL ?
            ServiceClientField<DWORD>(entry->second, 0x2e4) : entry->first;
        EraseServicePacketRegistration(entry);
        DWORD* response = static_cast<DWORD*>(AllocateServiceClientMemory(0, 0, 0xc));
        if (response != NULL) {
            response[0] = 0xc;
            response[1] = 4;
            response[2] = 3;
            SendServicePacketBufferSource(transportKey, response, 0xc);
        }
    }
}

// 200f7ba9 -> 200f77d0. Export callbacks belong to SimConnect.dll.
extern "C" void __cdecl MainServiceCallback7ba9(ULONG_PTR, ULONG_PTR)
{
    if (g_mainWindowServiceDispatchEnabled == 0) return;
    typedef DWORD (WINAPI *ServiceDispatchExport)(DWORD, DWORD, DWORD);
    for (int i = 0; i < g_serviceDispatchExportsCount; ++i)
        reinterpret_cast<ServiceDispatchExport>(g_serviceDispatchExports[i])(0, 0xfffffffe, 0xfffffffd);
}

extern "C" void __cdecl InitializeServiceLogBoundary(); // 20118721
extern "C" void __cdecl InitializeServiceConsoleBoundary(); // 20117652
extern "C" void __cdecl InitializeServiceObjectsBoundary(); // 200fdab8

// 200f7bb6. Call the service-window entry on every invocation.
extern "C" void __stdcall InitializeMainWindowServicesSource(
    const ServiceListenerConfigurationObserved* configuration)
{
    if (g_mainWindowServicesActive == 0) {
        g_mainWindowServicesActive = 1;
        InitializeServiceLogBoundary();
        InitializeServiceConsoleBoundary();
        g_serviceQueueDispatchCallback = DispatchServicePacketSource;
        RegisterCallbackListOwnerBoundary(&g_mainServiceCallbacks40, MainServiceCallback7b9f, 0, 0, 0);
        RegisterCallbackListOwnerBoundary(&g_mainServiceCallbacks34, MainServiceCallback7b95, 0, 0, 0);
        RegisterCallbackListOwnerBoundary(&g_mainServiceCallbacks4c, MainServiceCallback7b7b, 0, 0, 0);
        RegisterCallbackListOwnerBoundary(&g_mainServiceCallbacks34, MainServiceCallback7ba9, 0, 0, 0);
        RegisterCallbackListOwnerBoundary(&g_mainServiceCallbacks4c, MainServiceCallback7ba9, 0, 0, 0);
        InitializeServiceObjectsBoundary();
    }
    InitializeServiceWindowSource(configuration);
}
