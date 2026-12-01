#include <windows.h>
#include <string.h>
extern "C" HMODULE g_languageModule;
extern "C" char g_configurationFile[];
extern "C" char g_defaultLanguageDll[];
extern "C" char g_resolverBasePath[];
extern "C" char g_sharedLanguagePath[];
extern "C" char g_initializationErrorText[];
extern "C" char* __stdcall CopyResolvedPath(char*, const char*, unsigned int);
extern "C" int __stdcall LoadSplashString(unsigned int, char*, int);
// Original200fb1ab uses EAX capacity/EDI output plus stack varargs.
extern "C" void __cdecl FormatLanguageErrorSourceBoundary(char*, unsigned int, const char*, ...);
// Normal business-flow model of2013e64f. Original integrity gateways and their
// failure paths remain outside this source-only boundary; no full-body claim.
extern "C" BOOL __cdecl LoadLanguageModuleSourceBoundary()
{
    char configuredPath[260];
    char errorText[256];
    const char* loadPath = g_sharedLanguagePath;
    if (g_languageModule != NULL)
        FreeLibrary(g_languageModule);
    if (strlen(g_configurationFile) != 0) {
        GetPrivateProfileStringA("LANGUAGE", "DLL", g_defaultLanguageDll,
                                 configuredPath, 260, g_configurationFile);
        if (configuredPath[0] != '\0' &&
            (configuredPath[1] == ':' || (configuredPath[0] == '\\' && configuredPath[1] == '\\'))) {
            loadPath = configuredPath;
        } else {
            CopyResolvedPath(g_sharedLanguagePath, g_resolverBasePath, 260);
            unsigned int length = static_cast<unsigned int>(strlen(g_sharedLanguagePath));
            if (length < 260)
                CopyResolvedPath(g_sharedLanguagePath + length, configuredPath, 260 - length);
        }
    } else {
        loadPath = g_defaultLanguageDll;
    }
    g_languageModule = LoadLibraryA(loadPath);
    if (g_languageModule == NULL) {
        DWORD error = GetLastError();
        FormatLanguageErrorSourceBoundary(errorText, 256,
            "Couldn't Load Language Resource DLL\nError File: %s\nError Code: 0x%X (%d)\nProgram is aborting!",
            g_sharedLanguagePath, error, error);
        MessageBoxA(NULL, errorText, "ERROR", 0x10);
        return FALSE;
    }
    LoadSplashString(3, g_initializationErrorText, 256);
    return TRUE;
}
