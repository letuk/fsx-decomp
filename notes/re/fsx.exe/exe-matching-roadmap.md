# FSX EXE matching roadmap

## 2026-12-01 local CMake build (VC8 RTM, `cmake --preset vc8`)

The host build carries the original link profile and release packaging and
supersedes the VM golden as the working reference. reccmp: 52/52 functions
paired and aligned at their original addresses, 51 at 100.00 %, accuracy
99.99 %; reccmp-datacmp: 39 variables, no issues.

Whole-image comparison (`build/fsx.exe` against the original, both 0x29e000
bytes of image): headers, Rich header, section table, the initial `.data`
image, all `.bss` addresses, the complete `.rsrc` section (311 resources,
directory and data layout) and the debug record shape match. 785 file bytes
differ, plus the 9280-byte Authenticode signature that only the original has:

| Bytes | Location | Cause |
|---:|---|---|
| 4+4+17 | header timestamp, debug directory timestamp, RSDS GUID/age | link time; not reproducible from source |
| 2+5 | PE checksum, security directory entry | Microsoft Authenticode signature; not reproducible |
| ~1000 region | IAT initial values, import descriptors, hint/name table | name table follows selection order (see below) |
| 2+2+2+2 | IAT `0x010010f8`/`0x01001104`, thunks `0x010021ae`/`0x01002c3a` | MFC `#5230` and `#1207` swapped |
| 2 | `0x01001e0b` | ShowErrorMessage `TEST EAX,EAX` vs `CMP EAX,EBX` |

Build inputs (CMakeLists.txt, `fsx` target):

- `/GR-`; `/OPT:REF /OPT:ICF /OPT:NOWIN98 /FUNCTIONPADMIN:5 /BASE:0x01000000
  /STACK:0x40000,0x2000 /MERGE:.rdata=.text`, header flags and 5.2 versions.
  `/OPT:NOWIN98` gives the original 512-byte file alignment.
- `/PDBALTPATH:.\build\release\symbols\intermediate\fsx.pdb`: the 69-byte
  debug record reserves the original space before SafeSEH (codeview-gap.md).
- `src/fsx/function_order.txt` (`/ORDER`): application functions, CObject/ATL
  helpers and the 66 MFC thunks. The current-message callback has C linkage;
  with C++ external linkage LTCG emits the two dynamic initializers in the
  opposite order, and a `static` callback cannot be ordered. C stdcall names
  are written without the leading underscore (`GetCurrentMessage@0`).
- Libraries `atls.lib mfcs80.lib mfc80.lib msvcrt.lib` first: ATL getter pointer
  leads `.data`, all 32 CRT IAT slots and all 80 import thunk addresses match.
- `src/fsx/import_order.rsp`: 102 `/INCLUDE:__imp_...` lines (kernel32, MFC
  without AfxWinMain, three CRT imports) calibrated for the local linker. The
  linker applies a fixed positional permutation to the selection order when it
  assigns IAT slots, but writes the hint/name table in selection order. The
  file is the inverse of that permutation; IAT slots are right, the name table
  order is not. An original-order selection gives the opposite trade-off. The
  original has both in the same order, which these inputs cannot reproduce.
- LTCG orders `.bss` and the dynamic initializers by symbol name. The
  application object is named `theApp` (MFC wizard convention); with
  `g_fsxApp` the window and application objects swap.
- `_afxForceEXCLUDE` is defined in application_interface.cpp, so MFC's
  nolib.obj is not linked: the original Rich header has one native C++ library
  object fewer, and its unreferenced four-byte variable sits at `0x01004380`
  before the getter. This restores every `.bss` address and the `.data`
  virtual size 0x4a0.
- `src/fsx/fsx.rc`: version information as source; icons, cursors, Game
  Explorer data and manifests extracted at build time from the local original
  with scripts/extract-pe-resources.py (not committed). Statement order
  reproduces the original icon image numbering.
- Post-build packaging (`FSX_PACKAGE`, default ON):
  scripts/update-pe-resources.py rewrites `.rsrc` with
  BeginUpdateResource/EndUpdateResource. The original resource directories all
  have version 4.0, which the API writes and cvtres does not; the rewritten
  section is byte-identical. Then BinPlace 6.1.6920.0 from the WDK 7.1
  (scripts/setup-binplace.ps1) shortens the debug record to `fsx.pdb` with the
  40 zero bytes of the original and sets the checksum.

Checked and rejected on the host:

- VS2005 SP1 compiler and linker (14.00/8.00.50727.762, extracted with 7-Zip
  into a scratch directory, not installed): output identical to RTM except
  build metadata. SP1 is not needed for fsx.exe.
- Status-check forms for ShowErrorMessage: early return, bool flag, `int`,
  split direct-copy branch, shared status with and without `S_OK` initializer,
  a display helper (static and forced inline), inverted branch conditions
  (four forms), all 120 orders of the five
  local declarations. All keep `CMP EAX,EBX` or enlarge the difference.
- Renaming the ShowErrorMessage helper class and method (10 x 3 names) or the
  function itself (5 names): no change at `0x01001e0b`.
