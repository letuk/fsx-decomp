// The property set is owned by simprop.dll. Only the slots used by api.dll
// are modeled here, and each receives the property set on the stack.
struct ServiceListenerPropertySet;
extern "C" HRESULT __stdcall SimPropertySet_ReadFile(const char*, const GUID*, DWORD, DWORD, DWORD,
    const GUID*, ServiceListenerPropertySet**);
extern "C" HRESULT __stdcall SimPropertySet_GetBool(ServiceListenerPropertySet*, const GUID*, DWORD, DWORD, BOOL*);
extern "C" HRESULT __stdcall SimPropertySet_GetText(ServiceListenerPropertySet*, const GUID*, DWORD, DWORD, const char**);
extern "C" HRESULT __stdcall SimPropertySet_GetULong(ServiceListenerPropertySet*, const GUID*, DWORD, DWORD, DWORD*);
extern "C" int __stdcall BuildServiceListenerConfigurationPathBoundary(
    DWORD selector, char* path, DWORD capacity, const char* subdirectory, const char* filename); // 20133f57

static const GUID g_listenerDocument = {0xDFD821E6, 0xBB11, 0x41BA, {0x92, 0x7C, 0xE0, 0xE8, 0x1C, 0x00, 0x09, 0x22}};
static const GUID g_listenerSchema = {0xEE6FD77B, 0x14BB, 0x497C, {0xAE, 0x59, 0x0C, 0xCD, 0xD9, 0x0E, 0xAA, 0x68}};
static const GUID g_listenerDisabled = {0x0882927D, 0x81A3, 0x42C7, {0xAF, 0x2F, 0xD6, 0x9D, 0x73, 0xFE, 0x74, 0x5E}};
static const GUID g_listenerEntry = {0x433A02FE, 0xD648, 0x4DEF, {0x86, 0xC0, 0xC1, 0xF7, 0x23, 0xDB, 0x1B, 0x1C}};
static const GUID g_listenerProtocol = {0x277A4B72, 0x1AFD, 0x4495, {0x9A, 0x46, 0xF9, 0x42, 0x2A, 0x07, 0x28, 0x87}};
static const GUID g_listenerScope = {0x99D5570F, 0x53B7, 0x4E9B, {0xAF, 0xA4, 0x12, 0x6A, 0xC8, 0x09, 0x94, 0xF9}};
static const GUID g_listenerAddress = {0xBEE8483E, 0xBFBD, 0x4EF6, {0x8A, 0xC4, 0x84, 0x26, 0x0F, 0x9E, 0x1F, 0x2E}};
static const GUID g_listenerEndpoint = {0xB47ACFC2, 0x4C69, 0x4185, {0x97, 0xB6, 0x09, 0x16, 0x69, 0x46, 0x46, 0x32}};
static const GUID g_listenerMaxClients = {0x694EE6D3, 0xF587, 0x4B0D, {0xA1, 0xA7, 0x4B, 0x04, 0xCC, 0x3C, 0x94, 0xF4}};
static const GUID g_listenerMaxReceive = {0x9A988B19, 0x23F5, 0x4347, {0x8F, 0xE0, 0x2D, 0x7D, 0x14, 0x9B, 0x4A, 0xF8}};
static const GUID g_listenerNoDelay = {0xBE998207, 0x9FB9, 0x4809, {0x96, 0x37, 0x96, 0x53, 0x76, 0x29, 0xC7, 0x54}};

class ServiceListenerPropertySetOwner {
public:
    ServiceListenerPropertySet* value;
    ServiceListenerPropertySetOwner() : value(NULL) {}
    ~ServiceListenerPropertySetOwner()
    {
        if (value != NULL) {
            typedef ULONG (__stdcall *Release)(ServiceListenerPropertySet*);
            GraphicsClipSlot<Release>(value, 8)(value);
        }
    }
private:
    ServiceListenerPropertySetOwner(const ServiceListenerPropertySetOwner&);
    ServiceListenerPropertySetOwner& operator=(const ServiceListenerPropertySetOwner&);
};

static void SetDefaultServiceListenerConfiguration(ServiceListenerConfigurationObserved& configuration,
    const char* protocol)
{
    configuration.transport = protocol;
    configuration.scope = "local";
    configuration.address.clear();
    configuration.endpoint = "0";
    configuration.maxClients = 64;
    configuration.clientOption74 = 0xa080;
    configuration.clientOption78 = 0;
}

