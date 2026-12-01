#include <ctype.h>
#include <mbstring.h>
#include <new>
#include <string.h>

// 20143ebb. Skip from the delimiter to the next line, coalescing CR and LF.
static char* SkipStreamParserLine(char* cursor)
{
    cursor = CharNextA(cursor);
    while (*cursor != '\0' && *cursor != '\r' && *cursor != '\n')
        cursor = CharNextA(cursor);
    while (*cursor == '\r' || *cursor == '\n') cursor = CharNextA(cursor);
    return cursor;
}

// 20143eff. Windows character stepping preserves the original DBCS traversal.
static char* TrimStreamParserTokenEnd(char* start, char* end)
{
    char* last = CharPrevA(start, end);
    while (*last != '\0' && isspace(static_cast<unsigned char>(*last)))
        last = CharPrevA(start, last);
    return CharNextA(last);
}

// 20143aeb. Both output pointers refer into the mutable input buffer.
extern "C" char* __stdcall SplitStreamParserLine(char* cursor, char** key, char** value)
{
    *key = NULL;
    *value = NULL;
    char* token = NULL;
    bool quoted = false;
    while (*cursor != '\0') {
        if (*cursor == '"') quoted = !quoted;
        const bool newline = *cursor == '\r' || *cursor == '\n';
        const bool comment = !quoted && (*cursor == ';' ||
            (*cursor == '/' && *CharNextA(cursor) == '/'));
        if (newline || comment) {
            char* next = newline ? cursor : SkipStreamParserLine(cursor);
            if (newline) {
                do { next = CharNextA(next); } while (*next == '\r' || *next == '\n');
            }
            *(token == NULL ? cursor : TrimStreamParserTokenEnd(token, cursor)) = '\0';
            cursor = next;
            break;
        }
        if (token == NULL) {
            if (!isspace(static_cast<unsigned char>(*cursor))) {
                token = cursor;
                if (*key == NULL) *key = cursor;
                else *value = cursor;
            }
        } else if (*cursor == '=') {
            if (*key == NULL || *value != NULL) {
                *key = NULL;
                *value = NULL;
                return SkipStreamParserLine(cursor);
            }
            char* next = CharNextA(cursor);
            *TrimStreamParserTokenEnd(token, cursor) = '\0';
            token = NULL;
            cursor = next;
            continue;
        }
        cursor = CharNextA(cursor);
    }
    if (*value != NULL && **value == '"') {
        *value = CharNextA(*value);
        char* last = CharPrevA(*value, *value + strlen(*value));
        if (*last == '"') *last = '\0';
    }
    return cursor;
}

static void* StreamParserSortedRecord(const StreamParserIndex& index, int rank)
{
    DWORD offset = static_cast<DWORD*>(index.order)[rank] * index.stride;
    return static_cast<BYTE*>(index.records) + (static_cast<LONG>(offset) < 0 ? 0 : offset);
}

// 20143dcc. A miss returns the complement of the insertion rank.
extern "C" int __stdcall FindStreamParserName(const StreamParserIndex* index, const char* name)
{
    int low = 0;
    int high = static_cast<int>(index->count);
    while (low < high) {
        int rank = (low + high) / 2;
        const char* existing = *static_cast<const char**>(StreamParserSortedRecord(*index, rank));
        int order = _mbsicmp(reinterpret_cast<const unsigned char*>(name),
            reinterpret_cast<const unsigned char*>(existing));
        if (order == 0) return rank;
        if (order < 0) high = rank;
        else low = rank + 1;
    }
    return ~low;
}

// 20143e41. Only the sorted index shifts. Records are appended in input order.
extern "C" void* __stdcall InsertStreamParserName(
    StreamParserIndex* index, DWORD rank, const char* name)
{
    if (index->capacity <= index->count) {
        index->capacity += 50;
        ReallocatePrivateHeapMemoryBoundary(1, index->capacity * sizeof(DWORD), &index->order);
        ReallocatePrivateHeapMemoryBoundary(1, index->capacity * index->stride, &index->records);
    }
    DWORD* slot = static_cast<DWORD*>(index->order) + rank;
    if (rank < index->count)
        memmove(slot + 1, slot, (index->count - rank) * sizeof(*slot));
    *slot = index->count;
    void* record = static_cast<BYTE*>(index->records) + index->count * index->stride;
    ++index->count;
    *static_cast<const char**>(record) = name;
    return record;
}

