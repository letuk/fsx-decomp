#pragma once

struct G2dShaderDefine {
    std::string name;
    std::string value;
    const char* nameText;
    const char* valueText;
};
C_ASSERT(sizeof(G2dShaderDefine) == 0x40);

// In the original checked VC8 vectors, a proxy word precedes the pointer triple.
struct G2dShaderRecordObserved {
    std::string path;
    std::string entry;
    DWORD options;
    DWORD defineProxy;
    G2dShaderDefine* definesBegin;
    G2dShaderDefine* definesEnd;
    G2dShaderDefine* definesCapacity;
};
C_ASSERT(sizeof(G2dShaderRecordObserved) == 0x4c);

extern void* g_g2dShaderCatalogueTable[]; // 2066f820
extern void* g_g2dVertexShaderTable[]; // 2066f790
extern void* g_g2dGeometryShaderTable[]; // 2066f7c0
extern void* g_g2dPixelShaderTable[]; // 2066f7f0
#include "dxgi_shader_lifetime.h"
#include "dxgi_shader_loading.h"
#include "dxgi_shader_creation.h"

struct G2dPostProcessShader {
    const char* filename;
    const char* entry;
    const char* define;
};

static const G2dPostProcessShader g_g2dPostProcessShaders[] = {
    {"Quad.vsh", "VsQuadMain", NULL},
    {"Quad.gsh", "GsQuadMain", NULL},
    {"Quad.gsh", "GsQuadMain", "GSQUAD_EMIT_TEXCOORD"},
    {"Quad.psh", "PsQuadMain", NULL},
    {"Quad.psh", "PsQuadMain", "GSQUAD_EMIT_TEXCOORD"},
    {"BrightPass.psh", "PsBrightPassMain", "GSQUAD_EMIT_TEXCOORD"},
    {"GaussBlur.psh", "PsGaussBlurMain", "GAUSS_BLUR_HORZ"},
    {"GaussBlur.psh", "PsGaussBlurMain", "GAUSS_BLUR_VERT"},
    {"HdrBlend.psh", "PsHdrBlendMain", "GSQUAD_EMIT_TEXCOORD"},
    {"DownSample.psh", "PsDownSampleMain", "GSQUAD_EMIT_TEXCOORD"},
    {"InitLum.psh", "PsInitLumMain", "GSQUAD_EMIT_TEXCOORD"},
    {"FinalLum.psh", "PsFinalLumMain", "GSQUAD_EMIT_TEXCOORD"}
};

