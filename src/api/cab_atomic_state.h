#pragma once
#include <windows.h>

struct CabSlotAllocatorObserved {
    DWORD alignment;
    void* context;
    void* (__stdcall *allocate)(void*, DWORD);
    void (__stdcall *release)(void*, void*);
};

extern volatile signed char g_cabSlotAtomicMode;
extern "C" void* __stdcall AllocateCabSlotAlignedSource(CabSlotAllocatorObserved*, DWORD, void**, LONG*);
void InitializeCabSlotAtomicMode();
void FinishCabSlotMutation();
bool CompareExchangeCabPair(void* address, DWORD& low, DWORD& high, DWORD nextLow, DWORD nextHigh, BOOL locked);
