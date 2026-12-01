#pragma once

struct G2dShaderMacro {
    const char* name;
    const char* definition;
};
C_ASSERT(sizeof(G2dShaderMacro) == 8);

// Source interfaces for the original d3dx10_34.dll imports.
extern "C" HRESULT WINAPI CompileG2dShaderFileBoundary(
    const char*, const G2dShaderMacro*, void*, const char*, const char*,
    UINT, UINT, void*, void**, void**, HRESULT*); // IAT 206614bc
extern "C" HRESULT WINAPI ReflectG2dShaderBoundary(
    const void*, SIZE_T, void**); // IAT 206614b0

extern std::string g_g2dShaderProfileSuffixes[]; // 20705370

class G2dShaderInterface {
public:
    G2dShaderInterface() : pointer(NULL) {}
    ~G2dShaderInterface()
    {
        if (pointer) G2dSlot<ULONG (WINAPI*)(void*)>(pointer, 8)(pointer);
    }

    void* pointer;
private:
    G2dShaderInterface(const G2dShaderInterface&);
    G2dShaderInterface& operator=(const G2dShaderInterface&);
};

// Slot +0x2c returns the stage prefix in the caller's string storage.
// FUNCTION: G2D 0x2067fe30
static int PrepareG2dShader(void* shader)
{
    typedef std::string* (__thiscall *StagePrefixMethod)(void*, void*);
    typedef void* (WINAPI *BlobPointerMethod)(void*);

    const DWORD profileIndex = G2dWindowField<DWORD>(shader, 0x5c);
    const std::string suffix(g_g2dShaderProfileSuffixes[profileIndex]);
    std::string profile;
    __declspec(align(4)) BYTE stageStorage[sizeof(std::string)];
    std::string* stage = G2dSlot<StagePrefixMethod>(shader, 0x2c)(shader, stageStorage);
    try {
        profile = *stage + suffix;
    } catch (...) {
        stage->~basic_string();
        throw;
    }
    stage->~basic_string();

    const G2dShaderDefine* begin = G2dWindowField<G2dShaderDefine*>(shader, 0x64);
    const G2dShaderDefine* end = G2dWindowField<G2dShaderDefine*>(shader, 0x68);
    std::vector<G2dShaderMacro> macros;
    if (begin && begin != end) {
        macros.resize(end - begin + 1);
        for (size_t i = 0; i + 1 < macros.size(); ++i) {
            macros[i].name = begin[i].nameText;
            macros[i].definition = begin[i].valueText;
        }
    }

    G2dShaderInterface diagnostics;
    HRESULT status = CompileG2dShaderFileBoundary(
        G2dWindowField<std::string>(shader, 0x0c).c_str(),
        macros.empty() ? NULL : &macros[0], NULL,
        G2dWindowField<std::string>(shader, 0x28).c_str(), profile.c_str(),
        0x800, 0, NULL, &G2dWindowField<void*>(shader, 0x44), &diagnostics.pointer, NULL);
    if (FAILED(status) && diagnostics.pointer)
        G2dSlot<BlobPointerMethod>(diagnostics.pointer, 0x0c)(diagnostics.pointer);
    return FAILED(status) ? -1 : 0;
}

// These x86 SDK descriptor layouts are the outputs of the original reflection slots.
struct G2dReflectedShaderDesc {
    DWORD version;
    const char* creator;
    UINT flags;
    UINT constantBuffers;
    UINT boundResources;
    DWORD remaining[23];
};
C_ASSERT(sizeof(G2dReflectedShaderDesc) == 0x70);

struct G2dReflectedBindingDesc {
    const char* name;
    UINT type;
    UINT bindPoint;
    UINT bindCount;
    DWORD remaining[4];
};
C_ASSERT(sizeof(G2dReflectedBindingDesc) == 0x20);

struct G2dReflectedBufferDesc {
    const char* name;
    UINT type;
    UINT variables;
    UINT size;
    UINT flags;
};
C_ASSERT(sizeof(G2dReflectedBufferDesc) == 0x14);

// The constant-buffer view is borrowed from the reflection interface.
// FUNCTION: G2D 0x2067fbb0
static int LoadG2dShader(void* shader)
{
    typedef void* (WINAPI *BlobPointerMethod)(void*);
    typedef SIZE_T (WINAPI *BlobSizeMethod)(void*);
    typedef HRESULT (WINAPI *ShaderDescMethod)(void*, G2dReflectedShaderDesc*);
    typedef HRESULT (WINAPI *BindingDescMethod)(void*, UINT, G2dReflectedBindingDesc*);
    typedef void* (WINAPI *FindBufferMethod)(void*, const char*);
    typedef HRESULT (WINAPI *BufferDescMethod)(void*, G2dReflectedBufferDesc*);

    void* blob = G2dWindowField<void*>(shader, 0x44);
    const SIZE_T bytecodeSize = G2dSlot<BlobSizeMethod>(blob, 0x10)(blob);
    const void* bytecode = G2dSlot<BlobPointerMethod>(blob, 0x0c)(blob);
    G2dShaderInterface reflection;
    if (FAILED(ReflectG2dShaderBoundary(bytecode, bytecodeSize, &reflection.pointer))) return -1;

    void* reflector = reflection.pointer;
    G2dReflectedShaderDesc desc;
    if (FAILED(G2dSlot<ShaderDescMethod>(reflector, 0x0c)(reflector, &desc))) return -1;

    for (UINT i = 0; i < desc.boundResources; ++i) {
        G2dReflectedBindingDesc binding;
        if (FAILED(G2dSlot<BindingDescMethod>(reflector, 0x18)(reflector, i, &binding))) return -1;
        G2dShaderBinding record;
        record.name = binding.name;
        record.bindPoint = binding.bindPoint;
        record.bindCount = binding.bindCount;
        record.type = binding.type;
        record.constantBufferSize = 0;
        if (binding.type == 0) { // D3D10_SIT_CBUFFER
            void* buffer = G2dSlot<FindBufferMethod>(reflector, 0x14)(reflector, binding.name);
            G2dReflectedBufferDesc bufferDesc;
            if (!buffer || FAILED(G2dSlot<BufferDescMethod>(buffer, 0)(buffer, &bufferDesc))) return -1;
            record.constantBufferSize = bufferDesc.size;
        }
        InsertG2dShaderBinding(G2dWindowField<G2dShaderBindings>(shader, 0x4c), record);
    }
    return 0;
}
