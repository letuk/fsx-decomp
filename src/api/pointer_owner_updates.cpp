#include <windows.h>
#include <unknwn.h>

extern "C" void __cdecl FreeOwnedPrivateHeapPointer(void* pointer); // api.dll 0x200f40a9
extern "C" HRESULT __stdcall FreePrefixedBufferStorage(void* pointer); // api.dll 0x20150c15
extern "C" BOOL __stdcall FreeProcessHeapStorage(void* pointer); // api.dll 0x2014e75f
extern "C" bool __stdcall HandleValueRejected(HANDLE value); // api.dll 0x20173c46

class InterfacePointerOwner {
public:
    InterfacePointerOwner* TakeFrom(IUnknown** source);
    static void __stdcall ReleaseIfPresent(InterfacePointerOwner* owner);

private:
    void Attach(IUnknown* replacement);
    void Release();
    IUnknown* value;
};

class PrivateHeapPointerOwner {
public:
    PrivateHeapPointerOwner* ReplaceAndReturn(void* replacement);
    PrivateHeapPointerOwner* ReplaceThroughOwner(void* replacement);

private:
    void Replace(void* replacement);
    void Release();
    void* value;
};

class PrefixedBufferOwner {
public:
    void Replace(void* replacement);
    PrefixedBufferOwner* ReplaceAndReturn(void* replacement);
    PrefixedBufferOwner* ReplaceThroughOwner(void* replacement);

private:
    void Release();
    void* value;
};

class MappedViewOwner {
public:
    void Release();
    void Replace(const void* replacement);
    MappedViewOwner* TakeFrom(const void** source);

private:
    friend class MappedFileOwner;
    const void* view;
};

#pragma optimize("s", on)
// Original: api.dll 0x20161815
__declspec(noinline) InterfacePointerOwner* InterfacePointerOwner::TakeFrom(IUnknown** source)
{
    IUnknown* transferred = *source;
    *source = NULL;
    Attach(transferred);
    return this;
}

// Original: api.dll 0x20161834
__declspec(noinline) PrivateHeapPointerOwner* PrivateHeapPointerOwner::ReplaceAndReturn(void* replacement)
{
    Replace(replacement);
    return this;
}

// Original: api.dll 0x2016184b
__declspec(noinline) void PrefixedBufferOwner::Replace(void* replacement)
{
    Release();
    value = replacement;
}

// Original: api.dll 0x20161862
__declspec(noinline) PrefixedBufferOwner* PrefixedBufferOwner::ReplaceAndReturn(void* replacement)
{
    Replace(replacement);
    return this;
}

// Original: api.dll 0x201611be
__declspec(noinline) void InterfacePointerOwner::Attach(IUnknown* replacement)
{
    Release();
    value = replacement;
}

// Original: api.dll 0x201611d5
__declspec(noinline) void PrivateHeapPointerOwner::Replace(void* replacement)
{
    Release();
    value = replacement;
}

// Original: api.dll 0x201611ec
__declspec(noinline) void MappedViewOwner::Release()
{
    if (view != NULL) {
        UnmapViewOfFile(view);
        view = NULL;
    }
}

// Original: api.dll 0x20161203
__declspec(noinline) void InterfacePointerOwner::Release()
{
    if (value != NULL) {
        value->Release();
        value = NULL;
    }
}

// Original: api.dll 0x20161030
__declspec(noinline) void PrivateHeapPointerOwner::Release()
{
    if (value != NULL) {
        FreeOwnedPrivateHeapPointer(value);
        value = NULL;
    }
}

// Original: api.dll 0x2015115f
__declspec(noinline) void PrefixedBufferOwner::Release()
{
    if (value != NULL) {
        FreePrefixedBufferStorage(value);
        value = NULL;
    }
}

// Original: api.dll 0x20161219
__declspec(noinline) void MappedViewOwner::Replace(const void* replacement)
{
    Release();
    view = replacement;
}

