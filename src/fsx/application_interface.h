#ifndef FSX_APPLICATION_INTERFACE_H
#define FSX_APPLICATION_INTERFACE_H
#include "error_callback.h"
// Reconstructed minimum vtable shape; not an original/complete class declaration.
typedef MSG* (WINAPI *CurrentMessageCallback)();
class Application {
public:
    virtual int Initialize(HINSTANCE instance, ULONG_PTR startupArgument, int startupMode,
                           ErrorCallback callback, HANDLE eventHandle) = 0;
    virtual void UnknownSlot04() = 0;
    virtual int RunMessageLoop(CurrentMessageCallback getCurrentMessage) = 0;
    virtual HWND GetWindowHandle(int windowId) = 0;
};
typedef Application* (__cdecl *GetApplicationFunc)();
extern GetApplicationFunc pfnGetApplication;
#endif


