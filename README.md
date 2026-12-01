# Flight Simulator X Matching Decompilation

This project studies how Microsoft Flight Simulator X works by reconstructing
its native x86 code in C++. The goal is to rebuild `fsx.exe`, `api.dll`,
`sim1.dll`, and other modules to match the original binaries byte for byte.

The reference installation is **FSX Gold Edition with Acceleration**.
The local originals for the three modules above report file version
**`10.0.61637.0 (FSX-Xpack.20070926-1421)`**. Build and comparison scripts
use SHA-256 hashes to identify their reference inputs.

Work proceeds module by module. Current results cover individual functions,
code ranges, and data structures. A match for one scope does not establish
equivalence for an entire DLL or executable. See the
[current status](notes/re/STATUS.md) and [evidence notes](notes/re/SOURCES.md).

## Repository layout

```text
.
├── src/                  Reconstructed C++ and bounded experiments by module
├── notes/re/             Module findings, shared notes, provenance, and status
├── cmake/                VC8 toolchain file and reccmp CMake helpers
├── scripts/              Analysis, VM build, comparison, and regression scripts
├── tools/re-dashboard/   Local progress dashboard and its generator
├── tools/vs2005/         VC8 extracted from the VS2005 DVD image, ignored by Git
├── original/             Local reference binaries, ignored by Git
├── build/                Local CMake build output, ignored by Git
├── ghidra/               Local Ghidra project, ignored by Git
├── vm-share/             Local XP worker, build queue, and run results, ignored by Git
└── artifacts/            Local exports, comparison evidence, and backups, ignored by Git
```

## From disassembly to a match

1. Inspect the original disassembly and decompiler output alongside callers,
   referenced data, and imports. The project has used Ghidra for this work.
   Equivalent evidence from other tools is welcome.
2. Reconstruct the behavior in idiomatic C++ using C++98/C++03-era conventions
   and the observed ABI. Use period SDK headers, Windows APIs, and static
   library members where the binary evidence supports them.
3. Build on a Windows XP worker with the Visual Studio 2005 x86 compiler and
   linker. **Visual C++ 2005 RTM (VC8) is the leading candidate** for the
   original toolchain. The project also uses SP1 in comparison builds.
   The exact original tool and library revisions, flags, and link recipe
   remain open and may vary by module.
4. Compare the rebuilt output with the pinned original. Record exact byte
   matches and normalized matches separately. For a normalized match, validate
   each relocation or address difference against its intended target.
   Track native COFF results, linked PE results, and runtime verification
   separately. Preserve the build inputs, command, hashes, and remaining
   differences so another contributor can reproduce the comparison.

Builds use original binaries and development tools supplied locally. Choose
a module workflow from the [build and comparison guide](scripts/matching/README.md).
The [toolchain notes](notes/re/fsx.exe/build-environment-factors.md) describe
the evidence and open questions for `fsx.exe`.

## Local build and reccmp

