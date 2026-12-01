#ifndef FSX_LIBRARY_MSVC_H
#define FSX_LIBRARY_MSVC_H

// Statically linked VC8 CRT (msvcrt.lib) and MFC support (mfcs80.lib) functions
// in fsx.exe. They are not reconstructed; the build links them from the SDK
// libraries. The markers let reccmp pair them with the original so their bodies
// are compared and calls to them resolve by name.
//
// Addresses are the original entry points checked by
// scripts/compare-crt-selection.ps1. Import thunks into msvcr80.dll are not
// listed. In the original, _matherr and _setargv are folded to one address
// (0x010029cc); only _matherr is listed. __alloca_probe and _chkstk share
// 0x01002bb0; _chkstk is listed.
//
// reccmp pairs these by the procedure names in the rebuilt PDB (S_GPROC32 /
// S_LPROC32), which are the source names without the linker's leading
// underscore, not the decorated public names shown in the MAP file.
//
// The first group is header code that the compiler instantiates in the
// application translation unit: Platform SDK strsafe.h, MFC afx.h/afx.inl
// (CObject) and ATL atlconv.h. CObject::Dump is folded with CObject::Serialize
// at 0x01001ef0 by /OPT:ICF.

// LIBRARY: FSX 0x01001590
// StringCchPrintfA

// LIBRARY: FSX 0x01001600
// StringCopyWorkerA

// LIBRARY: FSX 0x01001ef0
// CObject::Serialize

// LIBRARY: FSX 0x01001f00
// CObject::AssertValid

// LIBRARY: FSX 0x01001f10
// CObject::operator delete

// LIBRARY: FSX 0x01001f1f
// ATL::_AtlGetThreadACPFake

// LIBRARY: FSX 0x01001f89
// ATL::_AtlGetThreadACPReal

// LIBRARY: FSX 0x01001f92
// ATL::_AtlGetThreadACPThunk

// LIBRARY: FSX 0x01002d16
// `dynamic initializer for '_afxInitAppState''

// LIBRARY: FSX 0x01002313
// pre_cpp_init

// LIBRARY: FSX 0x01002363
// __tmainCRTStartup

// LIBRARY: FSX 0x01002547
// pre_c_init

// LIBRARY: FSX 0x0100262e
// WinMainCRTStartup

// LIBRARY: FSX 0x0100263d
// __security_check_cookie

// LIBRARY: FSX 0x01002651
// _onexit

// LIBRARY: FSX 0x010026f5
// atexit

// LIBRARY: FSX 0x0100270c
// __SEH_prolog4_GS

// LIBRARY: FSX 0x01002754
// __SEH_epilog4_GS

// LIBRARY: FSX 0x01002768
// _except_handler4

// LIBRARY: FSX 0x01002790
// _alloca_probe_16

// LIBRARY: FSX 0x010027d9
// _RTC_Initialize

// LIBRARY: FSX 0x01002802
// _RTC_Terminate

// LIBRARY: FSX 0x01002840
// _ValidateImageBase

// LIBRARY: FSX 0x01002870
// _FindPESection

// LIBRARY: FSX 0x010028b7
// _IsNonwritableInCurrentImage

// LIBRARY: FSX 0x01002940
// __SEH_prolog4

// LIBRARY: FSX 0x01002985
// __SEH_epilog4

// LIBRARY: FSX 0x0100299e
// _setdefaultprecision

// LIBRARY: FSX 0x010029cc
// _matherr

// LIBRARY: FSX 0x010029d4
// __security_init_cookie

// LIBRARY: FSX 0x01002a6d
// __report_gsfailure

// LIBRARY: FSX 0x01002bb0
// _chkstk

// LIBRARY: FSX 0x01002c03
// WinMain

// LIBRARY: FSX 0x01002c0d
// AfxInitialize

// LIBRARY: FSX 0x01002c50
// _allmul

// Library data. Original addresses come from pairing the absolute operands of
// the identically placed CRT, ATL and MFC code in the original and rebuilt
// images; the names are the rebuilt PDB data symbols.

// GLOBAL: FSX 0x01001238
// __xc_a

// GLOBAL: FSX 0x0100124c
// __xc_z

// GLOBAL: FSX 0x01001250
// __xi_a

// GLOBAL: FSX 0x01001258
// __xi_z

// GLOBAL: FSX 0x010012d0
// GS_ExceptionPointers

// GLOBAL: FSX 0x0100156c
// __rtc_izz

// GLOBAL: FSX 0x01001574
// __rtc_tzz

// GLOBAL: FSX 0x01004000
// ATL::g_pfnGetThreadACP

// GLOBAL: FSX 0x01004004
// __security_cookie

// GLOBAL: FSX 0x01004008
// __security_cookie_complement

// GLOBAL: FSX 0x01004018
// __globallocalestatus

// GLOBAL: FSX 0x0100401c
// __defaultmatherr

// GLOBAL: FSX 0x01004024
// argc

// GLOBAL: FSX 0x01004028
// envp

// GLOBAL: FSX 0x0100402c
// argv

// GLOBAL: FSX 0x01004030
// managedapp

// GLOBAL: FSX 0x01004034
// argret

// GLOBAL: FSX 0x01004038
// startinfo

// GLOBAL: FSX 0x0100403c
// mainret

// GLOBAL: FSX 0x01004040
// has_cctor

// GLOBAL: FSX 0x01004044
// _dowildcard

// GLOBAL: FSX 0x01004048
// _newmode

// GLOBAL: FSX 0x0100404c
// _commode

// GLOBAL: FSX 0x01004050
// _fmode

// GLOBAL: FSX 0x01004058
// GS_ExceptionRecord

// GLOBAL: FSX 0x010040a8
// DebuggerWasPresent

// GLOBAL: FSX 0x010040b0
// GS_ContextRecord

// GLOBAL: FSX 0x0100437c
// _afxInitAppState

// GLOBAL: FSX 0x01004488
// _adjust_fdiv

// GLOBAL: FSX 0x0100448c
// __native_startup_state

// GLOBAL: FSX 0x01004490
// __native_startup_lock

// GLOBAL: FSX 0x01004494
// __onexitend

// GLOBAL: FSX 0x01004498
// __onexitbegin

// GLOBAL: FSX 0x0100449c
// __dyn_tls_init_callback

#endif // FSX_LIBRARY_MSVC_H
