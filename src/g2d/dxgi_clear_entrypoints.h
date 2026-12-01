#pragma once

struct G2dClearViewport {
    INT topLeftX;
    INT topLeftY;
    UINT width;
    UINT height;
    FLOAT minDepth;
    FLOAT maxDepth;
};
C_ASSERT(sizeof(G2dClearViewport) == 0x18);

static void UnpackG2dClearRgb(DWORD packed, FLOAT* color)
{
    color[0] = static_cast<FLOAT>(((packed >> 16) & 0xff) / 255.0);
    color[1] = static_cast<FLOAT>(((packed >> 8) & 0xff) / 255.0);
    color[2] = static_cast<FLOAT>((packed & 0xff) / 255.0);
}

// EDX is unused; the rectangle and packed color arrive on the stack.
// FUNCTION: G2D 0x20690570
bool __fastcall SetG2dWindowViewportAndClearSource(void* window, void*, const RECT* rectangle, DWORD packed)
{
    typedef void (WINAPI *SetViewportsMethod)(void*, UINT, const G2dClearViewport*);
    typedef void (WINAPI *SetScissorsMethod)(void*, UINT, const RECT*);
    void* device = G2dWindowField<void*>(window, 0x104);
    if (!device) return true;

    G2dClearViewport viewport = {0, 0, 0, 0, 0.0f, 1.0f};
    viewport.width = G2dSlot<G2dStatusMethod>(window, 0x38)(window);
    viewport.height = G2dSlot<G2dStatusMethod>(window, 0x20)(window);
    G2dSlot<SetViewportsMethod>(device, 0x78)(device, 1, &viewport);
    RECT full = {0, 0, static_cast<LONG>(viewport.width), static_cast<LONG>(viewport.height)};
    G2dSlot<SetScissorsMethod>(device, 0x7c)(device, 1, rectangle ? rectangle : &full);

    void* target = G2dWindowField<void*>(window, 0x15c);
    if (!target) return true;
    FLOAT color[4];
    UnpackG2dClearRgb(packed, color);
    color[3] = 1.0f;
    return ClearG2dDxgiTargetSource(target, 1, color, 1.0f, 0) == 0;
}

// Both original stack arguments are unused.
// FUNCTION: G2D 0x206b9440
int __fastcall ClearG2dRendererDefaultSource(void* renderer, void*, DWORD, DWORD)
{
    if (G2dSlot<G2dStatusMethod>(renderer, 0x194)(renderer)) {
        void* window = G2dWindowField<void*>(renderer, 0x227b4);
        void* target = G2dWindowField<void*>(window, 0x15c);
        const FLOAT color[] = {0.0f, 0.0f, 0.0f, 1.0f};
        ClearG2dDxgiTargetSource(target, 7, color, 1.0f, 0);
    }
    return 0;
}

// The first original stack argument is unused.
// FUNCTION: G2D 0x206b94c0
int __fastcall ClearG2dRendererSource(void* renderer, void*, DWORD, DWORD flags,
                                          DWORD packed, FLOAT depth, DWORD stencil)
{
    void* window = G2dWindowField<void*>(renderer, 0x227b4);
    void* target = G2dWindowField<void*>(window, 0x15c);
    FLOAT color[4];
    UnpackG2dClearRgb(packed, color);
    color[3] = static_cast<FLOAT>((packed >> 24) / 255.0);
    ClearG2dDxgiTargetSource(target, flags, color, depth, stencil);
    return 0;
}
