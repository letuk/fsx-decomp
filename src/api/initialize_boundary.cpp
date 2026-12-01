#include <fdi.h>
// fdi.h is the installed VC8 SDK contract. The implementation callbacks remain
// unresolved original dependencies, not synthetic implementations.
extern FNALLOC(FdiAllocateBoundary);
extern FNFREE(FdiFreeBoundary);
extern FNOPEN(FdiOpenBoundary);
extern UINT __cdecl FdiReadStreamBoundary(INT_PTR, void*, UINT);
extern UINT __cdecl FdiWriteStreamBoundary(INT_PTR, void*, UINT);
extern int __cdecl FdiCloseStreamBoundary(INT_PTR);
extern long __cdecl FdiSeekStreamBoundary(INT_PTR, long, int);
extern int __cdecl InitializeApplicationBodyBoundary();
extern HINSTANCE g_applicationInstanceBoundary;
extern UINT g_startupArgumentBoundary;
extern int g_startupModeBoundary;
extern void* g_errorCallbackBoundary;
extern int g_exceptionReportingEnabledBoundary;
extern HANDLE g_singleInstanceEventBoundary;
extern ERF g_fdiErrorBoundary;
extern HFDI g_fdiContextBoundary;
#include "callback_registry_boundary.h"
extern void __cdecl OnApplicationEventBoundary(ULONG_PTR, ULONG_PTR);
// Minimum observed owner: first DWORD points to a dynamic callback list.
// Native thiscall uses ECX; original optimized helper uses ESI. Do not hide that
// encoding/ABI residual behind relocation normalization.
extern CallbackRegistryOwnerBoundary g_initializeCallbackRegistryBoundary;
int ApplicationBoundary::Initialize(HINSTANCE instance, UINT startupArgument,
    int startupMode, void* errorCallback, HANDLE singleInstanceHandle)
{
    g_applicationInstanceBoundary = instance;
    g_startupArgumentBoundary = startupArgument;
    g_startupModeBoundary = startupMode;
    g_errorCallbackBoundary = errorCallback;
    g_exceptionReportingEnabledBoundary = 1;
    g_singleInstanceEventBoundary = singleInstanceHandle;
    g_fdiContextBoundary = FDICreate(&FdiAllocateBoundary, &FdiFreeBoundary,
        &FdiOpenBoundary, &FdiReadStreamBoundary, &FdiWriteStreamBoundary,
        &FdiCloseStreamBoundary, &FdiSeekStreamBoundary,
        1, &g_fdiErrorBoundary);
    int result = InvokeApplicationCallbackBoundary(&InitializeApplicationBodyBoundary);
    if (result != 0)
        g_initializeCallbackRegistryBoundary.Register(&OnApplicationEventBoundary, 0, 0, 0);
    return result;
}
