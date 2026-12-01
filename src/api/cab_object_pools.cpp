#include "cab_stream_records.h"
#include "heap_boundary.h"
#include <stdlib.h>

struct CabPoolSlotState;
struct CabPoolBlockTail {
    LONG available;
    CabPoolSlotState* slots;
    BYTE* next;
};
struct CabPoolRegistryNode {
    void* const* vtable;
    CabPoolRegistryNode* next;
};
struct CabPoolOwnerObserved {
    CabPoolRegistryNode registry;
    BYTE* head;
    void* lock;
    DWORD blockCount;
    DWORD peakBlockCount;
};
C_ASSERT(sizeof(CabPoolBlockTail) == 12);
C_ASSERT(offsetof(CabPoolOwnerObserved, lock) == 0xc);
CabPoolOwnerObserved* g_cabFilePoolOwner; // 2020e194
CabPoolOwnerObserved* g_cabWrapperPoolOwner; // 2020e1a0
extern int g_alternateAllocationZeroInitialize;
CabPoolRegistryNode* g_cabPoolRegistryHead; // 2020e2bc
CabPoolOwnerObserved g_cabFilePoolStorage; // 2020eaac
CabPoolOwnerObserved g_cabWrapperPoolStorage; // 2020ea90
static DWORD g_cabFilePoolGuard; // 2020eac4
static DWORD g_cabWrapperPoolGuard; // 2020eaa8
extern void* const g_cabFilePoolOwnerVTable[]; // 200f2cb0
extern void* const g_cabWrapperPoolOwnerVTable[]; // 200f2d90
extern void* const g_cabPoolRegistryVTable[]; // 200f0528
extern "C" void* __cdecl CreateCabPoolLock(); // 20147dff
extern "C" DWORD __stdcall DestroyCabPoolLockSource(void*); // 20147c77

// Explicit source arguments. The original acquire, slot and destroy callees
// receive the object in EDI, EDI and EAX respectively.
extern "C" DWORD __stdcall AcquireCabPoolLockForStreamPools(void*, DWORD); // 20146e07, pool subset
extern "C" DWORD __stdcall ReleaseCabPoolLock(void*, int); // 20147aa6
extern "C" void* __stdcall ReserveCabPoolSlotSource(CabPoolSlotState*); // 201464c3
extern "C" int __stdcall PublishCabPoolSlotSource(CabPoolSlotState*, void*); // 201462fc
extern "C" int __stdcall DestroyCabPoolSlotsSource(CabPoolSlotState*); // 201460ff
extern "C" CabPoolSlotState* __stdcall CreateCabPoolSlots(LONG, LONG); // 20145fe3
typedef int (__stdcall *CabPoolBlockInitializer)(BYTE*);

static CabPoolBlockTail* CabPoolTail(BYTE* block, DWORD payloadBytes)
{
    return reinterpret_cast<CabPoolBlockTail*>(block + payloadBytes);
}

static int InitializeCabPoolBlock(BYTE* block, DWORD recordBytes, DWORD slotsPerBlock)
{
    CabPoolBlockTail* tail = CabPoolTail(block, recordBytes * slotsPerBlock);
    if (tail->slots == NULL) {
        tail->slots = CreateCabPoolSlots(slotsPerBlock, slotsPerBlock);
        if (tail->slots == NULL) {
            DebugBreak();
            return 0;
        }
    } else {
        while (ReserveCabPoolSlotSource(tail->slots) != NULL) {
            // Drain published slots before repopulating this block.
        }
    }
    for (DWORD index = 0; index < slotsPerBlock; ++index) {
        if (PublishCabPoolSlotSource(tail->slots, block + index * recordBytes) == 0) return 0;
    }
    tail->available = slotsPerBlock;
    return 1;
}

extern "C" int __stdcall InitializeCabFilePoolBlock(BYTE* block) // 20124d34
{
    return InitializeCabPoolBlock(block, sizeof(CabFileStreamObserved276), 0x400);
}

