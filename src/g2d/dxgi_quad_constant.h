#pragma once

// Quad constant table slot zero receives the object in ECX.
// FUNCTION: G2D 0x2067e570
__declspec(naked) UINT __fastcall GetG2dQuadConstantByteWidthSource(void*)
{
    __asm {
        mov eax, [ecx + 2ch]
        mov ecx, eax
        and ecx, 0fh
        jbe aligned
        sub eax, ecx
        add eax, 10h
    aligned:
        ret
    }
}

extern void* g_g2dConstantBufferBaseTable[]; // 2066850c
extern void* g_g2dShaderResourceBaseTable[]; // 20668de0

// The CPU payload pointers refer to storage owned by the holder.
// FUNCTION: G2D 0x2067e7e0
static void DestroyG2dQuadConstant(void* constant)
{
    typedef ULONG (WINAPI *ReleaseMethod)(void*);
    G2dWindowField<void**>(constant, 0) = g_g2dConstantBufferBaseTable;
    void* buffer = G2dWindowField<void*>(constant, 0x38);
    if (buffer) G2dSlot<ReleaseMethod>(buffer, 8)(buffer);
    G2dWindowField<void**>(constant, 0) = g_g2dShaderResourceBaseTable;
    G2dWindowField<std::string>(constant, 8).~basic_string();
}

// Only the standalone deleting entry can free the receiver itself.
// FUNCTION: G2D 0x2067ec80
void* __fastcall DeleteG2dQuadConstantSource(void* constant, void*, DWORD flags)
{
    DestroyG2dQuadConstant(constant);
    if (flags & 1) {
        void* storage = constant;
        FreeG2dHeapSlotBoundary(&storage);
    }
    return constant;
}

static void ZeroG2dQuadConstantPayloads(void* constant)
{
    const UINT size = G2dWindowField<UINT>(constant, 0x2c);
    memset(G2dWindowField<void*>(constant, 0x30), 0, size);
    memset(G2dWindowField<void*>(constant, 0x34), 0, size);
}

// 2068d3f0 and the final table installed by the holder constructor.
static void ConstructG2dQuadConstant(void* constant, const std::string& name,
                                          UINT size, void* currentData, void* previousData)
{
    new (static_cast<BYTE*>(constant) + 8) std::string(name);
    G2dWindowField<void**>(constant, 0) = g_g2dQuadConstantTable;
    G2dWindowField<DWORD>(constant, 4) = 0;
    G2dWindowField<BYTE>(constant, 0x28) = 0;
    G2dWindowField<UINT>(constant, 0x2c) = size;
    G2dWindowField<void*>(constant, 0x30) = currentData;
    G2dWindowField<void*>(constant, 0x34) = previousData;
    G2dWindowField<void*>(constant, 0x38) = NULL;
    ZeroG2dQuadConstantPayloads(constant);
}

// x86 D3D10_BUFFER_DESC. Keep the XP compiler independent of newer SDK headers.
struct G2dQuadBufferDesc {
    UINT byteWidth;
    UINT usage;
    UINT bindFlags;
    UINT cpuAccessFlags;
    UINT miscFlags;
};
C_ASSERT(sizeof(G2dQuadBufferDesc) == 0x14);

// ESI and EDI are the original constant and device receivers.
// FUNCTION: G2D 0x2068d460
static int InitializeG2dQuadConstant(void* constant, void* device)
{
    typedef HRESULT (WINAPI *CreateBufferMethod)(void*, const G2dQuadBufferDesc*, const void*, void**);
    ZeroG2dQuadConstantPayloads(constant);
    const G2dQuadBufferDesc desc = {
        GetG2dQuadConstantByteWidthSource(constant),
        2,      // D3D10_USAGE_DYNAMIC
        4,      // D3D10_BIND_CONSTANT_BUFFER
        0x10000, // D3D10_CPU_ACCESS_WRITE
        0
    };
    void** buffer = &G2dWindowField<void*>(constant, 0x38);
    if (FAILED(G2dSlot<CreateBufferMethod>(device, 0x11c)(device, &desc, NULL, buffer))) return -1;
    G2dWindowField<BYTE>(constant, 0x28) = 1;
    return 0;
}
