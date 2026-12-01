#include "alternate_enumeration.h"
#include "cab_stream.h"
#include "heap_boundary.h"

extern "C" int __stdcall ResolvePath(char*, unsigned int, const char*, int);
extern "C" int __stdcall ReadFileStreamSizeLow(CabStreamSource*, DWORD*);
extern "C" int __stdcall OpenSelectedFileStream(CabStreamSource**, const char*, int, int);
extern "C" CabStreamSource* __stdcall ExtractCabEntryToStream(
    AlternateEnumerationOwner*, const char*, CabStreamSource*);

// 20132cbf, export 73. Failed resolution leaves the output alone.
extern "C" int __stdcall CreateSelectedFileStream(
    CabStreamSource** output, const char* path, int selector)
{
    char resolved[260];
    if (ResolvePath(resolved, sizeof(resolved), path, selector) != 0) return -1;
    *output = OpenCabFileStreamSource(resolved, GENERIC_READ | GENERIC_WRITE,
        0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    return *output == NULL ? -1 : 0;
}

// 2014501e. The original destination is in ESI.
extern "C" int __stdcall ExtractResolvedCabFile(const char* path, CabStreamSource* destination)
{
    char relativePath[260];
    AlternateEnumerationOwner* owner = ResolveAlternateEnumerationOwner(path, relativePath);
    if (owner == NULL) return 0;
    return ExtractCabEntryToStream(owner, relativePath, destination) == destination;
}

// 201349f0, export 72. Creates the destination before resolving the source.
extern "C" int __stdcall CopySelectedFile(const char* destinationPath, int destinationSelector,
    const char* sourcePath, int sourceSelector)
{
    CabStreamSource* destination = NULL;
    CabStreamSource* source = NULL;
    char resolved[260];
    int status = -1;
    if (CreateSelectedFileStream(&destination, destinationPath, destinationSelector) == 0 &&
        ResolvePath(resolved, sizeof(resolved), sourcePath, sourceSelector) == 0) {
        if (GetFileAttributesA(resolved) == INVALID_FILE_ATTRIBUTES) {
            if (ExtractResolvedCabFile(resolved, destination) != 0) status = 0;
        } else if (OpenSelectedFileStream(&source, sourcePath, sourceSelector, 2) == 0) {
            DWORD sizeLow = 0;
            ReadFileStreamSizeLow(source, &sizeLow);
            status = source->vtable->copyTo(source, destination, sizeLow, 0, NULL, NULL);
        }
    }
    if (destination != NULL) destination->vtable->release(destination);
    if (source != NULL) source->vtable->release(source);
    return status;
}

struct StreamParserIndex {
    DWORD count, capacity, stride;
    void* order;
    void* records;
};
struct StreamParserSectionObserved24 {
    const char* name;
    StreamParserIndex keys;
};
struct StreamParserPrefixObserved44 {
    char* path;
    char* contents;
    DWORD unknown08;
    DWORD bytesRead;
    DWORD lineCount;
    StreamParserSectionObserved24* currentSection;
    StreamParserIndex sections;
};
C_ASSERT(sizeof(StreamParserSectionObserved24) == 0x18);
C_ASSERT(sizeof(StreamParserPrefixObserved44) == 0x2c);
C_ASSERT(offsetof(StreamParserPrefixObserved44, sections) == 0x18);
C_ASSERT(offsetof(StreamParserIndex, records) == 0x10);

// 2014391b. The original parser pointer is in ESI.
extern "C" int __stdcall ReadStreamParserInput(StreamParserPrefixObserved44* parser)
{
    char path[260];
    if (ResolvePath(path, sizeof(path), parser->path, 0) != 0) return 0;
    CabStreamSource* stream = OpenCabFileStreamSource(path, GENERIC_READ,
        FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (stream == NULL) {
        stream = OpenCabEntryStream(path);
        if (stream == NULL) return 0;
    } else {
        CabStreamSource* wrapped = WrapCabStreamSource(0xffffffff, 0, 0, 0x1000, stream, 0);
        if (wrapped != NULL) {
            ReleaseCabStream(stream);
            stream = wrapped;
        }
    }
    DWORD size;
    ReadFileStreamSizeLow(stream, &size);
    if (size == 0) {
        stream->vtable->release(stream);
        return 0;
    }
    void* contents;
    AllocatePrivateHeapMemory(1, size + 1, &contents, 0);
    parser->contents = static_cast<char*>(contents);
    int status = stream->vtable->read(stream, parser->contents, size, &parser->bytesRead);
    stream->vtable->release(stream);
    if (status != 0) return 0; // Contents stay on the parser for teardown.
    parser->contents[parser->bytesRead] = '\0';
    return 1;
}

template<class T>
static void FreeStreamParserAllocation(T*& allocation)
{
    if (allocation != NULL) {
        HeapFree(g_privateHeap, 0, allocation);
        allocation = NULL;
    }
}

// 201435c1. The original parser pointer is in EDI.
extern "C" void __stdcall ReleaseStreamParserInput(StreamParserPrefixObserved44* parser)
{
    StreamParserSectionObserved24* sections =
        static_cast<StreamParserSectionObserved24*>(parser->sections.records);
    for (DWORD i = 0; i < parser->sections.count; ++i) {
        FreeStreamParserAllocation(sections[i].keys.order);
        FreeStreamParserAllocation(sections[i].keys.records);
    }
    FreeStreamParserAllocation(parser->sections.order);
    FreeStreamParserAllocation(parser->sections.records);
    FreeStreamParserAllocation(parser->path);
    FreeStreamParserAllocation(parser->contents);
}

static StreamParserPrefixObserved44* g_streamParserSlots[5]; // 2020deec
static StreamParserPrefixObserved44* g_lastStreamParser; // 2020e004
static int g_streamParserSelection = -1; // 201f755c
static char g_streamParserRequestPath[260]; // 2020df00

// 201306ee.
extern "C" void __cdecl ClearStreamParserSlots()
{
    for (int i = 0; i < 5; ++i) {
        StreamParserPrefixObserved44* parser = g_streamParserSlots[i];
        if (parser != NULL) {
            ReleaseStreamParserInput(parser);
            HeapFree(g_privateHeap, 0, parser);
            g_streamParserSlots[i] = NULL;
        }
    }
    g_lastStreamParser = NULL;
    g_streamParserSelection = -1;
    g_streamParserRequestPath[0] = '\0';
}
