// Reconstructed MFC application startup for fsx.exe.
// The linked InitInstance comparison uses the module matching profile.
#define _WIN32_WINNT 0x0501
#include <afxwin.h>
#include <afxdisp.h>
#include <stdlib.h>
#include "application_interface.h"
#include "version_checks.cpp"

BOOL InitializeOleAndMessageFilter();

// VTABLE: FSX 0x01001398
class FSXApp : public CWinApp {
public:
    FSXApp();
    virtual ~FSXApp()
    {
        if (singleInstanceEvent != NULL) {
            CloseHandle(singleInstanceEvent);
            singleInstanceEvent = NULL;
        }
    }
    virtual BOOL InitInstance();
    virtual int ExitInstance();
    virtual int Run();
    HANDLE singleInstanceEvent;
    DECLARE_MESSAGE_MAP()

private:
    static BOOL HasRequiredD3DXVersion(HMODULE module, const char* exportName);
};
// SYNTHETIC: FSX 0x010016d0
// FSXApp::`scalar deleting destructor'

// FUNCTION: FSX 0x01001650
// FSXApp::GetMessageMap

BEGIN_MESSAGE_MAP(FSXApp, CWinApp)
END_MESSAGE_MAP()

// FUNCTION: FSX 0x01001660
inline FSXApp::FSXApp() : singleInstanceEvent(NULL)
{
    // STRING: FSX 0x010012f8
    singleInstanceEvent = CreateEventA(NULL, FALSE, FALSE, "FS98MAIN");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(singleInstanceEvent);
        singleInstanceEvent = NULL;
    }
}

// Original CRT XCU table constructs the window before the application.
// This order also determines their reverse atexit destruction order.
// The names are reconstructions. LTCG orders these objects and their
// initializers by symbol name: theApp (the MFC wizard's name for the
// application object) reproduces the original placement, g_fsxApp swaps it.
// GLOBAL: FSX 0x01004388
CWnd g_mainWindow;
// GLOBAL: FSX 0x010043e0
FSXApp theApp;

// SYNTHETIC: FSX 0x01002ce0
// `dynamic initializer for 'g_mainWindow''

// SYNTHETIC: FSX 0x01002d00
// `dynamic initializer for 'theApp''

// SYNTHETIC: FSX 0x01002d40
// `dynamic atexit destructor for 'g_mainWindow''

// SYNTHETIC: FSX 0x01002d50
// `dynamic atexit destructor for 'theApp''

// Current-message callback passed to API.DLL. C linkage keeps it orderable by
// /ORDER; the body is a tail jump to the MFC import.
// FUNCTION: FSX 0x01001cf0
extern "C" MSG* WINAPI GetCurrentMessage()
{
    return AfxGetCurrentMessage();
}

// FUNCTION: FSX 0x01001d00
int FSXApp::Run()
{
    pfnGetApplication()->RunMessageLoop(&GetCurrentMessage);
    return ExitInstance();
}

// FUNCTION: FSX 0x01001720
int FSXApp::ExitInstance()
{
    if (theApp.m_pMainWnd != NULL) {
        theApp.m_pMainWnd->Detach();
        theApp.m_pMainWnd = NULL;
    }
    if (pfnGetApplication != NULL)
        pfnGetApplication()->UnknownSlot04();
    return CWinApp::ExitInstance();
}

// Reconstruction-only helper for the D3DX version check in InitInstance.
BOOL FSXApp::HasRequiredD3DXVersion(HMODULE module, const char* exportName)
{
    typedef BOOL (WINAPI *CheckVersionProc)(UINT, UINT);
    if (module == NULL)
        return FALSE;
    CheckVersionProc checkVersion = reinterpret_cast<CheckVersionProc>(
        GetProcAddress(module, exportName));
    const UINT d3dSdkVersion = 32;
    const UINT d3dxSdkVersion = 34;
    return checkVersion != NULL && checkVersion(d3dSdkVersion, d3dxSdkVersion);
}

