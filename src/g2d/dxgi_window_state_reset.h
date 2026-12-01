#pragma once

static void ReleaseG2dWindowStateInterface(void* pointer)
{
    typedef ULONG (WINAPI *ReleaseMethod)(void*);
    if (pointer) G2dSlot<ReleaseMethod>(pointer, 8)(pointer);
}

// Clear flagged slots before releasing them.
// FUNCTION: G2D 0x2067f3f0
static void ResetG2dWindowStateEntry(void* entry)
{
    BYTE& initialized = G2dWindowField<BYTE>(entry, 4);
    if (!initialized) return;
    for (unsigned int i = 0; i < 4; ++i) {
        if (G2dWindowField<BYTE>(entry, 0) & (1u << i)) {
            void*& slot = G2dWindowField<void*>(entry, 0x288 + i * sizeof(void*));
            void* pointer = slot;
            slot = NULL;
            ReleaseG2dWindowStateInterface(pointer);
        }
    }
    initialized = 0;
}

// Release remaining interfaces in reverse order.
// FUNCTION: G2D 0x2067f260
static void DestroyG2dWindowStateEntry(void* entry)
{
    if (G2dWindowField<BYTE>(entry, 5)) {
        G2dWindowField<void*>(entry, 8) = NULL;
        G2dWindowField<BYTE>(entry, 5) = 0;
    }
    for (unsigned int offset = 0x294; offset >= 0x288; offset -= sizeof(void*))
        ReleaseG2dWindowStateInterface(G2dWindowField<void*>(entry, offset));
}

// The eight entries are owned. The catalogue shaders are borrowed.
// FUNCTION: G2D 0x2067e9c0
static void ResetG2dWindowSharedState(void* holder)
{
    for (unsigned int i = 0; i < 8; ++i) {
        void*& slot = G2dWindowField<void*>(holder, 0x84 + i * sizeof(void*));
        void* entry = slot;
        if (!entry) continue;
        slot = NULL;
        ResetG2dWindowStateEntry(entry);
        G2dWindowField<void*>(entry, 8) = NULL;
        G2dWindowField<BYTE>(entry, 5) = 0;
        DestroyG2dWindowStateEntry(entry);
        FreeG2dHeapSlotBoundary(&entry);
    }

    void*& quadBuffer = G2dWindowField<void*>(holder, 0x58);
    void* buffer = quadBuffer;
    quadBuffer = NULL;
    ReleaseG2dWindowStateInterface(buffer);
    G2dWindowField<BYTE>(holder, 0x48) = 0;
    G2dWindowField<void*>(holder, 0x10) = NULL;
    G2dWindowField<void*>(holder, 0x14) = NULL;
    G2dWindowField<void*>(holder, 0x18) = NULL;
    G2dWindowField<void*>(holder, 8) = NULL;
    G2dWindowField<BYTE>(holder, 0x0c) = 0;
}
