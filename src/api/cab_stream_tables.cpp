#include "cab_stream_records.h"
#include "heap_boundary.h"
#include <string.h>

extern "C" void __stdcall ReturnCabFileStreamRecord(CabFileStreamObserved276*);
extern "C" void __stdcall ReturnCabWrapperRecord(CabWrappedStreamObserved48*);
extern "C" CabWrappedStreamObserved48* __stdcall DestroyCabWrappedStreamSource(CabWrappedStreamObserved48*);

static const GUID CabSpecialStreamId = {0x64e3910f,0x513f,0x45e5,{0xb7,0x34,0x87,0x76,0xac,0x78,0xe3,0xfa}};
static const GUID CabStreamIds[] = {
    {0x0000000c,0,0,{0xc0,0,0,0,0,0,0,0x46}},
    {0x0c733a30,0x2a1c,0x11ce,{0xad,0xe5,0,0xaa,0,0x44,0x77,0x3d}},
    {0,0,0,{0xc0,0,0,0,0,0,0,0x46}}
};
static bool IsCabCommonStreamId(const void* id)
{
    for (unsigned index = 0; index < sizeof(CabStreamIds) / sizeof(CabStreamIds[0]); ++index)
        if (memcmp(id, &CabStreamIds[index], sizeof(GUID)) == 0) return true;
    return false;
}
extern "C" int __stdcall QueryCabFileStream(CabStreamSource* self, const void* id, CabStreamSource** output)
{
    if (memcmp(id, &CabSpecialStreamId, sizeof(GUID)) != 0 && !IsCabCommonStreamId(id)) return 0x80004002;
    *output = self;
    ++reinterpret_cast<CabFileStreamObserved276*>(self)->references;
    return 0;
}
extern "C" int __stdcall QueryCabWrappedStream(CabStreamSource* self, const void* id, CabStreamSource** output)
{
    CabWrappedStreamObserved48* stream = reinterpret_cast<CabWrappedStreamObserved48*>(self);
    if (memcmp(id, &CabSpecialStreamId, sizeof(GUID)) == 0) {
        if (stream->underlying != NULL) {
            CabStreamSource* queried;
            if (stream->underlying->vtable->query(stream->underlying, id, &queried) != 0) return 0x80004002;
            queried->vtable->release(queried);
        }
    } else if (!IsCabCommonStreamId(id)) return 0x80004002;
    *output = self;
    ++stream->references;
    return 0;
}
extern "C" ULONG __stdcall AddCabStreamReference(CabStreamSource* self)
{
    return InterlockedIncrement(reinterpret_cast<volatile LONG*>(self + 1));
}
extern "C" ULONG __stdcall ReleaseCabFileMethod(CabStreamSource* self)
{
    CabFileStreamObserved276* stream = reinterpret_cast<CabFileStreamObserved276*>(self);
    LONG count = InterlockedDecrement(&stream->references);
    if (count > 0) return count;
    if (stream != NULL) {
        stream->vtable = &g_cabFileStreamVTable;
        CloseHandle(stream->file);
        ReturnCabFileStreamRecord(stream);
    }
    return 0;
}
extern "C" ULONG __stdcall ReleaseCabWrappedMethod(CabStreamSource* self)
{
    CabWrappedStreamObserved48* stream = reinterpret_cast<CabWrappedStreamObserved48*>(self);
    LONG count = InterlockedDecrement(&stream->references);
    if (count > 0) return count;
    if (stream != NULL) DestroyCabWrappedStreamSource(stream);
    return 0;
}
extern "C" int __stdcall WriteCabFileMethod(CabStreamSource* self, const void* buffer, DWORD bytes, DWORD* written)
{
    DWORD ignored;
    if (written == NULL) written = &ignored;
    return WriteFile(reinterpret_cast<CabFileStreamObserved276*>(self)->file, buffer, bytes, written, NULL) ? 0 : 0x80004005;
}
extern "C" int __stdcall WriteCabWrappedMethod(CabStreamSource* self, const void* buffer, DWORD bytes, DWORD* written)
{
    CabWrappedStreamObserved48* stream = reinterpret_cast<CabWrappedStreamObserved48*>(self);
    if (stream->underlying == NULL && stream->data != NULL && (stream->flags & 1) == 0 &&
        stream->bufferStart <= stream->position && stream->position < stream->bufferStart + stream->capacity) {
        DWORD offset = stream->position - stream->bufferStart;
        DWORD count = stream->capacity - offset;
        if (bytes <= count) count = bytes;
        memcpy(static_cast<BYTE*>(stream->data) + offset, buffer, count);
        stream->position += count;
        DWORD end = stream->position - stream->bufferStart;
        if (end > stream->bufferValidBytes) stream->bufferValidBytes = end;
        if (written != NULL) *written = count;
        return 0;
    }
    if (written != NULL) *written = 0;
    return 0x80004005;
}
extern "C" int __stdcall ResizeCabFile(CabStreamSource* self, LONG low, DWORD)
{
    HANDLE file = reinterpret_cast<CabFileStreamObserved276*>(self)->file;
    DWORD position = SetFilePointer(file, 0, NULL, FILE_CURRENT);
    SetFilePointer(file, low, NULL, FILE_BEGIN);
    SetEndOfFile(file);
    SetFilePointer(file, static_cast<LONG>(position), NULL, FILE_BEGIN);
    return 0;
}
extern "C" int __stdcall ResizeCabWrapped(CabStreamSource*, DWORD, DWORD) { return 0x80004001; }
extern "C" int __stdcall CommitCabStream(CabStreamSource*, DWORD) { return 0; }
extern "C" int __stdcall RevertCabStream(CabStreamSource*) { return 0x80004001; }
extern "C" int __stdcall RegionCabStream(CabStreamSource*, DWORD, DWORD, DWORD, DWORD, DWORD) { return 0x80004001; }