extern "C" int __stdcall InitializeCabWrapperPoolBlock(BYTE* block) // 20127eae
{
    return InitializeCabPoolBlock(block, sizeof(CabWrappedStreamObserved48), 0x80);
}

static void ReleaseCabPoolMode(CabPoolOwnerObserved* owner, DWORD mode)
{
    if (owner->lock != NULL) ReleaseCabPoolLock(owner->lock, mode != 0);
}

static void* AllocateCabPoolRecord(CabPoolOwnerObserved* owner, DWORD payloadBytes,
    LONG slotsPerBlock, CabPoolBlockInitializer initializeBlock)
{
    DWORD mode = 0;
    BYTE* block;
    for (;;) {
        if (owner->lock == NULL || AcquireCabPoolLockForStreamPools(owner->lock, mode) != 0)
            return NULL;
        for (block = owner->head; block != NULL; block = CabPoolTail(block, payloadBytes)->next) {
            CabPoolBlockTail* tail = CabPoolTail(block, payloadBytes);
            if (tail->slots != NULL) {
                void* result = ReserveCabPoolSlotSource(tail->slots);
                if (result != NULL) {
                    InterlockedDecrement(&tail->available);
                    ReleaseCabPoolMode(owner, mode);
                    return result;
                }
            }
        }

        DWORD flags = g_alternateAllocationZeroInitialize ? HEAP_ZERO_MEMORY : 0;
        if (g_heapInitialized == 0) InitializeHeapManager();
        SIZE_T blockBytes = payloadBytes + sizeof(CabPoolBlockTail);
        block = static_cast<BYTE*>(HeapAlloc(g_privateHeap, flags, blockBytes));
        if (block == NULL) {
            block = static_cast<BYTE*>(HeapAlloc(g_privateHeap, flags, blockBytes));
            if (block == NULL) {
                HINSTANCE resources = g_errorResourceInstance;
                if (resources == NULL) resources = GetModuleHandleA(NULL);
                LoadStringA(resources, 8, g_heapErrorText, 260);
                MessageBoxA(NULL, g_heapErrorText, NULL, MB_ICONERROR);
                TerminateProcess(GetCurrentProcess(), 1);
                ReleaseCabPoolMode(owner, mode);
                return NULL;
            }
        }

        CabPoolBlockTail* tail = CabPoolTail(block, payloadBytes);
        tail->available = slotsPerBlock;
        tail->slots = NULL;
        tail->next = NULL;
        if (initializeBlock(block) == 0) {
            // Original exits through lock release with the new block unlinked.
            ReleaseCabPoolMode(owner, mode);
            return NULL;
        }
        if (mode != 0) break;
        mode = 1;
        if (owner->lock != NULL) {
            if (AcquireCabPoolLockForStreamPools(owner->lock, 3) == 0) break;
            ReleaseCabPoolMode(owner, 0);
        }
        if (tail->slots != NULL) {
            DestroyCabPoolSlotsSource(tail->slots);
            tail->slots = NULL;
        }
        HeapFree(g_privateHeap, 0, block);
    }

    CabPoolBlockTail* tail = CabPoolTail(block, payloadBytes);
    tail->next = owner->head;
    ++owner->blockCount;
    owner->head = block;
    if (owner->peakBlockCount < owner->blockCount) owner->peakBlockCount = owner->blockCount;
    void* result = ReserveCabPoolSlotSource(tail->slots);
    if (result != NULL) --tail->available;
    ReleaseCabPoolMode(owner, mode);
    return result;
}