// FUNCTION: FSX 0x010019e0
BOOL FSXApp::InitInstance()
{
    AfxEnableControlContainer();
    // STRING: FSX 0x01001304
    HMODULE language = LoadLibraryA("language.dll");
    if (!CheckWindows51SP2OrLater() && !CheckWindows52SP1OrLater()) {
        ShowErrorMessage(0x17, 0, emptyErrorCaption, 0, 0x65, language);
        return FALSE;
    }

    // STRING: FSX 0x01001314
    HMODULE d3dx = LoadLibraryA("D3DX9_34.DLL");
    // STRING: FSX 0x01001324
    if (!HasRequiredD3DXVersion(d3dx, "D3DXCheckVersion")) {
        ShowErrorMessage(0x10, 0, emptyErrorCaption, 0, 0x65, language);
        return FALSE;
    }
    FreeLibrary(d3dx);

    char drive[_MAX_DRIVE];
    char directory[_MAX_DIR];
    char exeDirectory[MAX_PATH] = "";
    char exePath[MAX_PATH] = "";
    if (GetModuleFileNameA(GetModuleHandleA(NULL), exePath, _countof(exePath) - 1) != 0) {
        _splitpath_s(exePath, drive, _countof(drive), directory, _countof(directory),
                     NULL, 0, NULL, 0);
        _makepath_s(exeDirectory, _countof(exeDirectory), drive, directory, NULL, NULL);
    }

    char manifestPath[MAX_PATH] = "";
    // STRING: FSX 0x01001338
    _makepath_s(manifestPath, _countof(manifestPath), NULL, exeDirectory, "msxml4.manifest", NULL);
    ACTCTXA context = { 0 };
    context.cbSize = sizeof(context);
    context.lpSource = manifestPath;
    HANDLE activation = CreateActCtxA(&context);
    if (activation != INVALID_HANDLE_VALUE) {
        ReleaseActCtx(activation);

        char apiDllPath[MAX_PATH] = "";
        // STRING: FSX 0x01001348
        _makepath_s(apiDllPath, _countof(apiDllPath), NULL, exeDirectory, "API.DLL", NULL);
        HMODULE api = LoadLibraryA(apiDllPath);
        if (api != NULL)
            // STRING: FSX 0x01001350
            pfnGetApplication = reinterpret_cast<GetApplicationFunc>(GetProcAddress(api, "GetApplication"));
        if (pfnGetApplication == NULL) {
            ShowErrorMessage(0x18, 0, emptyErrorCaption, 0, 0x65, language);
            return FALSE;
        }
        BOOL oleInitialized = InitializeOleAndMessageFilter();
        if (oleInitialized == FALSE) {
            // STRING: FSX 0x01001360
            ShowErrorMessage(0x1c, reinterpret_cast<ULONG_PTR>("Unable to install message filter"),
                             emptyErrorCaption, 0, 0x65, NULL);
            return oleInitialized;
        }

        Application* application = pfnGetApplication();
        HINSTANCE currentInstance = AfxGetModuleState()->m_hCurrentInstanceHandle;
        BOOL startupResult = application->Initialize(currentInstance, static_cast<ULONG_PTR>(m_nCmdShow),
                                                    1, &ShowErrorMessage, singleInstanceEvent);
        if (startupResult != 0) {
            theApp.m_pMainWnd = &g_mainWindow;
            HWND window = pfnGetApplication()->GetWindowHandle(0);
            theApp.m_pMainWnd->Attach(window);
        }
        return startupResult;
    }
    ShowErrorMessage(0x19, 0, emptyErrorCaption, 0, 0x65, language);
    return FALSE;
}

// The error message box and the OLE message filter are compiled in this
// translation unit, like the version checks included above. Built as separate
// /GL translation units they enlarge .rdata by 16 bytes and change the code of
// InitializeOleAndMessageFilter, so the single unit is kept. It is not proof of
// the original file boundaries.
#include "show_error_message.cpp"
#include "ole_message_filter.cpp"








