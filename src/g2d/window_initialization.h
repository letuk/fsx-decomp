#pragma once

// Register-based original helpers use explicit source interfaces here.
extern "C" void __cdecl SetG2dD3dPerfOptionsBoundary(DWORD); // 206ee9dc
extern "C" void __cdecl ReadG2dModeTextDimensionsBoundary(const char*, DWORD*, DWORD*, DWORD*); // 20699be0
extern "C" DWORD __cdecl ReadG2dLegacyAdapterKindBoundary(UINT); // 206edd10
extern "C" DWORD __cdecl ReadG2dLegacyAdapterMemoryBoundary(UINT); // 206edd90
extern "C" void __cdecl ReadG2dLegacyDriverVersionBoundary(void*); // 20685cf7–20685da3
extern "C" void __cdecl EnumerateG2dLegacyModesBoundary(void*); // 20688ef0
extern "C" void __cdecl ReadG2dLegacyMemoryOverrideBoundary(void*, DWORD*); // 20689080
extern "C" void __cdecl NotifyG2dLowGraphicsMemoryBoundary(); // api.dll #228
extern "C" void __stdcall ReportG2dUnsupportedAdapterBoundary(const char*, DWORD, DWORD); // 20699890
extern int g_g2dAllowShaderModel3; // 20704dbc
extern int g_g2dAllowShaderModel2; // 207018fc

extern "C" void __cdecl RecordG2dDxgiAdapterLabelBoundary(void*, const WCHAR*); // 2068fd4f–2068fe50
extern "C" int __stdcall EnumerateG2dDxgiModesBoundary(void*); // 206908d0
extern "C" DWORD __cdecl CountG2dWindowModesBoundary(void*); // 206856a0
extern "C" void __cdecl SelectG2dDxgiModeBoundary(void*, DWORD, DWORD*, DWORD*); // 2068fec4–206901a2
extern "C" void __stdcall ApplyG2dWindowModeBoundary(void*, DWORD, DWORD); // 206978f0
extern "C" void __cdecl FinishG2dDxgiWindowModeBoundary(void*); // 20690220
extern "C" void __cdecl RefreshG2dDxgiDeviceStateBoundary(void*); // 20691030
extern "C" void __cdecl PublishG2dDxgiWindowStateBoundary(void*); // 20691d30

#include "dxgi_window_device.h"

static UINT ReadG2dWindowAdapterIndex(void* window)
{
    return G2dSlot<UINT (__thiscall *)(void*)>(window, 4)(window);
}

static int FailG2dWindowInitialization(void* window)
{
    G2dSlot<G2dWordMethod>(window, 0x8c)(window, 1);
    G2dWindowField<DWORD>(window, 0x98) = 0;
    return -1;
}

static void ReadG2dLegacyAdapterMemory(void* window)
{
    G2dWindowField<DWORD>(window, 0x290) =
        ReadG2dLegacyAdapterKindBoundary(ReadG2dWindowAdapterIndex(window));
    G2dWindowField<DWORD>(window, 0x294) =
        ReadG2dLegacyAdapterMemoryBoundary(ReadG2dWindowAdapterIndex(window));
}