static void ReturnCabPoolRecord(CabPoolOwnerObserved* owner, DWORD payloadBytes, void* record)
{
    if (owner->lock == NULL || AcquireCabPoolLockForStreamPools(owner->lock, 0) != 0)
        return;
    ULONG_PTR address = reinterpret_cast<ULONG_PTR>(record);
    for (BYTE* block = owner->head; block != NULL; block = CabPoolTail(block, payloadBytes)->next) {
        ULONG_PTR start = reinterpret_cast<ULONG_PTR>(block);
        if (start <= address && address < start + payloadBytes) {
            CabPoolBlockTail* tail = CabPoolTail(block, payloadBytes);
            if (tail->slots != NULL && PublishCabPoolSlotSource(tail->slots, record) != 0)
                InterlockedIncrement(&tail->available);
            break;
        }
    }
    ReleaseCabPoolMode(owner, 0);
}

extern "C" CabFileStreamObserved276* __cdecl AllocateCabFileStreamRecord() // 20124903
{
    return static_cast<CabFileStreamObserved276*>(AllocateCabPoolRecord(
        g_cabFilePoolOwner, 0x45000, 0x400, InitializeCabFilePoolBlock));
}
extern "C" CabWrappedStreamObserved48* __cdecl AllocateCabWrapperRecord() // 20127a04
{
    return static_cast<CabWrappedStreamObserved48*>(AllocateCabPoolRecord(
        g_cabWrapperPoolOwner, 0x1800, 0x80, InitializeCabWrapperPoolBlock));
}
extern "C" void __stdcall ReturnCabFileStreamRecord(CabFileStreamObserved276* record) // 20124b11
{
    ReturnCabPoolRecord(g_cabFilePoolOwner, 0x45000, record);
}
extern "C" void __stdcall ReturnCabWrapperRecord(CabWrappedStreamObserved48* record) // 20127c12
{
    ReturnCabPoolRecord(g_cabWrapperPoolOwner, 0x1800, record);
}

static void FreeCabPoolBlock(BYTE* block, DWORD payloadBytes)
{
    CabPoolBlockTail* tail = CabPoolTail(block, payloadBytes);
    if (tail->slots != NULL) {
        DestroyCabPoolSlotsSource(tail->slots);
        tail->slots = NULL;
    }
    HeapFree(g_privateHeap, 0, block);
}

static void ResetCabPool(CabPoolOwnerObserved* owner, DWORD payloadBytes)
{
    typedef DWORD (__thiscall *BeforeReset)(CabPoolOwnerObserved*);
    reinterpret_cast<BeforeReset>(owner->registry.vtable[3])(owner);
    if (owner->lock == NULL || AcquireCabPoolLockForStreamPools(owner->lock, 1) != 0)
        return;
    BYTE* block = owner->head;
    owner->head = NULL;
    while (block != NULL) {
        BYTE* next = CabPoolTail(block, payloadBytes)->next;
        FreeCabPoolBlock(block, payloadBytes);
        block = next;
    }
    owner->blockCount = 0;
    ReleaseCabPoolMode(owner, 1);
}

static void TrimCabPool(CabPoolOwnerObserved* owner, DWORD payloadBytes, LONG slotsPerBlock)
{
    if (owner->lock == NULL || AcquireCabPoolLockForStreamPools(owner->lock, 1) != 0)
        return;
    BYTE* previous = NULL;
    BYTE* block = owner->head;
    while (block != NULL) {
        CabPoolBlockTail* tail = CabPoolTail(block, payloadBytes);
        BYTE* next = tail->next;
        if (tail->available == slotsPerBlock) {
            if (block == owner->head) owner->head = next;
            if (previous != NULL) CabPoolTail(previous, payloadBytes)->next = next;
            FreeCabPoolBlock(block, payloadBytes);
            --owner->blockCount;
        } else previous = block;
        block = next;
    }
    ReleaseCabPoolMode(owner, 1);
}

extern "C" void __fastcall UnlinkCabPoolRegistryNode(CabPoolRegistryNode* node);

class CabPoolRegistryCleanup {
    CabPoolRegistryNode* node;
public:
    explicit CabPoolRegistryCleanup(CabPoolRegistryNode* value) : node(value) {}
    ~CabPoolRegistryCleanup() { if (node != NULL) UnlinkCabPoolRegistryNode(node); }
    void keepRegistered() { node = NULL; }
};

