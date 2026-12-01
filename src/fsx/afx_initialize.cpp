#include <afxwin.h>
#include <mbctype.h>
#include <stddef.h>

C_ASSERT(offsetof(AFX_MODULE_STATE, m_bDLL) == 0x14);
C_ASSERT(offsetof(AFX_MODULE_STATE, m_dwVersion) == 0x44);

// Reconstruction-only probe of the MFC library function AfxInitialize
// (mfcs80:appmodul.obj), original fsx.exe 0x01002c0d. The shipped EXE links the
// SDK version, which src/fsx/library_msvc.h marks for reccmp. This file is not
// part of the regular build; scripts/matching/start-search.ps1 compiles it for
// the linked-body probe described in notes/re/fsx.exe/fsx-mfc-initialize.md.
BOOL AFXAPI InitializeMfcModuleState(BOOL isDll, DWORD mfcVersion)
{
    AFX_MODULE_STATE* state = AfxGetModuleState();
    state->m_bDLL = static_cast<BYTE>(isDll);
    state->m_dwVersion = mfcVersion;
    if (!isDll)
        _setmbcp(_MB_CP_ANSI);
    return TRUE;
}