// Window allocation and publication are handled by the controller.
// FUNCTION: G2D 0x20685a60
int InitializeG2dLegacyWindowSource(void* window)
{
    G2dSlot<G2dWordMethod>(window, 0x8c)(window, 0);
    void* controllerInterface = reinterpret_cast<BYTE*>(g_g2dController) + 0x20;
    typedef void* (__thiscall *ReadD3d)(void*);
    void* d3d = G2dSlot<ReadD3d>(controllerInterface, 0)(controllerInterface);
    SetG2dD3dPerfOptionsBoundary(1);

    typedef HRESULT (WINAPI *ReadDisplayMode)(void*, UINT, void*);
    G2dSlot<ReadDisplayMode>(d3d, 0x20)(d3d, ReadG2dWindowAdapterIndex(window),
        &G2dWindowField<DWORD>(window, 0x38));
    std::string& modeText = G2dWindowField<std::string>(window, 0x70);
    modeText = "1024x720x32";
    ReadG2dModeTextDimensionsBoundary(modeText.c_str(),
        &G2dWindowField<DWORD>(window, 0xdc), &G2dWindowField<DWORD>(window, 0xe0),
        &G2dWindowField<DWORD>(window, 0xe4));
    typedef HMONITOR (WINAPI *ReadMonitor)(void*, UINT);
    G2dWindowField<HMONITOR>(window, 0x98) =
        G2dSlot<ReadMonitor>(d3d, 0x3c)(d3d, ReadG2dWindowAdapterIndex(window));

    ReadG2dLegacyAdapterMemory(window);
    for (unsigned int attempt = 0; attempt < 25 && !G2dWindowField<DWORD>(window, 0x294); ++attempt) {
        int previous = SetApiGraphicsPreparationBoundary(1);
        PrepareG2dDesktopBoundary();
        BeginG2dLegacyPreparationBoundary();
        SetApiGraphicsPreparationBoundary(previous);
        ReadG2dLegacyAdapterMemory(window);
    }
    if (!G2dWindowField<DWORD>(window, 0x294)) return FailG2dWindowInitialization(window);

    typedef HRESULT (WINAPI *ReadAdapterDetails)(void*, UINT, DWORD, void*);
    G2dWindowField<DWORD>(window, 0x298) = 8;
    if (FAILED(G2dSlot<ReadAdapterDetails>(d3d, 0x14)(d3d,
        ReadG2dWindowAdapterIndex(window), 0, &G2dWindowField<DWORD>(window, 0x29c))))
        return FailG2dWindowInitialization(window);

    char adapterLabel[1024];
    sprintf_s(adapterLabel, sizeof(adapterLabel), "%s.%u",
        &G2dWindowField<char>(window, 0x49c), ReadG2dWindowAdapterIndex(window));
    G2dWindowField<std::string>(window, 0x54) = adapterLabel;

    ReadAdapterDetails readCaps = G2dSlot<ReadAdapterDetails>(d3d, 0x38);
    if (FAILED(readCaps(d3d, ReadG2dWindowAdapterIndex(window), 1,
        &G2dWindowField<DWORD>(window, 0x160)))) return FailG2dWindowInitialization(window);
    if (G2dWindowField<DWORD>(window, 0x248) != 1) {
        DWORD caps[0x130 / sizeof(DWORD)] = {0};
        readCaps(d3d, G2dWindowField<DWORD>(window, 0x240), 1, caps);
        if (caps[0xe8 / sizeof(DWORD)]) G2dWindowField<DWORD>(window, 0x294) /= caps[0xe8 / sizeof(DWORD)];
    }
    if (!(G2dWindowField<DWORD>(window, 0x6bc) | G2dWindowField<DWORD>(window, 0x6c0)))
        ReadG2dLegacyDriverVersionBoundary(window);
    EnumerateG2dLegacyModesBoundary(window);
    BYTE* modes = G2dWindowField<BYTE*>(window, 8);
    if (!modes || G2dWindowField<BYTE*>(window, 0x0c) - modes < 0x20)
        return FailG2dWindowInitialization(window);

    DWORD memoryOverride = 0;
    ReadG2dLegacyMemoryOverrideBoundary(window, &memoryOverride);
    DWORD caps = G2dWindowField<DWORD>(window, 0x158);
    DWORD kind = G2dWindowField<DWORD>(window, 0x290);
    if ((caps & 1) || (kind && kind < 7)) {
        G2dWindowField<BYTE>(window, 0x155) = 0;
        typedef const char* (__thiscall *ReadAdapterLabel)(void*);
        const char* label = G2dSlot<ReadAdapterLabel>(window, 0x1c)(window);
        ReportG2dUnsupportedAdapterBoundary(label, G2dWindowField<DWORD>(window, 0x6c4),
            G2dWindowField<DWORD>(window, 0x6c8));
        return FailG2dWindowInitialization(window);
    }

    DWORD vertex = G2dWindowField<DWORD>(window, 0x224);
    DWORD pixel = G2dWindowField<DWORD>(window, 0x22c);
    DWORD& shaderLevel = G2dWindowField<DWORD>(window, 0x80c);
    if (vertex >= 0xfffe0300u && pixel >= 0xffff0300u && (caps & 0x2000000) && g_g2dAllowShaderModel3)
        shaderLevel = 0x27;
    else if (vertex >= 0xfffe0200u && pixel >= 0xffff0200u && (caps & 0x2000000) && g_g2dAllowShaderModel2)
        shaderLevel = 0x1d;
    else if (vertex >= 0xfffe0101u && pixel >= 0xffff0101u)
        shaderLevel = 0x13;
    else {
        shaderLevel = 9;
        return FailG2dWindowInitialization(window);
    }
    DWORD& memory = G2dWindowField<DWORD>(window, 0x294);
    if (memoryOverride) memory = memoryOverride;
    if (!ReadG2dWindowAdapterIndex(window) && memory < 0xf00000)
        NotifyG2dLowGraphicsMemoryBoundary();
    G2dWindowField<BYTE>(window, 0xc9) = (caps & 0x800000) != 0 && memory >= 0x1800000 &&
        G2dWindowField<DWORD>(window, 0x1bc) >= 0x800 &&
        G2dWindowField<DWORD>(window, 0x1b8) >= 0x800;
    return 0;
}