static CabPoolOwnerObserved* InitializeCabPoolOwner(CabPoolOwnerObserved* owner, void* const* vtable)
{
    owner->registry.next = g_cabPoolRegistryHead;
    g_cabPoolRegistryHead = &owner->registry;
    CabPoolRegistryCleanup cleanup(&owner->registry);
    owner->registry.vtable = vtable;
    owner->head = NULL;
    owner->lock = NULL;
    owner->lock = CreateCabPoolLock();
    if (owner->lock == NULL) DebugBreak();
    owner->blockCount = 0;
    owner->peakBlockCount = 0;
    cleanup.keepRegistered();
    return owner;
}

// Original 200f43d6, registry prefix in ECX. The return value is unused.
extern "C" void __fastcall UnlinkCabPoolRegistryNode(CabPoolRegistryNode* node)
{
    CabPoolRegistryNode* head = g_cabPoolRegistryHead;
    node->vtable = g_cabPoolRegistryVTable;
    CabPoolRegistryNode* previous = NULL;
    for (CabPoolRegistryNode* current = head; current != NULL; current = current->next) {
        if (current == node) {
            if (previous != NULL) previous->next = node->next;
            if (head == node) g_cabPoolRegistryHead = node->next;
            return;
        }
        previous = current;
    }
}

static void DestroyCabPoolOwner(CabPoolOwnerObserved* owner, void* const* vtable, DWORD payloadBytes)
{
    owner->registry.vtable = vtable;
    CabPoolRegistryCleanup cleanup(&owner->registry);
    ResetCabPool(owner, payloadBytes);
    if (owner->lock != NULL) {
        DestroyCabPoolLockSource(owner->lock);
        owner->lock = NULL;
    }
}

extern "C" CabPoolOwnerObserved* __cdecl InitializeCabFilePoolOwner() // 20124ca3
{
    return InitializeCabPoolOwner(&g_cabFilePoolStorage, g_cabFilePoolOwnerVTable);
}
extern "C" CabPoolOwnerObserved* __cdecl InitializeCabWrapperPoolOwner() // 20127e1d
{
    return InitializeCabPoolOwner(&g_cabWrapperPoolStorage, g_cabWrapperPoolOwnerVTable);
}
extern "C" void __stdcall DestroyCabFilePoolOwner(CabPoolOwnerObserved* owner) // 2012475b
{
    DestroyCabPoolOwner(owner, g_cabFilePoolOwnerVTable, 0x45000);
}
extern "C" void __stdcall DestroyCabWrapperPoolOwner(CabPoolOwnerObserved* owner) // 2012785c
{
    DestroyCabPoolOwner(owner, g_cabWrapperPoolOwnerVTable, 0x1800);
}
extern "C" void __fastcall ResetCabFilePool(CabPoolOwnerObserved* owner) // 201247c3
{
    ResetCabPool(owner, 0x45000);
}
extern "C" void __fastcall ResetCabWrapperPool(CabPoolOwnerObserved* owner) // 201278c4
{
    ResetCabPool(owner, 0x1800);
}
extern "C" void __fastcall TrimCabFilePool(CabPoolOwnerObserved* owner) // 20124845
{
    TrimCabPool(owner, 0x45000, 0x400);
}
extern "C" void __fastcall TrimCabWrapperPool(CabPoolOwnerObserved* owner) // 20127946
{
    TrimCabPool(owner, 0x1800, 0x80);
}

static DWORD CountCabPoolAvailable(CabPoolOwnerObserved* owner, DWORD payloadBytes)
{
    if (owner->lock == NULL || AcquireCabPoolLockForStreamPools(owner->lock, 0) != 0) return 0;
    DWORD available = 0;
    for (BYTE* block = owner->head; block != NULL; block = CabPoolTail(block, payloadBytes)->next)
        available += CabPoolTail(block, payloadBytes)->available;
    ReleaseCabPoolMode(owner, 0);
    return available;
}

