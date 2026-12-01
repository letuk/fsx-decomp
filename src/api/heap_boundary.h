#pragma once
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <malloc.h>
extern HANDLE g_privateHeap;
extern int g_heapInitialized;
extern int g_heapInitCallCount;
extern HINSTANCE g_errorResourceInstance;
extern char g_heapErrorText[260];
__declspec(dllexport) int __cdecl InitializeHeapManager();
__declspec(dllexport) int __stdcall AllocatePrivateHeapMemory(int failureMode, SIZE_T sizeBytes, void** outMemory, int zeroInitialize);
__declspec(dllexport) int __stdcall ReallocatePrivateHeapMemoryBoundary(int failureMode, SIZE_T sizeBytes, void** inOutMemory);