Modules that have a reccmp target build on the host with Visual C++ 2005 RTM
(cl 14.00.50727.42) through CMake and Ninja. A DLL target links only the
reconstructed functions. `fsx.exe` is linked as a complete program with the
original link profile, function order and import selection (see
[the fsx.exe roadmap](notes/re/fsx.exe/exe-matching-roadmap.md)).
[reccmp](https://github.com/isledecomp/reccmp) then
compares every annotated function with the original. Every module with
reconstructed source has a target: `API`, `FE`, `FSX`, `G2D`, `GPS`, `SIM1` and
`SIMSCHEDULER`.

Requirements: CMake 3.20 or later, Ninja, [uv](https://docs.astral.sh/uv/),
the Visual Studio 2005 Professional DVD image at
`tools/en_vs_2005_pro_dvd.iso`, and the original binaries in `original/`.

One-time setup, from the repository root:

```powershell
./scripts/setup-vc8.ps1
./scripts/setup-reccmp.ps1
```

`setup-vc8.ps1` extracts the compiler into `tools/vs2005` with an
administrative MSI extraction. Nothing is installed. `setup-reccmp.ps1`
installs a pinned reccmp into `.venv` and writes `reccmp-user.yml` with the
paths of the originals.

Optional, for the release packaging of `fsx.exe` (7-Zip and the WDK 7.1 image
at `tools/GRMWDK_EN_7600_1.ISO`):

```powershell
./scripts/setup-binplace.ps1
```

It extracts BinPlace from the ISO into `tools/binplace` with 7-Zip; nothing is
installed. Without it, `fsx.exe` keeps its longer debug record. The `fsx.exe`
build also extracts the icons, cursors, Game Explorer data and manifests from
`original/fsx.exe` into `build/fsx-resources`; these assets are not part of
the repository.

Build and compare:

```powershell
cmake --preset vc8
cmake --build --preset vc8
```

Every build ends by comparing all targets with reccmp and writes HTML reports
to `build/reports`. Open `build/reports/index.html` for links to the reports
of all targets. Configure with `-DFSX_RECCMP_REPORTS=OFF` to skip this step.
`cmake --build --preset vc8 --target reccmp` then runs it on demand.

To compare a single target or inspect one function, run reccmp from `build`:

```powershell
cd build
../.venv/Scripts/python.exe ../scripts/reccmp-run.py reccmp --target SIM1
../.venv/Scripts/python.exe ../scripts/reccmp-run.py reccmp --target SIM1 --verbose 0x20c2c4e0
```

A run with `--target` also writes `reports/<TARGET>.html` unless `--html`
names another file or `--verbose` is set. `--all` compares every target.
`scripts/reccmp-run.py` runs any reccmp tool (`reccmp`, `datacmp`, `vtable`,
`stackcmp`, ...) with a fix for modules that export by ordinal only. reccmp
itself mishandles such export tables.

Annotate source with reccmp markers directly above each definition, such as
`// FUNCTION: SIM1 0x20c4f620` or `// GLOBAL: SIM1 0x20c7c180`. The target ID
comes from `reccmp-project.yml`. To add a module, add its target to
`reccmp-project.yml` and a `fsx_add_module` call to `CMakeLists.txt`, then
run `scripts/setup-reccmp.ps1` again.

Each module target uses the compiler profile of its XP worker builds; see
`CMakeLists.txt`. All of them link with `/OPT:NOREF`, so functions without
callers stay in the image. `api`, `g2d` and `simscheduler` still reference
functions and data that have no source yet. They link with
`/FORCE:UNRESOLVED`, and those references show up as differences in reccmp.
Functions that the original receives in registers through whole-program
optimization do not match in a native COFF profile. The XP worker workflow
remains the reference for linked and LTCG comparisons. The LTCG probes in
`src/simscheduler/probes` are not part of the build, so reccmp reports their
three functions as missing.

LLMs have assisted with analysis, source generation, and comparison tooling.
Match claims are backed by original listings, recorded builds, and comparator
results that contributors can review independently.

## Local dashboard

The dashboard is a simple offline view of progress by module. It uses local
inventories and comparison evidence to show function status, source locations,
and original and rebuilt listings where available. With those inputs in place,
run this from the repository root.

```sh
node tools/re-dashboard/generate.cjs
```

Open `tools/re-dashboard/dist/index.html` in a browser. The
[dashboard guide](tools/re-dashboard/README.md) describes its inputs and views.
Improvements to the dashboard and Git integration are welcome.

## Contributing

Contributions are welcome, including documented findings, cleaner
reconstructions, and reproducible build experiments. Keep each module-specific
commit focused on one module. Describe the function, data structure, build
change, or cleanup in the commit message. For matching work, record the
original address, build profile, verified scope, and discrepancies in the
relevant notes. Keep shared tooling changes in their own commits.

See the [project instructions](AGENTS.md) for evidence and build conventions.

## About this project

This is an independent educational project for learning how the software works.
It is unaffiliated with Microsoft. Original game files, proprietary toolchains,
and raw local analysis exports are kept outside Git. Use your own local copies
for analysis and builds.