extern "C" DWORD __fastcall CountCabPoolUsed(CabPoolOwnerObserved* owner) // 201128d7
{
    typedef DWORD (__thiscall *CountMethod)(CabPoolOwnerObserved*);
    DWORD capacity = reinterpret_cast<CountMethod>(owner->registry.vtable[5])(owner);
    DWORD available = reinterpret_cast<CountMethod>(owner->registry.vtable[4])(owner);
    return capacity - available;
}
extern "C" DWORD __fastcall CountCabFilePoolAvailable(CabPoolOwnerObserved* owner) // 20124ba0
{
    return CountCabPoolAvailable(owner, 0x45000);
}
extern "C" DWORD __fastcall CountCabWrapperPoolAvailable(CabPoolOwnerObserved* owner) // 20127ca1
{
    return CountCabPoolAvailable(owner, 0x1800);
}
extern "C" DWORD __fastcall CountCabFilePoolCapacity(CabPoolOwnerObserved* owner) // 20124bf6
{
    return owner->blockCount << 10;
}
extern "C" DWORD __fastcall CountCabWrapperPoolCapacity(CabPoolOwnerObserved* owner) // 20127cf7
{
    return owner->blockCount << 7;
}
extern "C" DWORD __fastcall CountCabPoolBlocks(CabPoolOwnerObserved* owner) // 20112953
{
    return owner->blockCount;
}
extern "C" DWORD __fastcall CountCabPoolPeakBlocks(CabPoolOwnerObserved* owner) // 20124bfd
{
    return owner->peakBlockCount;
}
extern "C" DWORD __cdecl CountCabFilePoolSlotsPerBlock() { return 0x400; } // 200f48b0
extern "C" DWORD __cdecl CountCabWrapperPoolSlotsPerBlock() { return 0x80; } // 20127cfe
extern "C" DWORD __fastcall CountCabFilePoolBytes(CabPoolOwnerObserved* owner) // 20124c01
{
    return owner->blockCount * 0x4500c;
}
extern "C" DWORD __fastcall CountCabWrapperPoolBytes(CabPoolOwnerObserved* owner) // 20127d04
{
    return owner->blockCount * 0x180c;
}
extern "C" DWORD __cdecl CabFilePoolRecordBytes() { return 0x114; } // 20124c0b
extern "C" DWORD __cdecl CabWrapperPoolRecordBytes() { return 0x30; } // 20127d0e

// The unused EDX slot allows the original ECX receiver and stack flag layout.
extern "C" void* __fastcall DeleteCabFilePoolOwner(CabPoolOwnerObserved* owner, void*, DWORD flags) // 20124c75
{
    DestroyCabFilePoolOwner(owner);
    if ((flags & 1) != 0 && owner != NULL) HeapFree(g_privateHeap, 0, owner);
    return owner;
}
extern "C" void* __fastcall DeleteCabWrapperPoolOwner(CabPoolOwnerObserved* owner, void*, DWORD flags) // 20127da5
{
    DestroyCabWrapperPoolOwner(owner);
    if ((flags & 1) != 0 && owner != NULL) HeapFree(g_privateHeap, 0, owner);
    return owner;
}
extern "C" void* __fastcall DeleteCabPoolRegistryNode(CabPoolRegistryNode* node, void*, DWORD flags) // 200f492a
{
    UnlinkCabPoolRegistryNode(node);
    if ((flags & 1) != 0 && node != NULL) HeapFree(g_privateHeap, 0, node);
    return node;
}

