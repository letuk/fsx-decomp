#include <windows.h>
// Reconstructed export264. Word meanings beyond the observed ABI provisional.
typedef unsigned int (__stdcall *InitializationErrorCallback)(
    unsigned int, unsigned int, const char*, unsigned int, unsigned int, unsigned int);
extern "C" InitializationErrorCallback g_initializationErrorCallback;
extern "C" char g_initializationErrorText[];
extern "C" unsigned int g_initializationErrorContext;
extern "C" unsigned int __stdcall ReportInitializationError(
    unsigned int errorCode, unsigned int detail, unsigned int argument)
{
    unsigned int result = 0;
    if (g_initializationErrorCallback != NULL)
        result = g_initializationErrorCallback(errorCode, detail,
            g_initializationErrorText, argument, 0x65,
            g_initializationErrorContext);
    return result;
}
