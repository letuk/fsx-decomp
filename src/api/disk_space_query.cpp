#include <windows.h>
#include <string.h>
extern "C" int __stdcall CopyPathSourceBoundary(const char*, char*, unsigned int);
extern "C" int __stdcall ResolvePath(char*, unsigned int, const char*, int);
extern "C" char* __stdcall CopyResolvedPath(char*, const char*, unsigned int);
extern "C" int __stdcall SplitVolumePath(const char*, char*, unsigned int,
    char*, unsigned int, char*, unsigned int, unsigned int*);
extern "C" char g_resolverBasePath[];
extern "C" BOOL (WINAPI *g_diskSpaceQuery)(LPCSTR, PULARGE_INTEGER,
    PULARGE_INTEGER, PULARGE_INTEGER);
extern "C" int __stdcall QueryVolumeSpace(const char* path,
    PULARGE_INTEGER totalOutput, PULARGE_INTEGER availableOutput)
{
    char resolved[260];
    char root[260];
    ULARGE_INTEGER available, total;
    if (path == NULL)
        CopyPathSourceBoundary(g_resolverBasePath, resolved, 260);
    else
        ResolvePath(resolved, 260, path, 0);
    SplitVolumePath(resolved, root, 256, NULL, 0, NULL, 0, NULL);
    unsigned int length = static_cast<unsigned int>(strlen(root));
    if (length < 256)
        CopyResolvedPath(root + length, "\\", 256 - length);
    if (totalOutput != NULL) {
        totalOutput->HighPart = 0;
        totalOutput->LowPart = 0;
    }
    if (availableOutput != NULL) {
        availableOutput->HighPart = 0;
        availableOutput->LowPart = 0;
    }
    if (!g_diskSpaceQuery(root, &available, &total, NULL))
        return -1;
    if (totalOutput != NULL) *totalOutput = total;
    if (availableOutput != NULL) *availableOutput = available;
    return 0;
}
