extern "C" __declspec(dllimport) BOOL WINAPI IsDebuggerPresent();
DWORD g_mainWindowReportErrors; // 2020e0c0

// Profile phase of 2012205d, beginning at 20122332.
extern "C" BOOL __cdecl ReadMainWindowStartupProfile()
{
    g_mainWindowReportErrors = IsDebuggerPresent() ? 0 : 1;
    g_mainWindowReportErrors = GetPrivateProfileIntA(
        "MAIN", "ReportErrors", g_mainWindowReportErrors, g_configurationFile);
    if (!LoadLanguageModuleSourceBoundary()) return FALSE;

    g_idleUnthrottled = 1;
    g_panelMenuOptionNormal = GetPrivateProfileIntA(
        "MAIN", "HideMenuNormal", 0, g_configurationFile);
    g_panelMenuOptionAlternate = GetPrivateProfileIntA(
        "MAIN", "HideMenuFullscreen", 1, g_configurationFile);
    g_panelMenuOptionOverride = GetPrivateProfileIntA(
        "MAIN", "AlwaysHideMenuFullscreen", 0, g_configurationFile);
    g_cursorSuppressionEnabled = GetPrivateProfileIntA(
        "MAIN", "CursorAutoHide", 1, g_configurationFile);
    return TRUE;
}
