#include "file_enumeration.h"
extern "C" unsigned int __stdcall NullablePathLength(const char*);
extern "C" char* __stdcall AppendResolvedPath(char*, const char*, unsigned int);
extern "C" char* __stdcall CopyResolvedPath(char*, const char*, unsigned int);
extern "C" int __stdcall LoadSplashString(unsigned int, char*, int);
extern "C" void __stdcall TrimTrailingSlashSourceBoundary(char*);
typedef int (WINAPI *LegacyFontOperation)(LPCSTR);
typedef int (WINAPI *PrivateFontOperation)(LPCSTR, DWORD, PVOID);
extern "C" void __stdcall ManageFontResources(int add)
{
    LegacyFontOperation legacy;
    const char* procedure;
    if (add != 0) {
        legacy = AddFontResourceA;
        procedure = "AddFontResourceExA";
    } else {
        legacy = RemoveFontResourceA;
        procedure = "RemoveFontResourceExA";
    }
    HMODULE gdi = GetModuleHandleA("GDI32");
    PrivateFontOperation privateOperation = reinterpret_cast<PrivateFontOperation>(GetProcAddress(gdi, procedure));
    FileEnumerationState* enumeration;
    if (OpenFileEnumeration(&enumeration, "fonts", NULL, -1) == 0) {
        FileEnumerationRecord entry;
        while (NextFileEnumeration(enumeration, &entry) == 0) {
            if (entry.suffixSelector != -2) {
                char combined[260] = {0};
                char baseResource[256] = {0};
                char nameResource[256] = {0};
                char path[260];
                const char* base = "fonts";
                const char* name = entry.name;
                if ((reinterpret_cast<ULONG_PTR>(base) & 0xffff0000u) == 0) {
                    LoadSplashString(static_cast<unsigned int>(reinterpret_cast<ULONG_PTR>(base) & 0xffffu), baseResource, 256);
                    base = baseResource;
                }
                if ((reinterpret_cast<ULONG_PTR>(name) & 0xffff0000u) == 0) {
                    LoadSplashString(static_cast<unsigned int>(reinterpret_cast<ULONG_PTR>(name) & 0xffffu), nameResource, 256);
                    name = nameResource;
                }
                const char* selected = name;
                if (name[0] == '\0' || (name[1] != ':' && (name[0] != '\\' || name[1] != '\\'))) {
                    if (NullablePathLength(base) != 0) {
                        if (NullablePathLength(combined) != 0)
                            AppendResolvedPath(combined, "\\", 260);
                        AppendResolvedPath(combined, base, 260);
                        TrimTrailingSlashSourceBoundary(combined);
                    }
                    if (NullablePathLength(name) != 0) {
                        if (name[0] != '\\' && NullablePathLength(combined) != 0)
                            AppendResolvedPath(combined, "\\", 260);
                        AppendResolvedPath(combined, name, 260);
                    }
                    selected = combined;
                }
                CopyResolvedPath(path, selected, 260);
                AppendResolvedPath(path, ".ttf", 260);
                if (privateOperation != NULL) privateOperation(path, 0x10, NULL);
                else legacy(path);
            }
        }
        CloseFileEnumeration(&enumeration);
    }
}
