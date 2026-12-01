// Application getter resolved dynamically by the EXE startup implementation.
// Separate translation unit for organization; compiled with /GL by default.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "application_interface.h"

// MFC's afx.h forces the inclusion of nolib.obj (/include:__afxForceEXCLUDE),
// whose /disallowlib directives guard against mixing MFC library variants.
// Defining the symbol here satisfies that reference so nolib.obj is not linked.
// Evidence: the original Rich header counts one native C++ library object fewer
// than a build that links nolib.obj, and the original has an unreferenced
// four-byte variable in this unit's .bss contribution, directly before the getter.
// GLOBAL: FSX 0x01004380
extern "C" int _afxForceEXCLUDE;
int _afxForceEXCLUDE = 0;

// GLOBAL: FSX 0x01004384
GetApplicationFunc pfnGetApplication = 0;

// GLOBAL: FSX 0x010014c8
const char emptyErrorCaption[] = "";
