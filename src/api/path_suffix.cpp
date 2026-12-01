#include <string.h>
// Source-level storage and ABI boundaries, not linked original data/targets.
extern "C" char g_builtinSuffixes[][8];
extern "C" int g_dynamicSuffixCount;
extern "C" const char** g_dynamicSuffixes;
extern "C" int __stdcall CopyPathSourceBoundary(const char*, char*, unsigned int);
extern "C" int __stdcall AppendPathSourceBoundary(char*, unsigned int, const char*);

// Original20134fc4: EAX selector, ECX input, stack output/RET4.
// This ordinary stdcall3 source model does not match that custom ABI.
extern "C" int __stdcall SelectSuffixSourceBoundary(int selector,
                                                        const char* input,
                                                        char* output)
{
    const char* suffix = "";
    if (selector != -2) {
        if (selector < 70)
            suffix = g_builtinSuffixes[selector];
        else if (selector < g_dynamicSuffixCount + 70)
            suffix = g_dynamicSuffixes[selector - 70];
    }
    unsigned int inputLength = static_cast<unsigned int>(strlen(input));
    unsigned int suffixLength = static_cast<unsigned int>(strlen(suffix));
    if (inputLength > suffixLength &&
        _stricmp(input + inputLength - suffixLength, suffix) == 0)
        suffixLength = 0;
    if (CopyPathSourceBoundary(input, output, 260) < 0)
        return -1;
    if (suffixLength != 0 && AppendPathSourceBoundary(output, 260, suffix) < 0)
        return -1;
    return 0;
}