// 20143c7a. A duplicate selects the existing section and disables its following entries.
extern "C" int __stdcall BeginStreamParserSection(
    StreamParserPrefixObserved44* parser, char* header)
{
    if (header == NULL) return 0;
    size_t length = strlen(header);
    if (length < 3 || header[length - 1] != ']') return 0;
    header[length - 1] = '\0';
    const char* name = CharNextA(header);
    int rank = FindStreamParserName(&parser->sections, name);
    if (rank >= 0) {
        parser->currentSection = static_cast<StreamParserSectionObserved24*>(
            StreamParserSortedRecord(parser->sections, rank));
        return 0;
    }
    parser->currentSection = static_cast<StreamParserSectionObserved24*>(
        InsertStreamParserName(&parser->sections, ~rank, name));
    StreamParserIndex& keys = parser->currentSection->keys;
    keys.count = keys.capacity = 0;
    keys.stride = 8;
    keys.order = keys.records = NULL;
    return 1;
}

// 20143d21. The first occurrence of a key wins, even for a null value.
extern "C" int __stdcall AddStreamParserValue(
    StreamParserPrefixObserved44* parser, const char* key, const char* value)
{
    if (parser->currentSection == NULL) return 0;
    StreamParserIndex& keys = parser->currentSection->keys;
    int rank = FindStreamParserName(&keys, key);
    if (rank >= 0) return 0;
    const char** record = static_cast<const char**>(InsertStreamParserName(&keys, ~rank, key));
    record[1] = value;
    return 1;
}

// 20143891. Line count follows tokenizer iterations, which can coalesce CR/LF.
extern "C" int __stdcall LoadStreamParser(StreamParserPrefixObserved44* parser)
{
    if (ReadStreamParserInput(parser) == 0) return 0;
    char* cursor = parser->contents;
    char* end = cursor + parser->bytesRead;
    parser->lineCount = 0;
    int acceptValues = 1;
    while (cursor < end && *cursor != '\0') {
        char* key;
        char* value;
        cursor = SplitStreamParserLine(cursor, &key, &value);
        if (key != NULL) {
            if (*key == '[') acceptValues = BeginStreamParserSection(parser, key);
            else if (acceptValues != 0) AddStreamParserValue(parser, key, value);
        }
        ++parser->lineCount;
    }
    return 1;
}

extern "C" char g_configurationFile[];
extern "C" char* __stdcall CopyResolvedPath(char*, const char*, unsigned int);
extern "C" char* __stdcall DuplicateHeapString(const char*);
extern int g_factoryZeroInitializeBoundary;

struct StreamParserStorage { void* memory; };
inline void* operator new(size_t, StreamParserStorage storage) { return storage.memory; }
inline void operator delete(void* memory, StreamParserStorage)
{
    if (memory != NULL) HeapFree(g_privateHeap, 0, memory);
}
struct ConstructedStreamParser : StreamParserPrefixObserved44 {
    explicit ConstructedStreamParser(const char* resolved) {
        static_cast<StreamParserPrefixObserved44&>(*this) = StreamParserPrefixObserved44();
        sections.stride = sizeof(StreamParserSectionObserved24);
        path = DuplicateHeapString(resolved);
        LoadStreamParser(this);
    }
};
C_ASSERT(sizeof(ConstructedStreamParser) == 0x2c);

