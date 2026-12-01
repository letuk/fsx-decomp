#pragma once

extern void* g_g2dWindowDeviceResourcesTable[]; // 2066f82c
extern void* g_g2dWindowSharedStateTable[]; // 20668514
extern void* g_g2dQuadConstantTable[]; // 2066f51c
extern void** g_g2dWindowResourcesBegin; // 20709b68
extern void** g_g2dWindowResourcesEnd; // 20709b6c

extern "C" void __cdecl RegisterG2dResourceCleanupBoundary(); // api.dll #231, group 5, target 206d9580
extern "C" void __cdecl AppendG2dWindowResourcesBoundary(void*); // 206d99f0
#include "dxgi_shader_catalogue.h"
#include "dxgi_quad_constant.h"
#include "dxgi_window_state_reset.h"
#include "dxgi_quad_draw.h"
#include "dxgi_quad_clear.h"
#include "dxgi_clear_entrypoints.h"
#include "dxgi_clear_targets.h"

// The inline constant is constructed even if initialization failed.
// FUNCTION: G2D 0x2067e860
static void DestroyG2dWindowSharedState(void* holder)
{
    G2dWindowField<void**>(holder, 0) = g_g2dWindowSharedStateTable;
    void* constant = static_cast<BYTE*>(holder) + 0x20;
    if (G2dWindowField<BYTE>(holder, 0x0c)) {
        try {
            ResetG2dWindowSharedState(holder);
        } catch (...) {
            DestroyG2dQuadConstant(constant);
            throw;
        }
    }
    DestroyG2dQuadConstant(constant);
}

// EDX is unused; the deletion flags arrive on the stack.
// FUNCTION: G2D 0x2067e7b0
void* __fastcall DeleteG2dWindowSharedStateSource(void* holder, void*, DWORD flags)
{
    DestroyG2dWindowSharedState(holder);
    if (flags & 1) {
        void* storage = holder;
        FreeG2dHeapSlotBoundary(&storage);
    }
    return holder;
}

// Cache the reflected slot after validating a constant buffer's size.
// FUNCTION: G2D 0x2067fad0
static bool BindG2dShaderConstant(void* constant, void* shader)
{
    typedef UINT (__thiscall *ConstantByteSizeMethod)(void*);
    UINT& slot = G2dWindowField<UINT>(constant, 0x24);
    slot = static_cast<UINT>(-1);
    const G2dShaderBindings& bindings = G2dWindowField<G2dShaderBindings>(shader, 0x4c);
    const std::string& name = G2dWindowField<std::string>(constant, 8);
    const G2dShaderBinding* binding = FindG2dShaderBinding(bindings, name);
    if (!binding) return false;
    if (binding->type == 0 &&
        binding->constantBufferSize != G2dSlot<ConstantByteSizeMethod>(constant, 0)(constant))
        return false;
    slot = binding->bindPoint;
    return true;
}

static void InitializeG2dResourceSentinel(void* node, unsigned int marker)
{
    G2dWindowField<void*>(node, 0) = node;
    G2dWindowField<void*>(node, 4) = node;
    G2dWindowField<void*>(node, 8) = node;
    G2dWindowField<BYTE>(node, marker - 1) = 1;
    G2dWindowField<BYTE>(node, marker) = 1;
}

