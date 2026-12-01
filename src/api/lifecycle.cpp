#include "application_boundary.h"
// Object-only reconstruction: dependencies deliberately remain undefined.
// They identify original functions; no substitute implementations are linked.
typedef int (__cdecl *ApplicationCallbackBoundary)();
extern int __cdecl ShutdownApplicationBody();
extern int __cdecl RunApplicationMessageLoopBody();
extern int __stdcall FilterApplicationException(unsigned long code, EXCEPTION_POINTERS* pointers);
extern CurrentMessageCallbackBoundary g_currentMessageCallback;
__declspec(dllexport) int __stdcall InvokeApplicationCallbackBoundary(ApplicationCallbackBoundary callback)
{
    __try {
        return callback();
    }
    __except (FilterApplicationException(GetExceptionCode(), GetExceptionInformation())) {
        return 0;
    }
}
int ApplicationBoundary::Shutdown()
{
    return InvokeApplicationCallbackBoundary(&ShutdownApplicationBody);
}
int ApplicationBoundary::RunMessageLoop(CurrentMessageCallbackBoundary callback)
{
    g_currentMessageCallback = callback;
    InvokeApplicationCallbackBoundary(&RunApplicationMessageLoopBody);
    return 0;
}

// Retain the prior outer-body COMDAT checks while adding the FDI dependency slice.
#include "fdi_stream_callbacks.cpp"
#include "initialize_boundary.cpp"
