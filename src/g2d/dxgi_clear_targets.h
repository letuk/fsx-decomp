#pragma once

// Source boundaries for the original api.dll import calls.
extern "C" void* WINAPI GetG2dTargetWindowContextBoundary(HWND); // ordinal 258
extern "C" HWND WINAPI GetG2dTargetRegistryKeyBoundary(void*); // ordinal 260
extern "C" HWND WINAPI GetG2dTargetPresentationWindowBoundary(void*); // ordinal 257
#include "dxgi_clear_target_depth.h"
void ResetG2dTargetCompositorBoundary(void*); // 2067a320
int BindG2dTargetCompositorBoundary(void*, HWND); // 20679e60
int FinishG2dTargetCompositorBoundary(void*); // 2067a020
void DestroyG2dRegisteredClearTargetBoundary(void*); // 206db090
void DestroyG2dTargetTreeNodesBoundary(void*, void*); // 206a85a0

static void SetG2dClearTargetViews(void* device, UINT count, void* const* color, void* depth)
{
    typedef void (WINAPI *SetTargetsMethod)(void*, UINT, void* const*, void*);
    G2dSlot<SetTargetsMethod>(device, 0x60)(device, count, color, depth);
}

// The original receives the target in ESI.
// FUNCTION: G2D 0x206db310
int FinishG2dRegisteredClearTargetSource(void* target)
{
    BYTE& active = G2dWindowField<BYTE>(target, 0);
    if (!active) return -1;

    void* window = G2dWindowField<void*>(target, 0x0c);
    void*& depth = G2dWindowField<void*>(target, 0x18);
    BYTE& compositorRequested = G2dWindowField<BYTE>(target, 1);
    if (compositorRequested && G2dWindowField<BYTE>(target, 0x24)) {
        void* device = G2dWindowField<void*>(window, 0x104);
        SetG2dClearTargetViews(device, 1, &G2dWindowField<void*>(target, 0x14),
                                   GetG2dTaggedClearView(depth, 2));
        const int status = FinishG2dTargetCompositorBoundary(static_cast<BYTE*>(target) + 0x1c);
        if (status) return status;
    }

    ReturnG2dTargetDepthResource(G2dWindowField<void*>(window, 0x164),
                                    G2dWindowField<DWORD>(depth, 8));
    depth = NULL;
    active = 0;
    compositorRequested = 0;
    return 0;
}

static void UnbindG2dClearTargets(void* registry)
{
    void* window = G2dWindowField<void*>(registry, 0);
    void* device = G2dWindowField<void*>(window, 0x104);
    SetG2dClearTargetViews(device, 0, NULL, NULL);
}

// 206db8f0 and its checked-iterator lookup at 2067a9a0.
static __declspec(noinline) bool HasG2dTargetWindow(void* registry, HWND presentation)
{
    void* sentinel = G2dWindowField<void*>(registry, 0x48);
    void* node = G2dWindowField<void*>(sentinel, 4);
    const ULONG_PTR key = reinterpret_cast<ULONG_PTR>(presentation);
    while (node != sentinel) {
        const ULONG_PTR nodeKey = G2dWindowField<ULONG_PTR>(node, 0x0c);
        if (key == nodeKey) return true;
        node = G2dWindowField<void*>(node, key < nodeKey ? 0 : 8);
    }
    return false;
}