// Nonzero prerequisite statuses propagate to the caller.
// FUNCTION: G2D 0x2068fc80
int InitializeG2dDxgiWindowSource(void* window)
{
    G2dSlot<G2dWordMethod>(window, 0x8c)(window, 0);
    int status = PrepareG2dDxgiWindowSource(window, NULL);
    if (status) return status;
    status = ConfigureG2dDxgiDeviceSource(window);
    if (status) return status;
    status = ConfigureG2dDxgiOutputSource(window, &G2dWindowField<DWORD>(window, 0x34));
    if (status) return status;

    typedef HRESULT (WINAPI *ReadDescriptor)(void*, void*);
    DWORD adapter[0x128 / sizeof(DWORD)];
    DWORD output[0x60 / sizeof(DWORD)];
    void* adapterInterface = G2dWindowField<void*>(window, 0xfc);
    void* outputInterface = G2dWindowField<void*>(window, 0x100);
    if (FAILED(G2dSlot<ReadDescriptor>(adapterInterface, 0x20)(adapterInterface, adapter)) ||
        FAILED(G2dSlot<ReadDescriptor>(outputInterface, 0x1c)(outputInterface, output))) return -1;
    G2dWindowField<DWORD>(window, 0x98) = output[0x58 / sizeof(DWORD)];
    RecordG2dDxgiAdapterLabelBoundary(window, reinterpret_cast<const WCHAR*>(adapter));
    status = EnumerateG2dDxgiModesBoundary(window);
    if (status) return status;
    DWORD count = CountG2dWindowModesBoundary(window);
    if (!count) return FailG2dWindowInitialization(window);

    G2dWindowField<BYTE>(window, 0xc9) = 1;
    DWORD modeFlags = 0;
    DWORD modeValue = 0;
    SelectG2dDxgiModeBoundary(window, count, &modeFlags, &modeValue);
    ApplyG2dWindowModeBoundary(window, modeFlags & ~1u, modeValue);
    FinishG2dDxgiWindowModeBoundary(window);
    RefreshG2dDxgiDeviceStateBoundary(window);
    PublishG2dDxgiWindowStateBoundary(window);
    return 0;
}
