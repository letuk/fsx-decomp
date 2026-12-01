// Comparison harness only. This is not FSX startup code.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "error_callback.h"

BOOL __stdcall CheckWindows51SP2OrLater();
BOOL __stdcall CheckWindows52SP1OrLater();
HRESULT CopyErrorText(char* destination, const char* source);
void RunFormatter(const char* format, const char* detail, unsigned int errorId);
volatile BOOL g_windows51Result;
volatile BOOL g_windows52Result;
volatile HRESULT g_copyStatus;

int main()
{
    char message[1024];
    g_windows51Result = CheckWindows51SP2OrLater();
    g_windows52Result = CheckWindows52SP1OrLater();
    g_copyStatus = CopyErrorText(message, GetCommandLineA());
    const char* format = (GetTickCount() & 1) ? "%s" : "Detail: %s";
    RunFormatter(format, GetCommandLineA(), GetLastError());
    return 0;
}
