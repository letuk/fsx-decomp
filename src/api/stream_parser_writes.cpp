#include <string.h>

// 20130748. Re-resolve at selector zero and stop at the first empty slot.
extern "C" void __stdcall InvalidateStreamParser(const char* path)
{
    char resolved[260];
    if (path == NULL) {
        CopyResolvedPath(resolved, g_configurationFile, sizeof(resolved));
    } else if (ResolvePath(resolved, sizeof(resolved), path, 0) == 0) {
        ResolvePath(resolved, sizeof(resolved), resolved, 0);
    }
    // An unsuccessful first resolution can leave the original key unwritten.
    for (int slot = 0; slot < 5; ++slot) {
        StreamParserPrefixObserved44* parser = g_streamParserSlots[slot];
        if (parser == NULL) return;
        if (_mbsicmp(reinterpret_cast<const unsigned char*>(parser->path),
            reinterpret_cast<const unsigned char*>(resolved)) == 0) {
            ReleaseStreamParserInput(parser);
            HeapFree(g_privateHeap, 0, parser);
            if (g_lastStreamParser == parser) {
                g_lastStreamParser = NULL;
                g_streamParserSelection = -1;
                g_streamParserRequestPath[0] = '\0';
            }
            for (; slot < 4; ++slot) g_streamParserSlots[slot] = g_streamParserSlots[slot + 1];
            g_streamParserSlots[4] = NULL;
            return;
        }
    }
}

// 20131545. The retry preserves the original attribute word, including the
// bit-test on INVALID_FILE_ATTRIBUTES, and ignores flush/attribute results.
extern "C" int __stdcall WriteConfigurationProfile(const char* section, const char* key,
    const char* value, const char* path, int selector)
{
    char resolved[260];
    if (path == NULL) {
        CopyResolvedPath(resolved, g_configurationFile, sizeof(resolved));
    } else {
        if (ResolvePath(resolved, sizeof(resolved), path, selector) != 0) return -1;
        ResolvePath(resolved, sizeof(resolved), resolved, selector);
    }
    InvalidateStreamParser(resolved);
    BOOL result = WritePrivateProfileStringA(section, key, value, resolved);
    if (!result) {
        DWORD attributes = GetFileAttributesA(resolved);
        if ((attributes & FILE_ATTRIBUTE_READONLY) != 0) {
            WritePrivateProfileStringA(NULL, NULL, NULL, resolved);
            SetFileAttributesA(resolved, attributes & ~FILE_ATTRIBUTE_READONLY);
            WritePrivateProfileStringA(NULL, NULL, NULL, resolved);
            result = WritePrivateProfileStringA(section, key, value, resolved);
            WritePrivateProfileStringA(NULL, NULL, NULL, resolved);
            SetFileAttributesA(resolved, attributes | FILE_ATTRIBUTE_READONLY);
            WritePrivateProfileStringA(NULL, NULL, NULL, resolved);
        }
    }
    return result ? 0 : -1;
}

// 2013222d / 185. Flushes without attempting the write retry.
extern "C" int __stdcall FlushSelectedConfiguration(const char* path, int selector)
{
    char resolved[260];
    if (path == NULL) {
        CopyResolvedPath(resolved, g_configurationFile, sizeof(resolved));
    } else {
        int status = ResolvePath(resolved, sizeof(resolved), path, selector);
        if (status == -1) return -1;
        if (status == 0) ResolvePath(resolved, sizeof(resolved), resolved, selector);
    }
    InvalidateStreamParser(resolved);
    return WritePrivateProfileStringA(NULL, NULL, NULL, resolved) ? 0 : -1;
}

// 20131d24 / 60 and 201321fb / 58.
extern "C" int __stdcall DeleteSelectedConfigurationSection(
    const char* section, const char* path, int selector)
{
    if (selector == 0x27) return -1;
    return WriteConfigurationProfile(section, NULL, NULL, path, selector);
}

extern "C" int __stdcall WriteSelectedConfigurationString(const char* section,
    const char* key, const char* value, const char* path, int selector)
{
    if (selector == 0x27) return -1;
    return WriteConfigurationProfile(section, key, value, path, selector);
}