// The stack arguments are the presentation window and options.
// FUNCTION: G2D 0x206db1e0
static __declspec(noinline) int BindG2dRegisteredClearTarget(void* target, HWND presentation, DWORD options)
{
    void* window = G2dWindowField<void*>(target, 0x0c);
    void* device = G2dWindowField<void*>(window, 0x104);
    BYTE& active = G2dWindowField<BYTE>(target, 0);
    BYTE& compositorRequested = G2dWindowField<BYTE>(target, 1);
    const BYTE& compositorReady = G2dWindowField<BYTE>(target, 0x24);
    void* compositor = static_cast<BYTE*>(target) + 0x1c;
    if (active) {
        active = 0;
        if (compositorRequested & compositorReady) {
            compositorRequested = 0;
            ResetG2dTargetCompositorBoundary(compositor);
        } else {
            SetG2dClearTargetViews(device, 0, NULL, NULL);
        }
        return -1;
    }

    compositorRequested = options == 1;
    DWORD textureDesc[11];
    const int readStatus = ReadG2dTargetBackBufferDesc(target, textureDesc);
    if (readStatus) return readStatus;
    const ULONGLONG key = (static_cast<ULONGLONG>(0x12d) << 32)
        | ((textureDesc[1] & 0xffffu) << 16) | (textureDesc[0] & 0xffffu);
    void*& depth = G2dWindowField<void*>(target, 0x18);
    const int acquireStatus = AcquireG2dTargetDepthResource(
        G2dWindowField<void*>(window, 0x164), &key, &depth);
    if (acquireStatus) return acquireStatus;

    const DWORD depthDesc[] = {0x2d, 3, 0, 0, 0};
    const int viewStatus = ConfigureG2dTargetDepthView(depth, depthDesc);
    if (viewStatus) return viewStatus;
    if (compositorRequested & compositorReady) {
        const int bindStatus = BindG2dTargetCompositorBoundary(compositor, presentation);
        if (bindStatus) return bindStatus;
    } else {
        SetG2dClearTargetViews(device, 1, &G2dWindowField<void*>(target, 0x14),
                                   GetG2dTaggedClearView(depth, 2));
    }
    active = 1;
    return 0;
}

// The tree key comparison is unsigned in the original.
// FUNCTION: G2D 0x206d9950
static __declspec(noinline) void* FindG2dRegisteredClearTarget(void* registry, HWND key)
{
    return FindG2dTargetTreeValue(static_cast<BYTE*>(registry) + 0x40,
                                     reinterpret_cast<ULONG_PTR>(key));
}

// Registry +0x4c aliases the host window's +0x15c field.
// FUNCTION: G2D 0x206db9b0
int SelectG2dRegisteredClearTargetSource(void* registry, HWND presentation, HWND key, DWORD options)
{
    void*& active = G2dWindowField<void*>(registry, 0x4c);
    if (!presentation) {
        active = NULL;
        UnbindG2dClearTargets(registry);
        return 0;
    }
    if (!key) {
        void* context = GetG2dTargetWindowContextBoundary(presentation);
        if (!context) return 0;
        key = GetG2dTargetRegistryKeyBoundary(context);
        presentation = GetG2dTargetPresentationWindowBoundary(context);
        if (!key) return 0;
    }

    void* target = FindG2dRegisteredClearTarget(registry, key);
    if (!target) return -1;
    active = target;
    if (G2dWindowField<HWND>(target, 8) != presentation || presentation != key) {
        if (!HasG2dTargetWindow(registry, presentation)) return -1;
    }
    return BindG2dRegisteredClearTarget(active, presentation, options);
}

static void DestroyG2dClearTargetValues(void* node, void* sentinel)
{
    if (node == sentinel) return;
    DestroyG2dClearTargetValues(G2dWindowField<void*>(node, 0), sentinel);
    void*& value = G2dWindowField<void*>(node, 0x10);
    if (value) {
        G2dWindowField<DWORD>(value, 4) = 0;
        void* target = value;
        DestroyG2dRegisteredClearTargetBoundary(target);
        FreeG2dHeapSlotBoundary(&target);
        value = NULL;
    }
    DestroyG2dClearTargetValues(G2dWindowField<void*>(node, 8), sentinel);
}

// Unbind selected views before destroying registry values.
// FUNCTION: G2D 0x206dbd20
void ResetG2dClearTargetRegistrySource(void* registry)
{
    void*& active = G2dWindowField<void*>(registry, 0x4c);
    if (active) {
        UnbindG2dClearTargets(registry);
        active = NULL;
    }

    void* tree = static_cast<BYTE*>(registry) + 0x40;
    void* sentinel = G2dWindowField<void*>(tree, 4);
    void* root = G2dWindowField<void*>(sentinel, 4);
    DestroyG2dClearTargetValues(root, sentinel);
    DestroyG2dTargetTreeNodesBoundary(tree, root);
    G2dWindowField<void*>(sentinel, 4) = sentinel;
    G2dWindowField<DWORD>(tree, 8) = 0;
    G2dWindowField<void*>(sentinel, 0) = sentinel;
    G2dWindowField<void*>(sentinel, 8) = sentinel;
}