static void ConstructG2dShaderCatalogue(void* holder, void* device)
{
    const size_t count = _countof(g_g2dPostProcessShaders);
    void* shaderStorage = AllocateG2dWindowStorage(count * sizeof(void*));
    if (!shaderStorage) throw std::bad_alloc();
    void* recordStorage = NULL;
    G2dShaderRecordObserved* records = NULL;
    size_t constructed = 0;
    try {
        recordStorage = AllocateG2dWindowStorage(count * sizeof(*records));
        if (!recordStorage) throw std::bad_alloc();
        records = static_cast<G2dShaderRecordObserved*>(recordStorage);
        for (size_t i = 0; i < count; ++i) {
            const G2dPostProcessShader& spec = g_g2dPostProcessShaders[i];
            G2dShaderRecordObserved& record = *new (records + i) G2dShaderRecordObserved();
            ++constructed;
            record.path = std::string("ShadersHLSL\\PostProcess\\") + spec.filename;
            record.entry = spec.entry;
            if (spec.define) {
                void* defineStorage = AllocateG2dWindowStorage(sizeof(G2dShaderDefine));
                if (!defineStorage) throw std::bad_alloc();
                try {
                    G2dShaderDefine* define = new (defineStorage) G2dShaderDefine();
                    record.definesBegin = define;
                    record.definesEnd = record.definesCapacity = define + 1;
                    define->name = spec.define;
                    define->value = "1";
                    define->nameText = define->name.c_str();
                    define->valueText = define->value.c_str();
                } catch (...) {
                    if (!record.definesBegin) FreeG2dHeapSlotBoundary(&defineStorage);
                    throw;
                }
            }
        }
    } catch (...) {
        for (size_t i = constructed; i != 0; --i) {
            G2dShaderRecordObserved& record = records[i - 1];
            if (record.definesBegin) {
                record.definesBegin->~G2dShaderDefine();
                void* storage = record.definesBegin;
                FreeG2dHeapSlotBoundary(&storage);
            }
            record.~G2dShaderRecordObserved();
        }
        if (recordStorage) FreeG2dHeapSlotBoundary(&recordStorage);
        FreeG2dHeapSlotBoundary(&shaderStorage);
        throw;
    }

    void** shaders = static_cast<void**>(shaderStorage);
    memset(shaders, 0, count * sizeof(*shaders));
    G2dWindowField<void**>(holder, 0) = g_g2dShaderCatalogueTable;
    G2dWindowField<BYTE>(holder, 4) = 0;
    G2dWindowField<void*>(holder, 8) = device;
    G2dWindowField<DWORD>(holder, 0x0c) = 0;
    G2dWindowField<DWORD>(holder, 0x1c) = 0;
    G2dWindowField<void**>(holder, 0x10) = shaders;
    G2dWindowField<void**>(holder, 0x14) = shaders + count;
    G2dWindowField<void**>(holder, 0x18) = shaders + count;
    G2dWindowField<G2dShaderRecordObserved*>(holder, 0x20) = records;
    G2dWindowField<G2dShaderRecordObserved*>(holder, 0x24) = records + count;
    G2dWindowField<G2dShaderRecordObserved*>(holder, 0x28) = records + count;
    G2dWindowField<LONG>(holder, 0x2c) = 0;
}

static int InitializeG2dShaderCatalogue(void* holder)
{
    G2dShaderRecordObserved* record = G2dWindowField<G2dShaderRecordObserved*>(holder, 0x20);
    G2dShaderRecordObserved* end = G2dWindowField<G2dShaderRecordObserved*>(holder, 0x24);
    void** shaders = G2dWindowField<void**>(holder, 0x10);
    for (; record != end; ++record, ++shaders) {
        static const char* const extensions[] = {".vsh", ".gsh", ".psh"};
        void** tables[] = {g_g2dVertexShaderTable, g_g2dGeometryShaderTable, g_g2dPixelShaderTable};
        unsigned int stage = 0;
        while (stage < _countof(extensions) && record->path.find(extensions[stage]) == std::string::npos) ++stage;
        if (stage == _countof(extensions)) return -1;
        void* storage = AllocateG2dWindowStorage(sizeof(G2dShaderObjectObserved));
        if (!storage) return -1;
        G2dShaderObjectObserved* shader;
        try {
            shader = ConstructG2dShaderObject(storage, stage, tables[stage]);
        } catch (...) {
            FreeG2dHeapSlotBoundary(&storage);
            throw;
        }
        int status;
        try {
            G2dWindowField<std::string>(shader, 0x0c) = record->path;
            G2dWindowField<std::string>(shader, 0x28) = record->entry;
            G2dWindowField<void*>(shader, 0x48) = G2dWindowField<void*>(holder, 8);
            G2dWindowField<DWORD>(shader, 0x5c) = record->options;
            CopyG2dShaderDefines(*shader, *record);
            status = PrepareG2dShader(shader);
            if (!status) status = LoadG2dShader(shader);
            if (!status) status = CreateG2dShader(shader, stage);
        } catch (...) {
            DeleteG2dShaderObject(shader);
            throw;
        }
        if (status) {
            DeleteG2dShaderObject(shader);
            return status;
        }
        G2dWindowField<BYTE>(shader, 8) = 1;
        *shaders = shader;
    }
    G2dWindowField<BYTE>(holder, 4) = 1;
    return 0;
}
