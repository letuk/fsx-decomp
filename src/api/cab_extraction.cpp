#include "alternate_enumeration.h"
#include "cab_stream.h"
#include <fdi.h>
#include <string.h>

extern HFDI g_fdiContextBoundary; // 2020d8dc
extern AlternateEnumerationOwner* g_alternateOwnerHead; // 2020d8e8
extern CRITICAL_SECTION g_alternateOwnerLock; // 2020e29c
extern "C" int __stdcall ResolvePath(char*, unsigned int, const char*, int);
extern "C" void __stdcall DestroyCabOwnerSourceBoundary(AlternateEnumerationOwner*);

// 201444c7. The FDI context word is left as stored after destruction.
extern "C" void __cdecl DrainCabOwnersAndDestroyFdi()
{
    while (g_alternateOwnerHead != NULL) {
        AlternateEnumerationOwner* owner = g_alternateOwnerHead;
        DestroyCabOwnerSourceBoundary(owner);
        HeapFree(g_privateHeap, 0, owner);
    }
    FDIDestroy(g_fdiContextBoundary);
}

static DWORD g_cabFdiOpenCount; // 2020d8e0
static AlternateEnumerationOwner* g_activeCabFdiOwner; // 2020d8e4

struct CabExtraction {
    AlternateEnumerationOwner* owner;
    const char* relativePath;
    CabStreamSource* output;
    int completed;
};
C_ASSERT(sizeof(CabExtraction) == 16);
C_ASSERT(offsetof(FDINOTIFICATION, pv) == 0x10);

// 201445fe. FDI opens the image prefix first and the archive backing stream later.
FNOPEN(FdiOpenBoundary)
{
    AlternateEnumerationOwner* owner = g_activeCabFdiOwner;
    if (owner == NULL || owner->image == NULL) return -1;

    const CabHeaderObserved36* image = static_cast<const CabHeaderObserved36*>(owner->image);
    const BYTE* bytes = reinterpret_cast<const BYTE*>(image);
    const BYTE* folder = bytes + 0x24;
    if (image->flags == 4) {
        WORD reserveLength;
        memcpy(&reserveLength, folder, sizeof(reserveLength));
        folder += 4 + reserveLength;
    }
    DWORD prefixSize;
    memcpy(&prefixSize, folder, sizeof(prefixSize));
    DWORD data = reinterpret_cast<DWORD>(image);

    CabStreamSource* result;
    if (g_cabFdiOpenCount == 0) {
        result = WrapCabStreamSource(image->cabinetSize, 0, data, prefixSize, NULL, 0);
    } else {
        char resolved[260];
        if (ResolvePath(resolved, sizeof(resolved), owner->path, 0x34) != 0) return -1;
        CabStreamSource* stream = OpenCabFileStreamSource(
            resolved, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (stream == NULL) return -1;
        CabStreamSource* wrapped = WrapCabStreamSource(0xffffffff, 0, 0, 0x1000, stream, 0);
        if (wrapped != NULL) {
            ReleaseCabStream(stream);
            stream = wrapped;
        }
        image = static_cast<const CabHeaderObserved36*>(g_activeCabFdiOwner->image);
        result = WrapCabStreamSource(image->cabinetSize, 0x20000000, data, prefixSize, stream, 0);
        stream->vtable->release(stream);
    }
    ++g_cabFdiOpenCount;
    return reinterpret_cast<INT_PTR>(result);
}

// 201447d8. Close-file notification rewinds and marks completion.
static INT_PTR DIAMONDAPI NotifyCabExtraction(FDINOTIFICATIONTYPE type, PFDINOTIFICATION info)
{
    CabExtraction* state = static_cast<CabExtraction*>(info->pv);
    if (type == fdintCOPY_FILE) {
        if (state->output == NULL)
            state->output = WrapCabStreamSource(info->cb, 0, 0, 0, NULL, 0);
        return reinterpret_cast<INT_PTR>(state->output);
    }
    if (type == fdintCLOSE_FILE_INFO) {
        CabStreamSource* output = state->output;
        output->vtable->seek(output, 0, 0, 0, NULL);
        state->completed = 1;
    }
    return 0;
}

// 20144924. Original ESI owner, EAX entry, one stack argument.
static BOOL DispatchCabExtraction(AlternateEnumerationOwner* owner,
    AlternateEnumerationEntry* entry, CabExtraction* state)
{
    static char cabinetName[] = "X";
    static char cabinetPath[] = "";
    EnterCriticalSection(&g_alternateOwnerLock);
    CabHeaderObserved36* image = static_cast<CabHeaderObserved36*>(owner->image);
    BYTE* bytes = reinterpret_cast<BYTE*>(image);
    image->entryOffset = static_cast<DWORD>(reinterpret_cast<BYTE*>(entry) - bytes);
    g_activeCabFdiOwner = owner;
    g_cabFdiOpenCount = 0;
    image->entryCount = 1;
    BOOL result = FDICopy(g_fdiContextBoundary, cabinetName, cabinetPath, 0,
        NotifyCabExtraction, NULL, state);
    image = static_cast<CabHeaderObserved36*>(owner->image);
    bytes = reinterpret_cast<BYTE*>(image);
    image->entryOffset = static_cast<DWORD>(reinterpret_cast<BYTE*>(owner->firstEntry) - bytes);
    image->entryCount = static_cast<WORD>(owner->entryCount);
    g_activeCabFdiOwner = NULL;
    LeaveCriticalSection(&g_alternateOwnerLock);
    return result;
}

// 20144b0e. Original EAX owner and two stack arguments.
extern "C" CabStreamSource* __stdcall ExtractCabEntryToStream(
    AlternateEnumerationOwner* owner, const char* relativePath, CabStreamSource* output)
{
    if (owner->entryCount == 0) return NULL;
    DWORD attributes;
    AlternateEnumerationEntry* entry = FindCabOwnerEntrySource(owner, relativePath, &attributes);
    if (entry == NULL || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return NULL;

    CabExtraction state = { owner, relativePath, output, 0 };
    if (output != NULL) output->vtable->addReference(output);
    DispatchCabExtraction(owner, entry, &state);
    if (output != NULL && state.completed != 0) output->vtable->release(output);
    return state.completed != 0 ? state.output : NULL;
}

// 20144f5f. Returns the stream only after the close-file notification.
extern "C" CabStreamSource* __stdcall OpenCabEntryStream(const char* path)
{
    char relativePath[260];
    AlternateEnumerationOwner* owner = ResolveAlternateEnumerationOwner(path, relativePath);
    if (owner == NULL || owner->entryCount == 0) return NULL;
    DWORD attributes;
    AlternateEnumerationEntry* entry = FindCabOwnerEntrySource(owner, relativePath, &attributes);
    if (entry == NULL || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return NULL;

    CabExtraction state = { owner, relativePath, NULL, 0 };
    DispatchCabExtraction(owner, entry, &state);
    return state.completed != 0 ? state.output : NULL;
}