// 20130410. Original path in ECX, selector on the stack.
extern "C" StreamParserPrefixObserved44* __stdcall AcquireStreamParser(
    const char* path, int selector)
{
    const char* request = path == NULL ? "" : path;
    if (selector == g_streamParserSelection && g_lastStreamParser != NULL &&
        strcmp(request, g_streamParserRequestPath) == 0)
        return g_lastStreamParser;

    char resolved[260];
    if (path == NULL) {
        CopyResolvedPath(resolved, g_configurationFile, sizeof(resolved));
    } else if (ResolvePath(resolved, sizeof(resolved), path, selector) == 0) {
        ResolvePath(resolved, sizeof(resolved), resolved, selector);
    }
    // First resolution failure can leave the buffer unwritten in the original.
    int slot = 0;
    for (; slot < 5; ++slot) {
        StreamParserPrefixObserved44* candidate = g_streamParserSlots[slot];
        if (candidate == NULL || _mbsicmp(reinterpret_cast<const unsigned char*>(candidate->path),
            reinterpret_cast<const unsigned char*>(resolved)) == 0) break;
    }
    bool hit = slot < 5 && g_streamParserSlots[slot] != NULL;
    if (slot == 5) slot = 4;
    StreamParserPrefixObserved44* parser = g_streamParserSlots[slot];
    if (!hit && parser != NULL) {
        ReleaseStreamParserInput(parser);
        HeapFree(g_privateHeap, 0, parser);
    }
    for (; slot > 0; --slot) g_streamParserSlots[slot] = g_streamParserSlots[slot - 1];
    if (!hit) {
        WritePrivateProfileStringA(NULL, NULL, NULL, resolved);
        StreamParserStorage storage;
        AllocatePrivateHeapMemory(1, sizeof(ConstructedStreamParser), &storage.memory,
            g_factoryZeroInitializeBoundary);
        parser = storage.memory == NULL ? NULL : new (storage) ConstructedStreamParser(resolved);
    }
    g_streamParserSlots[0] = parser;
    if (parser != NULL) {
        CopyPathSourceBoundary(request, g_streamParserRequestPath,
            sizeof(g_streamParserRequestPath));
        g_streamParserSelection = selector;
        g_lastStreamParser = parser;
    }
    return parser;
}

// 20143d6d. Failed lookup leaves the current section in place.
extern "C" int __stdcall SelectStreamParserSection(
    StreamParserPrefixObserved44* parser, const char* name)
{
    if (parser->currentSection != NULL &&
        _mbsicmp(reinterpret_cast<const unsigned char*>(name),
            reinterpret_cast<const unsigned char*>(parser->currentSection->name)) == 0) return 1;
    int rank = FindStreamParserName(&parser->sections, name);
    if (rank < 0) return 0;
    parser->currentSection = static_cast<StreamParserSectionObserved24*>(
        StreamParserSortedRecord(parser->sections, rank));
    return 1;
}

// 2014369a. Missing section/key leaves output untouched. A null value clears it.
extern "C" DWORD __stdcall ReadStreamParserValue(StreamParserPrefixObserved44* parser,
    const char* section, const char* key, char* output, DWORD capacity)
{
    if (SelectStreamParserSection(parser, section) == 0) return 0;
    const StreamParserIndex& keys = parser->currentSection->keys;
    int rank = FindStreamParserName(&keys, key);
    if (rank < 0) return 0;
    const char* value = static_cast<const char**>(StreamParserSortedRecord(keys, rank))[1];
    if (value == NULL) {
        *output = '\0';
        return 0;
    }
    DWORD length = static_cast<DWORD>(strlen(value));
    CopyResolvedPath(output, value, capacity);
    return length < capacity ? length : capacity;
}

// 2013086a and 20130889, default configuration section/key existence exports.
extern "C" int __stdcall HasConfigurationSection(const char* section)
{
    return SelectStreamParserSection(AcquireStreamParser(NULL, 0), section);
}

extern "C" int __stdcall HasConfigurationKey(const char* section, const char* key)
{
    StreamParserPrefixObserved44* parser = AcquireStreamParser(NULL, 0);
    if (SelectStreamParserSection(parser, section) == 0) return 0;
    return FindStreamParserName(&parser->currentSection->keys, key) >= 0;
}
