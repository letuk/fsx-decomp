#include <wincrypt.h>

extern "C" BYTE g_addonTrustSeed[16]; // 2020e2ec

// The protected region can resume the ordinary path or complete the request.
// This interface models the two continuations without copying the gateway ABI.
extern "C" bool RunProtectedAddonTrustKeyBoundary(char* key, DWORD keyCapacity,
    const char* resolvedPath, char* cachedKey, DWORD cacheCapacity, int* result);

static const char g_trustedAddonSection[] = "Trusted";
static char g_cachedAddonTrustKey[0x131];
static size_t g_cachedAddonTrustPathLength;

static bool FinishAddonHash(HANDLE file, HCRYPTHASH hash, BYTE (&digest)[20])
{
    BYTE buffer[2048];
    DWORD length = 0;
    while (ReadFile(file, buffer, sizeof(buffer), &length, NULL)) {
        if (!length) {
            DWORD digestLength = sizeof(digest);
            return CryptGetHashParam(hash, HP_HASHVAL, digest, &digestLength, 0) != FALSE &&
                digestLength == sizeof(digest);
        }
        if (!CryptHashData(hash, buffer, length, 0)) break;
    }
    return false;
}

static void AppendAddonTrustHash(const char* path)
{
    HANDLE file = INVALID_HANDLE_VALUE;
    HCRYPTHASH hash = 0;
    char suffix[42] = ".";
    if (g_addonHashProvider || CryptAcquireContextA(&g_addonHashProvider,
        NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
            FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        BYTE digest[20];
        if (file != INVALID_HANDLE_VALUE &&
            CryptCreateHash(g_addonHashProvider, CALG_SHA1, 0, 0, &hash) &&
            CryptHashData(hash, g_addonTrustSeed, sizeof(g_addonTrustSeed), 0) &&
            FinishAddonHash(file, hash, digest)) {
            static const char alphabet[] = "thequickbrownlazy";
            for (size_t i = 0; i < sizeof(digest); ++i) {
                suffix[1 + i * 2] = alphabet[digest[i] >> 4];
                suffix[2 + i * 2] = alphabet[digest[i] & 0xf];
            }
        }
    }
    DWORD error = GetLastError();
    if (hash) CryptDestroyHash(hash);
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (error == ERROR_SUCCESS)
        strcat_s(g_cachedAddonTrustKey, sizeof(g_cachedAddonTrustKey), suffix);
}

// 20123917. ECX/EDX are the optional key and normalized-path destinations.
extern "C" int __fastcall ResolveAddonTrustKeySource(char* key, char* resolvedPath,
    const char* path, DWORD pathCapacity, DWORD keyCapacity)
{
    char scratch[MAX_PATH];
    if (!resolvedPath) {
        resolvedPath = scratch;
        pathCapacity = sizeof(scratch);
    }
    unsigned int attributes;
    if (ResolvePath(resolvedPath, pathCapacity, path, 0) != 0 ||
        QueryPathAttributes(&attributes, resolvedPath, 0) != 0 ||
        attributes == INVALID_FILE_ATTRIBUTES) return 0;

    const size_t length = strnlen(resolvedPath, pathCapacity);
    if (length != g_cachedAddonTrustPathLength ||
        strncmp(resolvedPath, g_cachedAddonTrustKey, length) != 0) {
        g_cachedAddonTrustPathLength = length;
        strcpy_s(g_cachedAddonTrustKey, sizeof(g_cachedAddonTrustKey), resolvedPath);
        static const BYTE emptySeed[16] = {0};
        int result;
        if (memcmp(g_addonTrustSeed, emptySeed, sizeof(emptySeed)) == 0 &&
            RunProtectedAddonTrustKeyBoundary(key, keyCapacity, resolvedPath,
                g_cachedAddonTrustKey, sizeof(g_cachedAddonTrustKey), &result))
            return result;
        AppendAddonTrustHash(resolvedPath);
    }
    if (key) strcpy_s(key, keyCapacity, g_cachedAddonTrustKey);
    return 1;
}

// 20123ff6. Writes the numeric value zero after successful key resolution.
extern "C" void __stdcall ClearAddonTrustSource(const char* path)
{
    char key[0x131];
    if (ResolveAddonTrustKeySource(key, NULL, path, 0, sizeof(key)))
        WriteConfigurationInt(g_trustedAddonSection, key, 0);
}

static int PromptAddonPublisher(const char* resolvedPath)
{
    char* text = NULL;
    AllocateResourceString(0x1a, &text);
    std::string format(text ? text : "");
    void* resource = text;
    FreePrivateHeapSlot(&resource);
    char compact[52] = {0};
    const char* displayPath = PathCompactPathExA(compact, resolvedPath, sizeof(compact), 0) ?
        compact : resolvedPath;
    std::string message = FormatAddonTemplate(format.c_str(), compact, displayPath);
    return FSAlert(message.c_str(), 0xc0, AddonAlertDefault);
}

// 20123c41 / ordinal 305. A cached negative value or positive mode match
// normally returns before publisher verification. Bit 31 requests the provider path.
extern "C" int __stdcall CheckAddonTrustSource(int reset, int mode, const char* path, DWORD* flags)
{
    if (reset) {
        ResetAddonTrustEntriesSource(mode);
        return 1;
    }

    char resolvedPath[MAX_PATH], key[0x131];
    if (!ResolveAddonTrustKeySource(key, resolvedPath, path, sizeof(resolvedPath), sizeof(key)))
        return 0;
    int stored = 0;
    const bool read = ReadSelectedConfigurationInt(g_trustedAddonSection, key, &stored, NULL, 0) == 0;
    const int rememberedMode = static_cast<int>(static_cast<unsigned int>(mode) + 3);
    const bool accepted = read && (stored == mode || stored == rememberedMode);
    const bool decided = accepted || (read && stored < 0);
    if (decided && (!flags || (*flags & 0x80000000u) == 0)) return accepted;

    if (!EnsureAddonTrustProvider()) return 0;
    RegisterAddonTrustShutdown();
    g_addonTrustProviderPhase = 7;
    if (!VerifyAddonPublisher(resolvedPath, true, false)) {
        if (ClassifyAddonPublisher(resolvedPath) == 3) {
            if (flags) *flags |= 1;
        } else {
            if (decided) return accepted;
            if (!VerifyAddonPublisher(resolvedPath, false, true)) {
                WriteConfigurationInt(g_trustedAddonSection, key,
                    static_cast<int>(0u - static_cast<unsigned int>(mode)));
                return 0;
            }
            if (!VerifyAddonPublisher(resolvedPath, true, false) &&
                PromptAddonPublisher(resolvedPath) != 0x40) {
                WriteConfigurationInt(g_trustedAddonSection, key, rememberedMode);
                return 1;
            }
        }
    }
    WriteConfigurationInt(g_trustedAddonSection, key, mode);
    return 1;
}
