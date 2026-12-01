#include <wincrypt.h>
#include <wintrust.h>

typedef HRESULT (WINAPI *AddonVerifyTrust)(HWND, GUID*, WINTRUST_DATA*);
typedef void (WINAPI *AddonGetPolicyFlags)(DWORD*);
typedef void (WINAPI *AddonSetPolicyFlags)(DWORD);
typedef CRYPT_PROVIDER_DATA* (WINAPI *AddonReadProviderData)(HANDLE);
typedef CRYPT_PROVIDER_SGNR* (WINAPI *AddonReadProviderSigner)(CRYPT_PROVIDER_DATA*, DWORD, BOOL, DWORD);
typedef BOOL (WINAPI *AddonVerifyChainPolicy)(LPCSTR, PCCERT_CHAIN_CONTEXT,
    PCERT_CHAIN_POLICY_PARA, PCERT_CHAIN_POLICY_STATUS);

struct AddonTrustProvider {
    HMODULE winTrust;
    AddonVerifyTrust verify;
    AddonGetPolicyFlags getPolicy;
    AddonSetPolicyFlags setPolicy;
    AddonReadProviderData providerData;
    AddonReadProviderSigner signer;
    HMODULE crypt32;
    AddonVerifyChainPolicy verifyChain;
};
C_ASSERT(sizeof(AddonTrustProvider) == 0x20);
C_ASSERT(offsetof(AddonTrustProvider, verifyChain) == 0x1c);
C_ASSERT(sizeof(WINTRUST_DATA) == 0x30);
C_ASSERT(sizeof(WINTRUST_FILE_INFO) == 0x10);
C_ASSERT(offsetof(CRYPT_PROVIDER_SGNR, pChainContext) == 0x28);

static AddonTrustProvider* g_addonTrustProvider; // 2020de90
static DWORD g_addonTrustProviderPhase; // 2020de94
static HCRYPTPROV g_addonHashProvider; // 2020de8c
static bool g_addonTrustShutdownRegistered; // 2020de1b
extern "C" HWND __cdecl GetFsUiTrustOwnerBoundary(); // fsui.dll ordinal 6, IAT 200e12e0

// 20147f31. An allocated provider can remain present with an empty table.
static void BindAddonTrustProvider(AddonTrustProvider& provider)
{
    provider.winTrust = LoadLibraryExW(L"WINTRUST.DLL", NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!provider.winTrust) return;
    provider.verify = reinterpret_cast<AddonVerifyTrust>(GetProcAddress(provider.winTrust, "WinVerifyTrustEx"));
    provider.getPolicy = reinterpret_cast<AddonGetPolicyFlags>(GetProcAddress(provider.winTrust, "WintrustGetRegPolicyFlags"));
    provider.setPolicy = reinterpret_cast<AddonSetPolicyFlags>(GetProcAddress(provider.winTrust, "WintrustSetRegPolicyFlags"));
    provider.providerData = reinterpret_cast<AddonReadProviderData>(GetProcAddress(provider.winTrust, "WTHelperProvDataFromStateData"));
    provider.signer = reinterpret_cast<AddonReadProviderSigner>(GetProcAddress(provider.winTrust, "WTHelperGetProvSignerFromChain"));
    if (!provider.verify || !provider.getPolicy || !provider.setPolicy || !provider.providerData || !provider.signer) {
        FreeLibrary(provider.winTrust);
        ZeroMemory(&provider, sizeof(provider));
    }
}

static bool EnsureAddonTrustProvider()
{
    if (!g_addonTrustProvider) {
        void* storage = NULL;
        AllocatePrivateHeapMemory(1, sizeof(AddonTrustProvider), &storage,
            g_factoryZeroInitializeBoundary);
        if (!storage) return false;
        AddonTrustProvider* provider = new (storage) AddonTrustProvider;
        ZeroMemory(provider, sizeof(*provider));
        BindAddonTrustProvider(*provider);
        g_addonTrustProvider = provider;
    }
    return true;
}

// 201234e2. Bind on demand and permit another attempt after a failed binding.
static bool EnsureAddonChainPolicy(AddonTrustProvider& provider)
{
    if (!provider.winTrust) return false;
    if (!provider.crypt32) {
        HMODULE crypt32 = LoadLibraryExW(L"Crypt32.dll", NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!crypt32) return false;
        provider.verifyChain = reinterpret_cast<AddonVerifyChainPolicy>(
            GetProcAddress(crypt32, "CertVerifyCertificateChainPolicy"));
        if (!provider.verifyChain) {
            FreeLibrary(crypt32);
            return false;
        }
        provider.crypt32 = crypt32;
    }
    return true;
}

// 2012387e and the common release sequence shared by the two shutdown paths.
static void ReleaseAddonTrustProvider()
{
    if (g_addonHashProvider) {
        CryptReleaseContext(g_addonHashProvider, 0);
        g_addonHashProvider = 0;
    }
    AddonTrustProvider* provider = g_addonTrustProvider;
    if (provider) {
        if (provider->winTrust) FreeLibrary(provider->winTrust);
        if (provider->crypt32) FreeLibrary(provider->crypt32);
        HeapFree(g_privateHeap, 0, provider);
        g_addonTrustProvider = NULL;
    }
}

// 201238c8. The registered callback uses callee stack cleanup (RET 8).
extern "C" void __stdcall AgeAddonTrustProviderSource(ULONG_PTR, ULONG_PTR)
{
    if (!g_addonTrustProviderPhase) return;
    if (g_addonTrustProviderPhase == 1) ReleaseAddonTrustProvider();
    --g_addonTrustProviderPhase;
}

static RegisteredCallbackBoundary AddonTrustShutdownCallback()
{
    return reinterpret_cast<RegisteredCallbackBoundary>(AgeAddonTrustProviderSource);
}