// 200fb303. The default pipe call in 200fb4d7 is inline in the original.
static void StartDefaultServiceListener(unsigned int protocol)
{
    static const char* const protocols[] = {"IPv4", "IPv6", "Pipe"};
    if (protocol >= sizeof(protocols) / sizeof(protocols[0])) return;
    ServiceListenerConfigurationObserved configuration;
    SetDefaultServiceListenerConfiguration(configuration, protocols[protocol]);
    InitializeMainWindowServicesSource(&configuration);
}

static void ReadServiceListenerText(ServiceListenerPropertySet* entry,
    const GUID& property, std::string& value)
{
    const char* text = NULL;
    if (SUCCEEDED(SimPropertySet_GetText(entry, &property, 0, 0, &text)) && text != NULL && text[0] != '\0')
        value = text;
}

static void StartConfiguredServiceListeners(ServiceListenerPropertySet* document, bool (&defaults)[3])
{
    BOOL disabled = FALSE;
    if (SUCCEEDED(SimPropertySet_GetBool(document, &g_listenerDisabled, 0, 0, &disabled)) && disabled)
        return;
    typedef int (__stdcall *EntryCount)(ServiceListenerPropertySet*, const GUID*);
    typedef HRESULT (__stdcall *ReadEntry)(ServiceListenerPropertySet*, const GUID*, DWORD,
        ServiceListenerPropertySet**);
    int count = GraphicsClipSlot<EntryCount>(document, 0x38)(document, &g_listenerEntry);
    for (int i = 0; i < count; ++i) {
        ServiceListenerPropertySetOwner entry;
        if (FAILED(GraphicsClipSlot<ReadEntry>(document, 0x3c)(
            document, &g_listenerEntry, i, &entry.value)) || entry.value == NULL) continue;
        ServiceListenerConfigurationObserved configuration;
        SetDefaultServiceListenerConfiguration(configuration, "Auto");
        disabled = FALSE;
        SimPropertySet_GetBool(entry.value, &g_listenerDisabled, 0, 0, &disabled);
        ReadServiceListenerText(entry.value, g_listenerProtocol, configuration.transport);
        ReadServiceListenerText(entry.value, g_listenerScope, configuration.scope);
        ReadServiceListenerText(entry.value, g_listenerAddress, configuration.address);
        ReadServiceListenerText(entry.value, g_listenerEndpoint, configuration.endpoint);
        if (SUCCEEDED(SimPropertySet_GetULong(entry.value, &g_listenerMaxClients, 0, 0,
            &configuration.maxClients)) && configuration.maxClients > 1000)
            configuration.maxClients = 1000;
        DWORD maxReceive = 0xa080;
        if (SUCCEEDED(SimPropertySet_GetULong(entry.value, &g_listenerMaxReceive, 0, 0, &maxReceive)) &&
            maxReceive > configuration.clientOption74)
            configuration.clientOption74 = maxReceive < 0xffff ? maxReceive : 0xffff;
        BOOL noDelay = FALSE;
        SimPropertySet_GetBool(entry.value, &g_listenerNoDelay, 0, 0, &noDelay);
        configuration.clientOption78 = noDelay;

        if (configuration.scope == "local" && configuration.endpoint == "0") {
            if (configuration.transport == "IPv4") defaults[0] = false;
            if (configuration.transport == "IPv6") defaults[1] = false;
            if (configuration.transport == "Pipe") defaults[2] = false;
        }
        if (!disabled) InitializeMainWindowServicesSource(&configuration);
    }
}

// 200fb4d7. A disabled document skips configured entries and retains defaults.
extern "C" void __cdecl ConfigureServiceListenersSource()
{
    bool defaults[] = {true, true, true};
    char path[MAX_PATH] = {0};
    BuildServiceListenerConfigurationPathBoundary(0x1a, path, sizeof(path), NULL, "SimConnect.xml");
    unsigned int attributes;
    if (QueryPathAttributes(&attributes, path, 0) == 0 && attributes != 0xffffffffu) {
        ServiceListenerPropertySetOwner document;
        if (SUCCEEDED(SimPropertySet_ReadFile(path, &g_listenerSchema, 0, 2, 0,
            &g_listenerDocument, &document.value)) && document.value != NULL)
            StartConfiguredServiceListeners(document.value, defaults);
    }
    if (defaults[2]) StartDefaultServiceListener(2);
    if (defaults[1]) StartDefaultServiceListener(1);
    if (defaults[0]) StartDefaultServiceListener(0);
    if (g_servicePacketLogLevel < 1) LogServicePacketSource(0, 7, "\n\n");
}
