#include <windows.h>
extern "C" char g_resolverBasePath[];
extern "C" int __stdcall CopyPathSourceBoundary(const char*, char*, unsigned int);
extern "C" char* __stdcall CopyResolvedPath(char*, const char*, unsigned int);
extern "C" char* __stdcall AppendResolvedPath(char*, const char*, unsigned int);
extern "C" unsigned int __stdcall NullablePathLength(const char*);
// Original trim helper20135114 takes its buffer in EAX, not on the stack.
extern "C" void __stdcall TrimTrailingSlashSourceBoundary(char*);
extern "C" int __stdcall LoadSplashString(unsigned int, char*, int);
extern "C" HGDIOBJ __cdecl CreateStartupImage()
{
    char imagePath[260];
    char combined[260] = {0};
    char resourceName[256] = {0};
    const char* resource = "uires\\dlgsplash.bmp";
    CopyPathSourceBoundary(g_resolverBasePath, imagePath, 260);
    if ((reinterpret_cast<ULONG_PTR>(resource) & 0xffff0000u) == 0) {
        LoadSplashString(static_cast<unsigned int>(reinterpret_cast<ULONG_PTR>(resource) & 0xffffu), resourceName, 256);
        resource = resourceName;
    }
    if (resource[1] == ':' || (resource[0] == '\\' && resource[1] == '\\')) {
        CopyResolvedPath(imagePath, resource, 260);
    } else {
        if (NullablePathLength(imagePath) != 0) {
            AppendResolvedPath(combined, imagePath, 260);
            if (NullablePathLength(combined) == 1)
                AppendResolvedPath(combined, ":", 260);
            TrimTrailingSlashSourceBoundary(combined);
        }
        if (NullablePathLength(resource) != 0) {
            if (resource[0] != '\\' && NullablePathLength(combined) != 0)
                AppendResolvedPath(combined, "\\", 260);
            AppendResolvedPath(combined, resource, 260);
        }
        CopyResolvedPath(imagePath, combined, 260);
    }
    return LoadImageA(NULL, imagePath, IMAGE_BITMAP, 0, 0, 0x2010);
}