static void RegisterAddonTrustShutdown()
{
    if (!g_addonTrustShutdownRegistered) {
        g_addonTrustShutdownRegistered = true;
        g_initializeCallbackRegistryBoundary.Register(AddonTrustShutdownCallback(), 0, 0, 0);
    }
}

// 20123fa9. Original caller remains in the unreconstructed shutdown prefix.
extern "C" void __cdecl ShutDownAddonTrustProviderSource()
{
    ReleaseAddonTrustProvider();
    RemoveMainCallbackListEntry(&g_initializeCallbackRegistryBoundary.data,
        AddonTrustShutdownCallback(), 0, 0, 0);
}

// 201232d0. The controller predicate can be queried twice.
static HWND SelectAddonTrustOwner()
{
    HWND owner = GetFsUiTrustOwnerBoundary();
    if (owner) return owner;
    if (((g_idleController && g_idleController->QueryActive()) || g_idleUnthrottled) &&
        g_idleController && g_idleController->QueryActive())
        return g_mainWindowHandle;
    return GetDesktopWindow();
}

static bool ConvertAddonTrustPath(const char* path, WCHAR (&widePath)[MAX_PATH])
{
    if (!path) return false;
    const size_t length = strnlen(path, MAX_PATH);
    if (!length || length == MAX_PATH) return false;
    ZeroMemory(widePath, sizeof(widePath));
    return MultiByteToWideChar(CP_ACP, 0, path, static_cast<int>(length), widePath,
        static_cast<int>(length)) != 0;
}

static const GUID g_addonVerifyAction =
    {0x00aac56b, 0xcd44, 0x11d0, {0x8c, 0xc2, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee}};

static void InitializeAddonTrustRequest(WINTRUST_DATA& request, WINTRUST_FILE_INFO& file,
    const WCHAR* path, DWORD uiChoice, DWORD stateAction)
{
    ZeroMemory(&file, sizeof(file));
    file.cbStruct = sizeof(file);
    file.pcwszFilePath = path;
    ZeroMemory(&request, sizeof(request));
    request.cbStruct = sizeof(request);
    request.dwUIChoice = uiChoice;
    request.dwUnionChoice = WTD_CHOICE_FILE;
    request.pFile = &file;
    request.dwStateAction = stateAction;
}

// 20123536. Plain verification leaves WinTrust state ownership with Windows.
static bool VerifyAddonPublisher(const char* path, bool applyPolicyFlags, bool interactive)
{
    AddonTrustProvider* provider = g_addonTrustProvider;
    WCHAR widePath[MAX_PATH];
    if (!provider || !provider->winTrust || !ConvertAddonTrustPath(path, widePath)) return false;

    WINTRUST_DATA request;
    WINTRUST_FILE_INFO file;
    InitializeAddonTrustRequest(request, file, widePath, interactive ? WTD_UI_ALL : WTD_UI_NONE,
        WTD_STATEACTION_IGNORE);
    DWORD oldPolicy = 0;
    if (applyPolicyFlags) {
        provider->getPolicy(&oldPolicy);
        provider->setPolicy(oldPolicy | 0x40000);
    }
    HWND owner = SelectAddonTrustOwner();
    GUID action = g_addonVerifyAction;
    if (interactive && g_idleController) g_idleController->EnterModalWindow();
    HRESULT result = provider->verify(owner, &action, &request);
    if (interactive && g_idleController) g_idleController->LeaveModalWindow();
    if (applyPolicyFlags) provider->setPolicy(oldPolicy);
    return SUCCEEDED(result);
}

static int ClassifyAddonSignerChain(AddonTrustProvider& provider, HANDLE state)
{
    CRYPT_PROVIDER_DATA* data = provider.providerData(state);
    if (!data) return 1;
    CRYPT_PROVIDER_SGNR* signer = provider.signer(data, 0, FALSE, 0);
    if (!signer) return 1;

    CERT_CHAIN_POLICY_PARA policy = {sizeof(policy)};
    CERT_CHAIN_POLICY_STATUS status = {sizeof(status)};
    if (!provider.verifyChain(CERT_CHAIN_POLICY_MICROSOFT_ROOT, signer->pChainContext, &policy, &status))
        return 1;
    if (!status.dwError) return 3;
    if (provider.verifyChain(CERT_CHAIN_POLICY_AUTHENTICODE, signer->pChainContext, &policy, &status) &&
        !status.dwError) return 4;
    return 1;
}

// 20123694. Only the successful VERIFY path reaches the paired CLOSE.
static int ClassifyAddonPublisher(const char* path)
{
    AddonTrustProvider* provider = g_addonTrustProvider;
    WCHAR widePath[MAX_PATH];
    if (!path || !provider || !EnsureAddonChainPolicy(*provider) ||
        !ConvertAddonTrustPath(path, widePath)) return 1;

    WINTRUST_DATA request;
    WINTRUST_FILE_INFO file;
    InitializeAddonTrustRequest(request, file, widePath, WTD_UI_NONE, WTD_STATEACTION_VERIFY);
    HWND owner = SelectAddonTrustOwner();
    GUID action = g_addonVerifyAction;
    HRESULT result = provider->verify(owner, &action, &request);
    if (result != S_OK) {
        if ((result >= TRUST_E_PROVIDER_UNKNOWN && result <= TRUST_E_SUBJECT_NOT_TRUSTED) ||
            result == TRUST_E_NOSIGNATURE) return 2;
        return 1;
    }
    int classification = ClassifyAddonSignerChain(*provider, request.hWVTStateData);
    request.dwStateAction = WTD_STATEACTION_CLOSE;
    provider->verify(owner, &action, &request);
    return classification;
}