- Import name table versus IAT: the original also permutes msvcr80, user32
  and ole32 (name rank by IAT slot: msvcr80 identical to ours; user32
  `[1,2,0]`, ole32 `[1,0]`), but kernel32 is the identity. The local linker
  always reverses a leading group of kernel32 names (`[7,5,4,3,2,1,0,8,...,6]`
  with the current selection, `[2,1,0,4,...]` without any Windows selection),
  independent of selection content and position, `/ORDER`, ICF, function
  padding and the entry INCLUDE.
- Placing AfxWinMain's IAT slot: it is always assigned `0x010010f8`; dropping or
  moving neighbouring selections does not move it, and selecting it moves its
  thunk.
- Building without LTCG: most functions change.
- Public symbols: the Microsoft symbol server has no PDB for this image
  (`fsx.pdb/B08C0927413B4DA5BED4B287A2E2B7B21`, 2026-12-01: `fsx.pdb`,
  `fsx.pd_` and `file.ptr` return 404), so the original section contributions
  and link order are not available.
- Separate translation units for version checks, error box and OLE filter:
  `.rdata` grows by 16 bytes and InitializeOleAndMessageFilter changes.

## 2026-11-03 VM plan

Updated 2026-11-03. Scope: fsx.exe only; DLL implementation work is separate.
Original SHA256:
61FAE3F2B6F4338BB9D45FCC87A8FCAA1C56876088BFD9DD2BF950B1C5A57735.

Current golden: **41-rtm-mfc-support**. The synthetic 32-byte gap probe remains
optional and disabled. This current plan supersedes older chronological baseline
recommendations; historical evidence remains in topic files and CHANGELOG.md.

## Established status

Status: original PE/Ghidra evidence and actual compiled XP outputs at the stated
comparison scopes, not runtime-tested application equivalence.

- 18 application/helper/wrapper bodies, 1114 bytes, pass raw or individually
  target-normalized checks. Linked CRT/ATL identifications are reported separately.
- CRT startup/security/SEH/stack/exit/image helpers and ATL codepage bodies have
  independent body, target and selected data checks.
- All 137 import identities/hints and descriptor/module-block shapes match;
  entry ordering remains different. Imported data explains the two entries beyond
  Ghidra's 135 external function declarations.
- Selected literals/globals, token pointers and load-config/SafeSEH data pass.
- Image base, stack, selected PE flags/version fields, basename PDB record shape
  and non-resource section names/order/RVAs/raw extents match.

These are explicit scopes, not a whole-EXE percentage. Source names/layouts are
reconstructed. A normalized body match does not establish original addresses.

## Current execution order

User-requested continuation policy,2026-11-03: first consolidate a single
same-hash range coverage ledger for41, then choose the largest useful unchecked
code range or evidence-led InitInstance work. Defer layout/IAT polishing until
new evidence. See [the handoff](../handoffs/HANDOFF-20261103-coverage-and-code.md) for concrete
deliverables, limitations and a maximum of3 targeted trials per hypothesis.
This supersedes earlier chronological next-layout/toolchain suggestions.

## Remaining work packages

| ID | Work package | Evidence and next action | Completion criterion |
|---:|---|---|---|
|1|Function placement/order|Golden41 retains88 ordered application/ATL/MFC symbols and36 mapped runtime/framework symbols at uniform-32. Static CRT names reject /ORDER; entry INCLUDE fixes startup-member placement. All80 FF25 thunk identities, positions and immediate CC runs verified in40; see import-selection.md. Remaining range reconciliation and gap origin stay open.|Retain selected placement/body/alias gates; resolve remaining entries without claiming whole order matched|
|2|Import entry order|103 identities occupy different within-DLL positions (previously128). Direct INCLUDE trials worsen placement/order and are not adopted; investigate targeted member/contribution evidence.|Exact ordered identities/hints/initial ILT/IAT mapping and placement, not equal sets alone|
|3|Writable data placement|.data virtual1200 versus1184 (+16). RTM support-library directive removes4-byte common allocation;30 spans/1153 bytes retained,31 original/47 rebuilt bytes unassigned. Paired PDB contributions identify two small gaps; native-TU control improves size but fails initializer mapping. Next isolated contribution/toolchain evidence; see data-contribution-alignment.md.|Included storage and initial values accounted for; no unsupported original class-size inference|
|4|Residual application bodies|InitInstance769/777,246 instructions,43 differing nonbranch pairs. ShowErrorMessage437 bytes with two residual bytes. Choose source/TU/compiler-context trials from actual disassembly evidence.|Full body/reference equality, or precise documented remaining differences; token/CFG alignment alone insufficient|
|5|Complete range reconciliation|Combine all checks into one same-hash code/data/metadata coverage ledger and inspect uncovered ranges.|Every included range verified or assigned a precise open difference; selected checks not presented as exhaustive|

The IDs above identify work packages, not the current execution order. Start
with package5, then code work under package4 or an unchecked range it reveals.
Packages1–3 remain recorded residuals and are deferred pending new evidence.
No fixed number of builds, completion date or reliable match percentage follows
from current evidence. Historical compiler/release behavior may leave some bytes
unresolved, but useful experiments are not presently exhausted.