// 206d8e30 and 206d8d70. The holder has two empty trees and a window back-pointer.
int CreateG2dWindowDeviceResourcesSource(void* window, void** destination)
{
    void* holder = AllocateG2dWindowStorage(0x24);
    if (!holder) {
        ShareG2dDxgiHolder(*destination, NULL, 4);
        return 0;
    }

    void* first = NULL;
    void* second = NULL;
    try {
        first = AllocateG2dWindowStorage(0x1c);
        second = AllocateG2dWindowStorage(0x18);
        if (!first || !second) throw std::bad_alloc();
        G2dWindowField<void**>(holder, 0) = g_g2dWindowDeviceResourcesTable;
        G2dWindowField<LONG>(holder, 4) = 0;
        G2dWindowField<void*>(holder, 8) = window;
        InitializeG2dResourceSentinel(first, 0x19);
        InitializeG2dResourceSentinel(second, 0x15);
        G2dWindowField<void*>(holder, 0x10) = first;
        G2dWindowField<DWORD>(holder, 0x14) = 0;
        G2dWindowField<void*>(holder, 0x1c) = second;
        G2dWindowField<DWORD>(holder, 0x20) = 0;
        if (!g_g2dWindowResourcesBegin || g_g2dWindowResourcesBegin == g_g2dWindowResourcesEnd)
            RegisterG2dResourceCleanupBoundary();
        AppendG2dWindowResourcesBoundary(holder);
    } catch (...) {
        if (second) FreeG2dHeapSlotBoundary(&second);
        if (first) FreeG2dHeapSlotBoundary(&first);
        FreeG2dHeapSlotBoundary(&holder);
        throw;
    }
    ShareG2dDxgiHolder(*destination, holder, 4);
    return 0;
}

// Publish the counted holder before initializing its shader entries.
// FUNCTION: G2D 0x206d74c0
int CreateG2dDeviceSharedStateSource(void* device, void** destination)
{
    void* holder = AllocateG2dWindowStorage(0x30);
    if (holder) {
        try {
            ConstructG2dShaderCatalogue(holder, device);
        } catch (...) {
            FreeG2dHeapSlotBoundary(&holder);
            throw;
        }
    }
    ShareG2dDxgiHolder(*destination, holder, 0x2c);
    return holder ? InitializeG2dShaderCatalogue(holder) : -1;
}

// Entries 0, 1 and 3 are borrowed from the device's catalogue.
// FUNCTION: G2D 0x2067e8d0
static int InitializeG2dWindowSharedState(void* holder)
{
    memset(static_cast<BYTE*>(holder) + 0x84, 0, 0x20);
    void* window = G2dWindowField<void*>(holder, 8);
    void* catalogue = G2dWindowField<void*>(window, 0x168);
    void** entries = G2dWindowField<void**>(catalogue, 0x10);
    void** end = G2dWindowField<void**>(catalogue, 0x14);
    if (!entries || end - entries < 4) return -1;
    G2dWindowField<void*>(holder, 0x10) = entries[0];
    G2dWindowField<void*>(holder, 0x14) = entries[1];
    G2dWindowField<void*>(holder, 0x18) = entries[3];

    void* constant = static_cast<BYTE*>(holder) + 0x20;
    int status = InitializeG2dQuadConstant(constant, G2dWindowField<void*>(window, 0x104));
    if (status) return status;
    if (!BindG2dShaderConstant(constant, entries[1])) return -1;
    G2dWindowField<BYTE>(holder, 0x0c) = 1;
    return 0;
}

// 2067e6e0 and 2067e620. The quad constant uses two inline 0x14-byte buffers.
int CreateG2dWindowSharedStateSource(void* window, void** destination)
{
    void* holder = AllocateG2dWindowStorage(0xa4);
    if (holder) {
        try {
            G2dWindowField<void**>(holder, 0) = g_g2dWindowSharedStateTable;
            G2dWindowField<LONG>(holder, 4) = 0;
            G2dWindowField<void*>(holder, 8) = window;
            G2dWindowField<BYTE>(holder, 0x0c) = 0;
            memset(static_cast<BYTE*>(holder) + 0x10, 0, 0x0c);
            void* constant = static_cast<BYTE*>(holder) + 0x20;
            ConstructG2dQuadConstant(constant, "GsQuadCb", 0x14,
                static_cast<BYTE*>(holder) + 0x5c, static_cast<BYTE*>(holder) + 0x70);
            memset(static_cast<BYTE*>(holder) + 0x84, 0, 0x20);
        } catch (...) {
            FreeG2dHeapSlotBoundary(&holder);
            throw;
        }
    }
    ShareG2dDxgiHolder(*destination, holder, 4, DeleteG2dWindowSharedStateSource);
    return holder ? InitializeG2dWindowSharedState(holder) : -1;
}