extern "C" int __cdecl _purecall();
void* const g_cabPoolRegistryVTable[] = {
    reinterpret_cast<void*>(DeleteCabPoolRegistryNode),
    reinterpret_cast<void*>(_purecall), reinterpret_cast<void*>(_purecall),
    reinterpret_cast<void*>(_purecall), reinterpret_cast<void*>(_purecall),
    reinterpret_cast<void*>(_purecall), reinterpret_cast<void*>(_purecall),
    reinterpret_cast<void*>(_purecall), reinterpret_cast<void*>(_purecall),
    reinterpret_cast<void*>(_purecall), reinterpret_cast<void*>(_purecall)
};
void* const g_cabFilePoolOwnerVTable[] = {
    reinterpret_cast<void*>(DeleteCabFilePoolOwner),
    reinterpret_cast<void*>(ResetCabFilePool),
    reinterpret_cast<void*>(TrimCabFilePool),
    reinterpret_cast<void*>(CountCabPoolUsed),
    reinterpret_cast<void*>(CountCabFilePoolAvailable),
    reinterpret_cast<void*>(CountCabFilePoolCapacity),
    reinterpret_cast<void*>(CountCabPoolBlocks),
    reinterpret_cast<void*>(CountCabPoolPeakBlocks),
    reinterpret_cast<void*>(CountCabFilePoolSlotsPerBlock),
    reinterpret_cast<void*>(CountCabFilePoolBytes),
    reinterpret_cast<void*>(CabFilePoolRecordBytes)
};
void* const g_cabWrapperPoolOwnerVTable[] = {
    reinterpret_cast<void*>(DeleteCabWrapperPoolOwner),
    reinterpret_cast<void*>(ResetCabWrapperPool),
    reinterpret_cast<void*>(TrimCabWrapperPool),
    reinterpret_cast<void*>(CountCabPoolUsed),
    reinterpret_cast<void*>(CountCabWrapperPoolAvailable),
    reinterpret_cast<void*>(CountCabWrapperPoolCapacity),
    reinterpret_cast<void*>(CountCabPoolBlocks),
    reinterpret_cast<void*>(CountCabPoolPeakBlocks),
    reinterpret_cast<void*>(CountCabWrapperPoolSlotsPerBlock),
    reinterpret_cast<void*>(CountCabWrapperPoolBytes),
    reinterpret_cast<void*>(CabWrapperPoolRecordBytes)
};

static void __cdecl CleanUpCabFilePool() // 201eeee2
{
    DestroyCabFilePoolOwner(&g_cabFilePoolStorage);
}
static void __cdecl CleanUpCabWrapperPool() // 201eeef7
{
    DestroyCabWrapperPoolOwner(&g_cabWrapperPoolStorage);
}

// Original unwind actions 201ed414 and 201ed460 clear only the guard bit.
class CabPoolGuardRollback {
    DWORD* guard;
public:
    explicit CabPoolGuardRollback(DWORD* value) : guard(value) {}
    ~CabPoolGuardRollback() { if (guard != NULL) *guard &= ~1u; }
    void complete() { guard = NULL; }
};

extern "C" CabPoolOwnerObserved* __cdecl GetCabFilePoolOwner() // 20124c11
{
    if ((g_cabFilePoolGuard & 1) == 0) {
        g_cabFilePoolGuard |= 1;
        CabPoolGuardRollback rollback(&g_cabFilePoolGuard);
        InitializeCabFilePoolOwner();
        atexit(CleanUpCabFilePool);
        rollback.complete();
    }
    return &g_cabFilePoolStorage;
}
extern "C" CabPoolOwnerObserved* __cdecl GetCabWrapperPoolOwner() // 20127d14
{
    if ((g_cabWrapperPoolGuard & 1) == 0) {
        g_cabWrapperPoolGuard |= 1;
        CabPoolGuardRollback rollback(&g_cabWrapperPoolGuard);
        InitializeCabWrapperPoolOwner();
        atexit(CleanUpCabWrapperPool);
        rollback.complete();
    }
    return &g_cabWrapperPoolStorage;
}
extern "C" void __cdecl RegisterCabFilePool() // 201ee703
{
    g_cabFilePoolOwner = GetCabFilePoolOwner();
}
extern "C" void __cdecl RegisterCabWrapperPool() // 201ee719
{
    g_cabWrapperPoolOwner = GetCabWrapperPoolOwner();
}