// 20131d4d / 50 and 20131fa8 / 54 format before checking the selector.
extern "C" int __stdcall WriteSelectedConfigurationInt(const char* section,
    const char* key, int value, const char* path, int selector)
{
    char text[1024];
    FormatBoundedText(text, sizeof(text), "%d", value);
    return WriteSelectedConfigurationString(section, key, text, path, selector);
}

extern "C" int __stdcall WriteSelectedConfigurationDouble(const char* section,
    const char* key, double value, const char* path, int selector)
{
    char text[1024];
    FormatBoundedText(text, sizeof(text), "%f", value);
    return WriteSelectedConfigurationString(section, key, text, path, selector);
}

// 201203f4 with the bounded scan used by the numeric-list writers.
static void AppendConfigurationListText(char* output, const char* text, DWORD capacity)
{
    char* end = static_cast<char*>(memchr(output, '\0', capacity));
    if (end != NULL)
        CopyPathSourceBoundary(text, end, capacity - static_cast<DWORD>(end - output));
}

template<class Number>
static int WriteSelectedConfigurationList(const char* section, const char* key,
    const Number* values, DWORD count, const char* path, int selector, const char* format)
{
    void* memory;
    AllocatePrivateHeapMemory(1, 1024, &memory, 0);
    char* text = static_cast<char*>(memory);
    *text = '\0';
    for (DWORD i = 0; i < count; ++i) {
        if (i != 0) AppendConfigurationListText(text, ",", 1024 - strlen(text));
        char element[1024];
        FormatBoundedText(element, sizeof(element), format, values[i]);
        AppendConfigurationListText(text, element, 1024 - strlen(text));
    }
    int status = WriteSelectedConfigurationString(section, key, text, path, selector);
    HeapFree(g_privateHeap, 0, text);
    return status;
}

// 20131dd9 / 52 and 20132039 / 56.
extern "C" int __stdcall WriteSelectedConfigurationIntList(const char* section,
    const char* key, const int* values, DWORD count, const char* path, int selector)
{
    return WriteSelectedConfigurationList(section, key, values, count, path, selector, "%d");
}

extern "C" int __stdcall WriteSelectedConfigurationDoubleList(const char* section,
    const char* key, const double* values, DWORD count, const char* path, int selector)
{
    return WriteSelectedConfigurationList(section, key, values, count, path, selector, "%f");
}

// Default configuration writers. The original bodies repeat the profile
// write and retry sequence with the default path.
extern "C" int __stdcall DeleteConfigurationSection(const char* section) // 20130a27 / 59
{
    return DeleteSelectedConfigurationSection(section, NULL, 0);
}

extern "C" int __stdcall WriteConfigurationString(
    const char* section, const char* key, const char* value) // 201313e6 / 48
{
    return WriteSelectedConfigurationString(section, key, value, NULL, 0);
}

extern "C" int __stdcall WriteConfigurationInt(
    const char* section, const char* key, int value) // 20130b6b / 40
{
    return WriteSelectedConfigurationInt(section, key, value, NULL, 0);
}

extern "C" int __stdcall WriteConfigurationWord(
    const char* section, const char* key, WORD value) // 20130cdf / 201
{
    return WriteConfigurationInt(section, key, value);
}

extern "C" int __stdcall WriteConfigurationByte(
    const char* section, const char* key, BYTE value) // 20130cfa / 203
{
    return WriteConfigurationInt(section, key, value);
}

extern "C" int __stdcall WriteConfigurationDouble(
    const char* section, const char* key, double value) // 20130fd9 / 44
{
    return WriteSelectedConfigurationDouble(section, key, value, NULL, 0);
}

extern "C" int __stdcall WriteConfigurationIntList(
    const char* section, const char* key, const int* values, DWORD count) // 20130d15 / 42
{
    return WriteSelectedConfigurationIntList(section, key, values, count, NULL, 0);
}

extern "C" int __stdcall WriteConfigurationDoubleList(
    const char* section, const char* key, const double* values, DWORD count) // 20131152 / 46
{
    return WriteSelectedConfigurationDoubleList(section, key, values, count, NULL, 0);
}