// Original: api.dll 0x20161230
__declspec(noinline) MappedViewOwner* MappedViewOwner::TakeFrom(const void** source)
{
    const void* transferred = *source;
    *source = NULL;
    Replace(transferred);
    return this;
}

// Original: api.dll 0x2016124f
extern "C" LONG __stdcall ShareReferenceCounter(LONG* counter, LONG** slot)
{
    *slot = counter;
    return InterlockedIncrement(counter);
}

class ProcessHeapPointerOwner {
public:
    void Replace(void* replacement);
    ProcessHeapPointerOwner* ReplaceAndReturn(void* replacement);

private:
    friend class ProcessHeapBufferOwner;
    void Release();
    void* value;
};

// Original: api.dll 0x20161047
__declspec(noinline) void ProcessHeapPointerOwner::Release()
{
    if (value != NULL) {
        FreeProcessHeapStorage(value);
        value = NULL;
    }
}

// Original: api.dll 0x2016194d
__declspec(noinline) void ProcessHeapPointerOwner::Replace(void* replacement)
{
    Release();
    value = replacement;
}

struct CriticalSectionStorage {
    volatile LONG activeUsers;
    HANDLE idleEvent;
    CRITICAL_SECTION section;

    void EnterWhenIdle();
};

class CriticalSectionLease {
public:
    void Release();
    void Replace(CriticalSectionStorage* replacement);

private:
    CriticalSectionStorage* storage;
};

// Original: api.dll 0x2016105d
__declspec(noinline) void CriticalSectionLease::Release()
{
    if (storage != NULL) {
        LeaveCriticalSection(&storage->section);
        storage = NULL;
    }
}

// Original: api.dll 0x20161937
extern "C" HRESULT __stdcall TransferInterfacePointer(InterfacePointerOwner* owner, IUnknown** source)
{
    owner->TakeFrom(source);
    return S_OK;
}

class FileMappingHandleOwner {
public:
    FileMappingHandleOwner* TakeFrom(FileMappingHandleOwner* source);
    FileMappingHandleOwner* ReplaceAndReturn(HANDLE replacement);
    FileMappingHandleOwner* ReplaceThroughOwner(HANDLE replacement);

private:
    friend class MappedFileOwner;
    void Close();
    void Replace(HANDLE replacement);
    HANDLE value;
};

// Original: api.dll 0x20160f6d
__declspec(noinline) void FileMappingHandleOwner::Close()
{
    const HANDLE current = value;
    if (!HandleValueRejected(current)) {
        CloseHandle(current);
        value = INVALID_HANDLE_VALUE;
    }
}

// Original: api.dll 0x20160f45
__declspec(noinline) void FileMappingHandleOwner::Replace(HANDLE replacement)
{
    Close();
    value = HandleValueRejected(replacement) ? INVALID_HANDLE_VALUE : replacement;
}

// Original: api.dll 0x20161077
__declspec(noinline) FileMappingHandleOwner* FileMappingHandleOwner::ReplaceAndReturn(HANDLE replacement)
{
    Replace(replacement);
    return this;
}

// Original: api.dll 0x20161669
FileMappingHandleOwner* FileMappingHandleOwner::ReplaceThroughOwner(HANDLE replacement)
{
    ReplaceAndReturn(replacement);
    return this;
}

// Original: api.dll 0x20161680
__declspec(noinline) FileMappingHandleOwner* FileMappingHandleOwner::TakeFrom(FileMappingHandleOwner* source)
{
    const HANDLE transferred = source->value;
    source->value = INVALID_HANDLE_VALUE;
    Replace(transferred);
    return this;
}

class MappedFileOwner {
public:
    MappedFileOwner* TakeFrom(MappedFileOwner* source);
    void Close();
    static void __stdcall CloseIfPresent(MappedFileOwner* owner);

private:
    MappedViewOwner view;
    FileMappingHandleOwner handle;
};

// Original: api.dll 0x20161964
__declspec(noinline) MappedFileOwner* MappedFileOwner::TakeFrom(MappedFileOwner* source)
{
    view.TakeFrom(&source->view.view);
    handle.TakeFrom(&source->handle);
    return this;
}

