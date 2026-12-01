#pragma once

extern "C" int WINAPI BeginG2dPerfEventBoundary(DWORD, const WCHAR*); // d3d9.dll, IAT 20661498
extern "C" int WINAPI EndG2dPerfEventBoundary(); // d3d9.dll, IAT 206614a4

typedef void (WINAPI *G2dClearDepthStencilMethod)(void*, void*, UINT, FLOAT, UINT8);
typedef void (WINAPI *G2dClearColorMethod)(void*, void*, const FLOAT*);

static void* GetG2dTaggedClearView(void* wrapper, DWORD expectedTag)
{
    if (G2dWindowField<DWORD>(wrapper, 0x20) != expectedTag) return NULL;
    return G2dWindowField<void*>(wrapper, 0x24);
}

// The compositor supplies its receiver in EAX.
// FUNCTION: G2D 0x2067a270
static int ClearG2dCompositorTarget(void* compositor, DWORD flags, const FLOAT* color,
                                        FLOAT depth, DWORD stencil)
{
    if (!G2dWindowField<BYTE>(compositor, 8) ||
        !G2dWindowField<BYTE>(compositor, 0x0a)) return -1;

    BeginG2dPerfEventBoundary(0xffff0000u, L"Compositor::Clear");
    void* window = G2dWindowField<void*>(compositor, 0x34);
    void* device = G2dWindowField<void*>(window, 0x104);
    if (flags & 1) {
        void* view = GetG2dTaggedClearView(G2dWindowField<void*>(compositor, 0x60), 1);
        G2dSlot<G2dClearColorMethod>(device, 0x8c)(device, view, color);
    }
    if (flags & 6) {
        void* view = GetG2dTaggedClearView(G2dWindowField<void*>(compositor, 0x64), 2);
        G2dSlot<G2dClearDepthStencilMethod>(device, 0x90)(
            device, view, (flags >> 1) & 3, depth, static_cast<UINT8>(stencil));
    }
    EndG2dPerfEventBoundary();
    return 0;
}

// Width and height are the first two fields of the x86 DXGI_SWAP_CHAIN_DESC.
struct G2dClearSwapChainDesc {
    UINT width;
    UINT height;
    DWORD remaining[13];
};
C_ASSERT(sizeof(G2dClearSwapChainDesc) == 0x3c);

// Choose between an alternate target, device clear and scissored draw.
// FUNCTION: G2D 0x206db390
int ClearG2dDxgiTargetSource(void* target, DWORD flags, const FLOAT* color,
                                  FLOAT depth, DWORD stencil)
{
    typedef void (WINAPI *GetScissorsMethod)(void*, UINT*, RECT*);
    typedef HRESULT (WINAPI *GetDescMethod)(void*, G2dClearSwapChainDesc*);

    const bool checkScissor = G2dWindowField<BYTE>(target, 0) != 0;
    if (checkScissor && G2dWindowField<BYTE>(target, 1) &&
        G2dWindowField<BYTE>(target, 0x24))
        return ClearG2dCompositorTarget(static_cast<BYTE*>(target) + 0x1c,
                                            flags, color, depth, stencil);

    void* window = G2dWindowField<void*>(target, 0x0c);
    void* device = G2dWindowField<void*>(window, 0x104);
    if (checkScissor) {
        UINT count = 1;
        RECT rect = {0};
        G2dSlot<GetScissorsMethod>(device, 0xf8)(device, &count, &rect);
        void* swapChain = G2dWindowField<void*>(target, 0x10);
        G2dClearSwapChainDesc desc;
        const HRESULT result = G2dSlot<GetDescMethod>(swapChain, 0x30)(swapChain, &desc);
        if (FAILED(result) || !count ||
            (desc.width == static_cast<UINT>(rect.right - rect.left) &&
             desc.height == static_cast<UINT>(rect.bottom - rect.top)))
            flags |= 8;
    } else {
        flags |= 8;
    }

    if (!(flags & 8))
        return DrawG2dQuadSource(G2dWindowField<void*>(window, 0x160),
                                     stencil, flags & 7, color, depth);

    void* depthState = G2dWindowField<void*>(target, 0x18);
    if ((flags & 6) && depthState) {
        void* view = GetG2dTaggedClearView(depthState, 2);
        G2dSlot<G2dClearDepthStencilMethod>(device, 0x90)(
            device, view, (flags >> 1) & 3, depth, static_cast<UINT8>(stencil));
    }
    void* renderTargetView = G2dWindowField<void*>(target, 0x14);
    if ((flags & 1) && renderTargetView)
        G2dSlot<G2dClearColorMethod>(device, 0x8c)(device, renderTargetView, color);
    return 0;
}
