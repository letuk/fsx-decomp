#include "window_controller.h"
#include <stddef.h>
#include <string.h>

// Observed fields starting at controller +0x38.
struct ControllerModeState {
    BYTE modeCallbacksEnabled;
    BYTE clipRefreshEnabled;
    BYTE clipRefreshOverride;
    BYTE hasVisibleWindow;
    BYTE unknown3c[8];
    int mode;
    LONG dialogModeCount;
};
C_ASSERT(offsetof(ControllerModeState, mode) == 0xc);
C_ASSERT(offsetof(ControllerModeState, dialogModeCount) == 0x10);

static ControllerModeState& ReadControllerModeState(IdleControllerBoundary* controller)
{
    return *reinterpret_cast<ControllerModeState*>(reinterpret_cast<BYTE*>(controller) + 0x38);
}

// API IAT 200e1338, g2d.dll ordinal 4. This is an external source boundary.
extern "C" void* __cdecl GetGraphicsControllerSource();
extern "C" void __cdecl RefreshControllerClipRegionsSource(); // 2011d836

// 20125b54, slot +0x14. Import lookup is short-circuited on byte +0x39.
bool IdleControllerBoundary::QueryClipRegionRefresh()
{
    ControllerModeState& state = ReadControllerModeState(this);
    return state.clipRefreshEnabled != 0 && GetGraphicsControllerSource() != NULL &&
        (state.clipRefreshOverride != 0 || state.modeCallbacksEnabled == 0);
}

// 201251ba. The original checks the output from GetClassNameA without
// separately checking that call's status.
extern "C" BOOL CALLBACK FindVisibleFloatingWindow(HWND window, LPARAM context)
{
    char name[260];
    GetClassNameA(window, name, 256);
    if (_stricmp(name, "FS98FLOAT") != 0) return TRUE;
    HDC dc = GetDCEx(window, NULL, DCX_CACHE);
    RECT bounds;
    int clip = GetClipBox(dc, &bounds);
    ReleaseDC(window, dc);
    if (clip == NULLREGION) return TRUE;
    *reinterpret_cast<int*>(context) = 1;
    return FALSE;
}

// 20126096, slot +0x18. A clip result other than NULLREGION is treated
// as visible, including the zero error result.
bool IdleControllerBoundary::RefreshVisibleWindows()
{
    HWND window = *reinterpret_cast<HWND*>(reinterpret_cast<BYTE*>(this) + 4);
    HDC dc = GetDCEx(window, NULL, DCX_CACHE);
    RECT bounds;
    bool visible = GetClipBox(dc, &bounds) != NULLREGION;
    ReleaseDC(window, dc);
    if (QueryClipRegionRefresh()) RefreshControllerClipRegionsSource();
    if (!visible) {
        int found = 0;
        EnumThreadWindows(GetCurrentThreadId(), FindVisibleFloatingWindow,
            reinterpret_cast<LPARAM>(&found));
        visible = found != 0;
    }
    ReadControllerModeState(this).hasVisibleWindow = visible;
    return visible;
}

// 20125b7f, slot +0x2c. Mode one counts enables. Mode two overrides the
// current mode and falls back to the mode-one count on disable.
void IdleControllerBoundary::SetDialogMode(unsigned int mode, bool enabled)
{
    if (mode == 0 || mode > 2) return;
    ControllerModeState& state = ReadControllerModeState(this);
    int nextMode = state.mode;
    if (enabled) {
        if (mode == 1) {
            state.dialogModeCount = static_cast<LONG>(static_cast<DWORD>(state.dialogModeCount) + 1);
            if (nextMode == 0) nextMode = 1;
        } else if (nextMode < 2) {
            nextMode = 2;
        }
    } else if (mode == 1) {
        if (state.dialogModeCount > 0 && --state.dialogModeCount == 0 && nextMode == 1)
            nextMode = 0;
    } else {
        nextMode = state.dialogModeCount != 0;
    }
    if (nextMode == state.mode) return;
    state.mode = nextMode;
    if (state.modeCallbacksEnabled != 0) {
        RefreshVisibleWindows();
        void* graphics = GetGraphicsControllerSource();
        typedef void (__thiscall *NotifyGraphicsMode)(void*);
        void** table = *static_cast<void***>(graphics);
        reinterpret_cast<NotifyGraphicsMode>(table[0x38 / sizeof(void*)])(graphics);
    }
}