// 2012451d forwards to the copy body at 20127084 with a private register ABI.
extern "C" int __stdcall CopyCabStream(CabStreamSource* source, CabStreamSource* destination,
    DWORD low, DWORD high, ULARGE_INTEGER* totalRead, ULARGE_INTEGER* totalWritten)
{
    if (destination == NULL) return 0x80030009;
    ULONGLONG remaining = (static_cast<ULONGLONG>(high) << 32) | low;
    ULONGLONG read = 0, written = 0;
    int status = 0;
    BYTE buffer[4096];
    while (remaining != 0) {
        DWORD request = remaining < sizeof(buffer) ? static_cast<DWORD>(remaining) : sizeof(buffer);
        DWORD count;
        status = source->vtable->read(source, buffer, request, &count);
        read += count;
        remaining -= count;
        if (status < 0 || count == 0) break;
        DWORD outputCount;
        status = destination->vtable->write(destination, buffer, count, &outputCount);
        written += outputCount;
        if (status < 0) break;
    }
    if (totalRead != NULL) totalRead->QuadPart = read;
    if (totalWritten != NULL) totalWritten->QuadPart = written;
    return status;
}
extern "C" int __stdcall CloneCabFileStream(CabStreamSource* self, CabStreamSource** output)
{
    if (output == NULL) return 0x80030009;
    CabFileStreamObserved276* stream = reinterpret_cast<CabFileStreamObserved276*>(self);
    DWORD access;
    switch (stream->mode) {
    case 0: access = GENERIC_READ; break;
    case 1: access = GENERIC_WRITE; break;
    case 2: access = GENERIC_READ | GENERIC_WRITE; break;
    default: return 0x800300fd;
    }
    *output = OpenCabFileStreamSource(stream->path, access, stream->mode + 1, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    return *output != NULL ? 0 : 0x80004005;
}
extern "C" int __stdcall CloneCabWrappedStream(CabStreamSource* self, CabStreamSource** output)
{
    if (output == NULL) return 0x80030009;
    CabWrappedStreamObserved48* stream = reinterpret_cast<CabWrappedStreamObserved48*>(self);
    if (stream->underlying == NULL) {
        if (stream->length != stream->bufferValidBytes) return 0x80004001;
        *output = WrapCabStreamSource(stream->length, 0, reinterpret_cast<DWORD>(stream->data),
            stream->bufferValidBytes, self, 0);
    } else {
        CabStreamSource* cloned = NULL;
        int status = stream->underlying->vtable->clone(stream->underlying, &cloned);
        if (status < 0) return status;
        if (cloned == NULL) return 0x80004005;
        *output = WrapCabStreamSource(0xffffffff, 0, 0, 0, cloned, stream->baseOffset);
        cloned->vtable->release(cloned);
    }
    return *output != NULL ? 0 : 0x8007000e;
}

const CabStreamVTableObserved g_cabFileStreamVTable = {
    QueryCabFileStream, AddCabStreamReference, ReleaseCabFileMethod,
    reinterpret_cast<int (__stdcall *)(CabStreamSource*, void*, DWORD, DWORD*)>(ReadCabFileMethod),
    WriteCabFileMethod,
    reinterpret_cast<int (__stdcall *)(CabStreamSource*, DWORD, DWORD, DWORD, void*)>(SeekCabFileMethod),
    reinterpret_cast<void*>(ResizeCabFile), CopyCabStream,
    {reinterpret_cast<void*>(CommitCabStream), reinterpret_cast<void*>(RevertCabStream),
     reinterpret_cast<void*>(RegionCabStream), reinterpret_cast<void*>(RegionCabStream)},
    reinterpret_cast<int (__stdcall *)(CabStreamSource*, CabStreamStatObserved72*, DWORD)>(StatCabFileMethod),
    CloneCabFileStream
};
const CabStreamVTableObserved g_cabWrappedStreamVTable = {
    QueryCabWrappedStream, AddCabStreamReference, ReleaseCabWrappedMethod,
    reinterpret_cast<int (__stdcall *)(CabStreamSource*, void*, DWORD, DWORD*)>(ReadCabWrappedMethod),
    WriteCabWrappedMethod,
    reinterpret_cast<int (__stdcall *)(CabStreamSource*, DWORD, DWORD, DWORD, void*)>(SeekCabWrappedMethod),
    reinterpret_cast<void*>(ResizeCabWrapped), CopyCabStream,
    {reinterpret_cast<void*>(CommitCabStream), reinterpret_cast<void*>(RevertCabStream),
     reinterpret_cast<void*>(RegionCabStream), reinterpret_cast<void*>(RegionCabStream)},
    reinterpret_cast<int (__stdcall *)(CabStreamSource*, CabStreamStatObserved72*, DWORD)>(StatCabWrappedMethod),
    CloneCabWrappedStream
};
