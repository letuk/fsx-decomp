// Reconstruction from fsx.exe 0x010018e0; derived name is provisional.
#include <afxwin.h>
#include <afxole.h>
#include <stddef.h>

// VTABLE: FSX 0x01001458
class FSXMessageFilter : public COleMessageFilter {
public:
    FSXMessageFilter()
    {
        // Require installed headers to agree with original observed layout.
        C_ASSERT(sizeof(FSXMessageFilter) == 0x44 &&
                 offsetof(FSXMessageFilter, m_bEnableBusy) == 0x28 &&
                 offsetof(FSXMessageFilter, m_bEnableNotResponding) == 0x2c);
        EnableBusyDialog(FALSE);
        EnableNotRespondingDialog(FALSE);
    }
    // Original vtable +0x60 -> 0x010018d0: MOV EAX,1; RET 4.
    // FUNCTION: FSX 0x010018d0
    virtual BOOL OnMessagePending(const MSG*) { return TRUE; }
};

// SYNTHETIC: FSX 0x010018a0
// FSXMessageFilter::`scalar deleting destructor'

// FUNCTION: FSX 0x010018e0
BOOL InitializeOleAndMessageFilter()
{
    if (FAILED(CoInitialize(NULL)))
        return FALSE;
    if (FAILED(CoInitializeSecurity(NULL, -1, NULL, NULL,
        RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE,
        NULL, EOAC_NONE, NULL)))
        return FALSE;
    if (!AfxOleInit())
        return FALSE;
    CWinThread* thread = AfxGetThread();
    if (thread != NULL) {
        delete thread->m_pMessageFilter;
        thread->m_pMessageFilter = NULL;
        thread->m_pMessageFilter = new FSXMessageFilter;
        if (AfxGetThread()->m_pMessageFilter != NULL)
            return AfxGetThread()->m_pMessageFilter->Register();
    }
    return FALSE;
}
