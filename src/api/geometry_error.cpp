#include <windows.h>
#include <stdarg.h>
extern "C" int __stdcall LoadSplashString(unsigned int, char*, int);
// Original formatter20120210 receives capacity in EDX plus cdecl stack varargs.
extern "C" void __cdecl FormatGeometryMessageSourceBoundary(
    char* output, unsigned int capacity, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    FormatMessageA(FORMAT_MESSAGE_FROM_STRING, format, 0, 0, output, capacity, &arguments);
    va_end(arguments);
}
extern "C" BOOL __stdcall OpenDisplaySettings(HWND, const char*, int, int, HANDLE*);
extern "C" unsigned int (__stdcall *g_initializationErrorCallback)(
    unsigned int, unsigned int, const char*, unsigned int, unsigned int, unsigned int);
extern "C" char g_initializationErrorText[];
extern "C" unsigned int g_initializationErrorContext;
extern "C" unsigned int __stdcall HandleGeometryError(unsigned int status)
{
    char message[512], format[512];
    unsigned int result = 1;
    switch (status) {
    case 0xb0001: LoadSplashString(0xf457, message, 512); break;
    case 0xb0002:
        LoadSplashString(0xf455, format, 512);
        FormatGeometryMessageSourceBoundary(message, 512, format, 1024, 720);
        break;
    default: return 0x80004005u;
    }
    if (g_initializationErrorCallback != NULL &&
        g_initializationErrorCallback(0, reinterpret_cast<unsigned int>(message),
            g_initializationErrorText, 4, 0x65, g_initializationErrorContext) == 6) {
        if (!OpenDisplaySettings(NULL, "desk.cpl desk,@Settings /Action", 1, 1, NULL))
            result = 0x80004005u;
    }
    return result;
}