## Zero-gap investigation stays open

Original CodeView ends0x01001538, then40 zero bytes precede SafeSEH0x01001560.
Standard build41 has8 zero bytes and SafeSEH0x01001540. Current model has no defined data,
instructions, symbols or incoming references in that gap.

A synthetic32-byte .rdata$r object restores SafeSEH/RTC placement and .text virtual
size9654 with prior gates retained. It also reorders four SDK leaf symbols; a
uniform+32 code-shift claim is false. This is a diagnostic model, not recovered
original source or a proven release process. Default remains0; ordering41 is selected independently.
Retain it as a controlled alternative while investigating provenance; unknown
gap origin need not block independent function/import/data-order work.
See [codeview-gap.md](codeview-gap.md).

## Remaining body questions

InitInstance0x010019e0: register/scheduling and branch-encoding differences remain.
Its21-block CFG pairing/246-instruction count are not complete match evidence.
See [initinstance-matching.md](initinstance-matching.md).

ShowErrorMessage0x01001d30: offsets0xdb/0xdc retain original TEST EAX,EAX versus
rebuilt CMP EAX,EBX, with EBX zero. Prior trials have not resolved this. Revisit
with new source/TU/compiler evidence; avoid repeating blind permutations.
Consult [../SOURCES.md](../SOURCES.md) for provenance and historical limitations.

## Eventual completion target

Keep two goals distinct: independently verified body/data equality, and raw
image/file equality over explicitly defined included ranges. Resources are
outside the user's current reconstruction target. This does not automatically
exclude timestamps, PDB GUID, checksum/entry/size fields, certificate data or all
resource-related header effects. Define that final comparison policy explicitly
when consolidating the range ledger. No original signature/debug identity claim.

Inventory:212 model functions =77 internal+135 external;140 mixed-origin rows,
129 unassigned instructions/63 ranges. Executable section5168 instruction/3290
defined-data/1270 undefined bytes. Undefined bytes are00/CC, which can be zero
data. All80 raw FF25 thunks listed:29 complete stored functions,51 unassigned
listing instructions. These are classification counts, not matching percentages.

## Evidence map

Application/data: [app-lifecycle-matching.md](app-lifecycle-matching.md),
[app-dispatch-matching.md](app-dispatch-matching.md),
[exe-data-constants.md](exe-data-constants.md).
CRT/library: [crt-library-context.md](crt-library-context.md),
[full-crt-startup.md](full-crt-startup.md),
[runtime-remainders.md](runtime-remainders.md) and linked topic reports.
Layout/header: [pe-imports-and-directories.md](pe-imports-and-directories.md),
[image-base.md](image-base.md), [section-merge.md](section-merge.md),
[stack-header.md](stack-header.md), [pdb-path.md](pdb-path.md),
[pe-header-settings.md](pe-header-settings.md).

The roadmap itself changes no Ghidra database; build-default changes are recorded in the linked experiment topics and CHANGELOG.md.
Last recorded original save remains the gap-comment milestone.

2026-11-03 follow-up: [application-function-order.md](application-function-order.md)
records the measured ordering/default38. [build-environment-factors.md](build-environment-factors.md)
separates host OS from SDK/target/library/optimization and release factors.

2026-11-03: [extended-function-order.md](extended-function-order.md) extends that
result through callback, folded SDK leaves and ATL. It documents isolated linkage
and ICF controls;39 is selected,38 retained. Remaining runtime/library/import
selection order is now the next placement target.

2026-11-03: crt-selection-order.md supersedes39 with actual default40. Remaining CRT thunks/import order and data layout are open.

2026-11-03: import-selection.md closes all80 thunk placement/CC checks, corrects the stale remaining-thunk claim and records two unsuccessful IAT selection controls. Default40 retained. Next independent action: writable-data placement (+20); no blind INCLUDE permutations.

2026-11-03: mfc-support-library.md records actual default41, reducing data delta20->16 while preserving code/IAT comparisons. Original manifest dependencies were inspected for provenance; generated sidecar/resources remain unmatched.
# Current result: coverage and bounded code work (2026-11-03)

The baseline41 consolidation requested in the handoff is complete; see
[coverage-baseline41.md](coverage-baseline41.md). The explicit byte unions
supersede the earlier pending-reconciliation action below. No unchecked interval
overlaps an instruction in the retained model snapshot, so InitInstance was chosen.
One controlled source trial restored the original two-load order at01001c5d,
reducing differing nonbranch pairs43->41 with all regressions retained. The small
source change is accepted; the new EXE remains in its uniquely named run, while
archive41 and the coverage ledger remain immutable and hash-specific. See
[initinstance-matching.md](initinstance-matching.md#bounded-module-instance-local-trial-2026-11-03).
The successful one-trial question is closed. Remaining InitInstance scheduling
and branch layout require a new concrete hypothesis; layout/IAT polishing stays
deferred. No complete body/EXE/runtime equivalence claim.

