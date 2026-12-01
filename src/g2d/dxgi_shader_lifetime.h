#pragma once

extern void* g_g2dBaseShaderTable[]; // 20668658
#include "dxgi_shader_bindings.h"

struct G2dShaderObjectObserved {
    void** table;
    DWORD stage;
    BYTE initialized;
    std::string path;
    std::string entry;
    void* bytecodeBlob;
    void* device;
    G2dShaderBindings bindings;
    DWORD profileIndex;
    DWORD defineProxy;
    G2dShaderDefine* definesBegin;
    G2dShaderDefine* definesEnd;
    G2dShaderDefine* definesCapacity;
    void* shaderInterface;
};
C_ASSERT(sizeof(G2dShaderObjectObserved) == 0x74);
C_ASSERT(offsetof(G2dShaderObjectObserved, path) == 0x0c);
C_ASSERT(offsetof(G2dShaderObjectObserved, bytecodeBlob) == 0x44);
C_ASSERT(offsetof(G2dShaderObjectObserved, bindings) == 0x4c);
C_ASSERT(offsetof(G2dShaderObjectObserved, definesBegin) == 0x64);
C_ASSERT(offsetof(G2dShaderObjectObserved, shaderInterface) == 0x70);

// 2067fa30 and the stage-specific table installation in 206d7940.
static G2dShaderObjectObserved* ConstructG2dShaderObject(
    void* storage, DWORD stage, void** table)
{
    G2dShaderObjectObserved* shader = new (storage) G2dShaderObjectObserved();
    shader->table = table;
    shader->stage = stage;
    shader->bindings.growth = 5;
    shader->bindings.flags = 4;
    return shader;
}

static void FreeG2dShaderDefines(G2dShaderDefine* begin, G2dShaderDefine* end)
{
    if (!begin) return;
    for (; end != begin; ) (--end)->~G2dShaderDefine();
    void* storage = begin;
    FreeG2dHeapSlotBoundary(&storage);
}

// The catalogue copies into a newly constructed, empty range.
// FUNCTION: G2D 0x20680210
static void CopyG2dShaderDefines(G2dShaderObjectObserved& shader,
                                     const G2dShaderRecordObserved& record)
{
    if (!record.definesBegin || record.definesBegin == record.definesEnd) return;
    const size_t count = record.definesEnd - record.definesBegin;
    G2dShaderDefine* begin = static_cast<G2dShaderDefine*>(
        AllocateG2dWindowStorage(count * sizeof(G2dShaderDefine)));
    if (!begin) throw std::bad_alloc();
    G2dShaderDefine* end = begin;
    try {
        for (size_t i = 0; i < count; ++i) {
            G2dShaderDefine* define = new (end) G2dShaderDefine(record.definesBegin[i]);
            ++end;
            define->nameText = define->name.c_str();
            define->valueText = define->value.c_str();
        }
    } catch (...) {
        FreeG2dShaderDefines(begin, end);
        throw;
    }
    shader.definesBegin = begin;
    shader.definesEnd = end;
    shader.definesCapacity = end;
}

static void DeleteG2dShaderObject(G2dShaderObjectObserved* shader)
{
    typedef ULONG (WINAPI *ReleaseMethod)(void*);
    if (shader->shaderInterface)
        G2dSlot<ReleaseMethod>(shader->shaderInterface, 8)(shader->shaderInterface);

    // 2067f710. The device pointer is borrowed.
    shader->table = g_g2dBaseShaderTable;
    FreeG2dShaderDefines(shader->definesBegin, shader->definesEnd);
    shader->definesBegin = shader->definesEnd = shader->definesCapacity = NULL;
    ClearG2dShaderBindings(shader->bindings);
    if (shader->bytecodeBlob)
        G2dSlot<ReleaseMethod>(shader->bytecodeBlob, 8)(shader->bytecodeBlob);
    shader->~G2dShaderObjectObserved();
    void* storage = shader;
    FreeG2dHeapSlotBoundary(&storage);
}
