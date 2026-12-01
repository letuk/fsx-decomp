#ifndef FSX_ERROR_CALLBACK_H
#define FSX_ERROR_CALLBACK_H
// Provisional machine-word argument 2; original API.DLL contract still open.
typedef DWORD (__stdcall *ErrorCallback)(UINT, ULONG_PTR, const char*,
                                             DWORD, WORD, HINSTANCE);
extern "C" DWORD __stdcall ShowErrorMessage(UINT, ULONG_PTR, const char*,
                                           DWORD, WORD, HINSTANCE);
extern const char emptyErrorCaption[];
void RetainErrorCallback(ErrorCallback callback);
#endif
