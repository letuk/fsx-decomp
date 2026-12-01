extern "C" HMODULE g_languageModule; // 2020e028
extern "C" char g_savedWindowLocation[]; // shared scratch 2020d770

static CallbackArrayObserved g_resourceModules = {
    0, 0, 32, sizeof(HMODULE), 0, 0, NULL
}; // 201f70b8

// 201384ea / export 152. Duplicate module handles are allowed.
extern "C" int __stdcall RegisterResourceModule(HMODULE module, HMODULE* token)
{
    HMODULE* record = static_cast<HMODULE*>(AppendCallbackArrayRecord(&g_resourceModules));
    *record = module;
    *token = module;
    return 0;
}

// 20138509 / export 153. Uses the direct DWORD specialization of 2013bfe4.
extern "C" int __stdcall UnregisterResourceModule(HMODULE token)
{
    for (int i = 0; i < g_resourceModules.count; ++i) {
        BYTE* record = CallbackArrayRecord(&g_resourceModules, i);
        if (*reinterpret_cast<HMODULE*>(record) == token) {
            RemoveCallbackArrayRecord(&g_resourceModules, record);
            return 0;
        }
    }
    return -1;
}

struct ResourceStringRequest {
    UINT resource;
    char* output;
    int capacity;
    int hits;
};

// 201386ea. The iterator uses the returned length to stop at the first hit.
static void* __stdcall VisitResourceString(void* record, void* context)
{
    ResourceStringRequest* request = static_cast<ResourceStringRequest*>(context);
    int length = LoadStringA(*static_cast<HMODULE*>(record), request->resource, request->output, request->capacity);
    if (length != 0) ++request->hits;
    return reinterpret_cast<void*>(length);
}

// 20138550 / export 154. The original leaves the length in EAX.
extern "C" int __stdcall LoadSplashString(unsigned int resource, char* output, int capacity)
{
    ResourceStringRequest request = { resource, output, capacity, 0 };
    int length = reinterpret_cast<int>(VisitCallbackArray(&g_resourceModules, &request,
        VisitResourceString, 1));
    if (length == 0) return LoadStringA(g_languageModule, resource, output, capacity);
    return length;
}

// 201385a8 / export 155. A missing string leaves a null output pointer.
extern "C" int __stdcall AllocateResourceString(UINT resource, char** output)
{
    char text[1024];
    *output = NULL;
    int length = LoadSplashString(resource, text, sizeof(text));
    if (length == 0) return 0;

    SIZE_T bytes = length + 1;
    if (g_heapInitialized == 0) InitializeHeapManager();
    *output = static_cast<char*>(HeapAlloc(g_privateHeap, 0, bytes));
    if (*output == NULL) {
        *output = static_cast<char*>(HeapAlloc(g_privateHeap, 0, bytes));
        if (*output == NULL) {
            HMODULE module = g_languageModule;
            if (module == NULL) module = GetModuleHandleA(NULL);
            LoadStringA(module, 8, g_savedWindowLocation, MAX_PATH);
            MessageBoxA(NULL, g_savedWindowLocation, NULL, MB_ICONHAND);
            TerminateProcess(GetCurrentProcess(), 1);
        }
    }
    CopyResolvedPath(*output, text, bytes);
    return length;
}