// Original: api.dll 0x20161e65
extern "C" HRESULT __stdcall TransferMappedFile(MappedFileOwner* owner, MappedFileOwner* source)
{
    owner->TakeFrom(source);
    return S_OK;
}

#pragma optimize("", on)
// Original: api.dll 0x2014eb01
__declspec(noinline) void CriticalSectionStorage::EnterWhenIdle()
{
    EnterCriticalSection(&section);
    if (activeUsers <= 0)
        return;
    const HANDLE event = idleEvent;
    WaitForSingleObject(event, INFINITE);
}

#pragma optimize("s", on)
// Original: api.dll 0x20161c75
void CriticalSectionLease::Replace(CriticalSectionStorage* replacement)
{
    Release();
    storage = replacement;
    if (replacement != NULL)
        replacement->EnterWhenIdle();
}

class ActivityCounter {
public:
    void AddActivity();
    void RemoveActivity();

private:
    CriticalSectionStorage state;
    CRITICAL_SECTION counterSection;
};

// Original: api.dll 0x20161785
__declspec(noinline) void ActivityCounter::AddActivity()
{
    EnterCriticalSection(&state.section);
    EnterCriticalSection(&counterSection);
    if (InterlockedIncrement(&state.activeUsers) == 1)
        ResetEvent(state.idleEvent);
    LeaveCriticalSection(&counterSection);
    LeaveCriticalSection(&state.section);
}

// Original: api.dll 0x201617cd
__declspec(noinline) void ActivityCounter::RemoveActivity()
{
    EnterCriticalSection(&counterSection);
    if (InterlockedDecrement(&state.activeUsers) == 0)
        SetEvent(state.idleEvent);
    LeaveCriticalSection(&counterSection);
}

class ActivityLease {
public:
    void Replace(ActivityCounter* replacement);

private:
    void Release();
    ActivityCounter* counter;
};

// Original: api.dll 0x20161c95
__declspec(noinline) void ActivityLease::Release()
{
    if (counter != NULL) {
        counter->RemoveActivity();
        counter = NULL;
    }
}

// Original: api.dll 0x20161caa
void ActivityLease::Replace(ActivityCounter* replacement)
{
    Release();
    counter = replacement;
    if (replacement != NULL)
        replacement->AddActivity();
}

// Original: api.dll 0x20161bdd
PrivateHeapPointerOwner* PrivateHeapPointerOwner::ReplaceThroughOwner(void* replacement)
{
    ReplaceAndReturn(replacement);
    return this;
}

class ProcessHeapBufferOwner {
public:
    void Reset();

private:
    ProcessHeapPointerOwner storage;
    DWORD stateAt04;
    DWORD stateAt08;
};

// Original: api.dll 0x20161bf4
void ProcessHeapBufferOwner::Reset()
{
    storage.Release();
    stateAt08 = 0;
    stateAt04 = 0;
}

// Original: api.dll 0x20161c5e
PrefixedBufferOwner* PrefixedBufferOwner::ReplaceThroughOwner(void* replacement)
{
    ReplaceAndReturn(replacement);
    return this;
}

// Original: api.dll 0x20161d26
ProcessHeapPointerOwner* ProcessHeapPointerOwner::ReplaceAndReturn(void* replacement)
{
    Replace(replacement);
    return this;
}

// Original: api.dll 0x20162571
__declspec(noinline) void MappedFileOwner::Close()
{
    handle.Close();
    view.Release();
}

// Original: api.dll 0x20162fd5
void __stdcall InterfacePointerOwner::ReleaseIfPresent(InterfacePointerOwner* owner)
{
    if (owner != NULL)
        owner->Release();
}

// Original: api.dll 0x20163585
void __stdcall MappedFileOwner::CloseIfPresent(MappedFileOwner* owner)
{
    if (owner != NULL)
        owner->Close();
}
#pragma optimize("", on)
