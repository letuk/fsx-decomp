#include <windows.h>
#include <shlwapi.h>
// Source-level boundaries only. Original selector/copy helpers use custom
// register storage; these standard stack interfaces are NOT ABI-equivalent.
extern "C" int __stdcall SelectSuffixSourceBoundary(int, const char*, char*);
extern "C" int __stdcall CopyPathSourceBoundary(const char*, char*, unsigned int);
extern "C" char* __stdcall CopyResolvedPath(char*, const char*, unsigned int);
extern "C" char g_resolverBasePath[];

extern "C" int __stdcall ResolvePath(char* output, unsigned int capacity,
                                         const char* input, int selector)
{
    char combined[260];
    char selected[260];
    char canonical[260];
    if (selector != 0) {
        if (SelectSuffixSourceBoundary(selector, input, selected) != 0)
            return -1;
        input = selected;
    } else if (input == NULL)
        return -1;
    if (PathIsRelativeA(input)) {
        CopyPathSourceBoundary(g_resolverBasePath, canonical, 260);
        if (PathCombineA(combined, canonical, input) == NULL)
            return -1;
        input = combined;
    }
    if (capacity < 260 || !PathCanonicalizeA(canonical, input))
        return -1;
    CopyResolvedPath(output, canonical, capacity);
    return 0;
}
