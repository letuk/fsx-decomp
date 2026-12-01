cmake_minimum_required(VERSION 3.20)

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/vc8-toolchain.cmake")
endif()

project(fsx-decomp LANGUAGES C CXX)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/reccmp.cmake")

if(NOT MSVC_VERSION EQUAL 1400)
    message(WARNING "Matching builds expect Visual C++ 2005 (MSVC_VERSION 1400), found ${MSVC_VERSION}")
endif()

# Every compiler and linker option of a matching target is spelled out on the target.
# Clear CMake's defaults (for example /EHsc and /Ob2) so they cannot change code generation.
foreach(lang C CXX)
    set(CMAKE_${lang}_FLAGS "")
    foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_${lang}_FLAGS_${config} "")
    endforeach()
endforeach()
foreach(kind SHARED EXE MODULE)
    foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        set(CMAKE_${kind}_LINKER_FLAGS_${config} "")
    endforeach()
endforeach()
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "")

# Import libraries for the original FSX modules that the reconstructed code calls by ordinal.
function(fsx_add_import_library TARGET DEF_FILE)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/imports/${TARGET}.lib")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${CMAKE_AR}" /NOLOGO /MACHINE:X86 "/DEF:${DEF_FILE}" "/OUT:${output}"
        DEPENDS "${DEF_FILE}"
        COMMENT "Creating import library ${TARGET}.lib"
        VERBATIM)
    add_custom_target(${TARGET}-imports DEPENDS "${output}")
    add_library(${TARGET}-import STATIC IMPORTED GLOBAL)
    set_target_properties(${TARGET}-import PROPERTIES IMPORTED_LOCATION "${output}")
    add_dependencies(${TARGET}-import ${TARGET}-imports)
endfunction()

fsx_add_import_library(api "${CMAKE_CURRENT_SOURCE_DIR}/src/imports/api.def")
fsx_add_import_library(util "${CMAKE_CURRENT_SOURCE_DIR}/src/imports/util.def")
fsx_add_import_library(multiplayer "${CMAKE_CURRENT_SOURCE_DIR}/src/imports/multiplayer.def")
fsx_add_import_library(panels "${CMAKE_CURRENT_SOURCE_DIR}/src/imports/panels.def")
fsx_add_import_library(simscheduler-api "${CMAKE_CURRENT_SOURCE_DIR}/src/imports/simscheduler-api.def")

# Options every matching module compiles with. Module profiles add or override options;
# for repeated options cl.exe uses the last one, and per-source options come last.
set(FSX_BASE_COMPILE_OPTIONS /nologo /W4 /O2 /hotpatch /GS /Zi)
set(FSX_BASE_LINK_OPTIONS /NOLOGO /DEBUG /INCREMENTAL:NO /OPT:NOICF /MANIFEST:NO)

# Adds a comparison image for one original module. The image contains only the
# reconstructed functions; /OPT:NOREF keeps functions that have no export or caller,
# so reccmp can compare each of them with the original.
#
#   fsx_add_module(<target> ID <reccmp id> SOURCES <files...>
#                  [EXECUTABLE] [OPTIONS <cl options...>] [LINK_OPTIONS <link options...>]
#                  [LIBRARIES <libraries...>] [ALLOW_UNRESOLVED])
#
# ALLOW_UNRESOLVED links with /FORCE:UNRESOLVED for modules whose reconstructed code still
# calls functions or reads data that have no source yet. Those references resolve to zero
# in the image, and reccmp reports them as differences until the targets are reconstructed.
function(fsx_add_module TARGET)
    cmake_parse_arguments(ARG "EXECUTABLE;ALLOW_UNRESOLVED" "ID" "SOURCES;OPTIONS;LINK_OPTIONS;LIBRARIES" ${ARGN})
    if(ARG_EXECUTABLE)
        add_executable(${TARGET} ${ARG_SOURCES})
    else()
        add_library(${TARGET} SHARED ${ARG_SOURCES})
        target_link_options(${TARGET} PRIVATE /NOENTRY)
        set_target_properties(${TARGET} PROPERTIES PREFIX "")
    endif()
    target_compile_options(${TARGET} PRIVATE ${FSX_BASE_COMPILE_OPTIONS} ${ARG_OPTIONS})
    target_link_options(${TARGET} PRIVATE ${FSX_BASE_LINK_OPTIONS} /OPT:NOREF ${ARG_LINK_OPTIONS}
        "/MAP:$<TARGET_FILE_DIR:${TARGET}>/${TARGET}.map")
    target_link_libraries(${TARGET} PRIVATE ${ARG_LIBRARIES})
    if(ARG_ALLOW_UNRESOLVED)
        target_link_options(${TARGET} PRIVATE /FORCE:UNRESOLVED /IGNORE:4006,4088)
    endif()
    reccmp_add_target(${TARGET} ID ${ARG_ID})
endfunction()

set(SRC "${CMAKE_CURRENT_SOURCE_DIR}/src")

# api.dll: factory_boundary.cpp is the broad translation unit that includes most of the
# reconstructed sources; the remaining top-level units are listed beside it. The original
# links the cabinet decompressor statically from the SDK's fdi.lib.
fsx_add_module(api ID API
    SOURCES
        ${SRC}/api/factory_boundary.cpp
        ${SRC}/api/callback_registry.cpp
        ${SRC}/api/construction_default_copies.cpp
        ${SRC}/api/heap.cpp
        ${SRC}/api/heap_state.cpp
        ${SRC}/api/resolved_path_copy.cpp
        ${SRC}/api/window_state.cpp
    OPTIONS /Oy- /Gy /GL- /GR-
    LIBRARIES fdi.lib ws2_32.lib shlwapi.lib winmm.lib version.lib imm32.lib wintrust.lib crypt32.lib
    ALLOW_UNRESOLVED)
set_source_files_properties(${SRC}/api/callback_registry.cpp PROPERTIES COMPILE_OPTIONS /GR)

# fe.dll: the magnetic grid is a native COFF unit; the variation code needs LTCG.
fsx_add_module(fe ID FE
    SOURCES ${SRC}/fe/magnetic_grid.cpp ${SRC}/fe/magnetic_variation.cpp
    OPTIONS /Oy- /Gy /GL-
    LINK_OPTIONS /LTCG)
set_source_files_properties(${SRC}/fe/magnetic_variation.cpp PROPERTIES
    COMPILE_OPTIONS "/GL;/fp:fast;/QIfist")

# fsx.exe: MFC application startup. startup_context.cpp includes the version checks,
# the error message box and the OLE message filter; afx_initialize.cpp holds the MFC
# module state initialization.
fsx_add_module(fsx ID FSX EXECUTABLE
    SOURCES ${SRC}/fsx/startup_context.cpp ${SRC}/fsx/application_interface.cpp ${SRC}/fsx/afx_initialize.cpp
    OPTIONS /Oy- /GL
    LINK_OPTIONS /LTCG /SUBSYSTEM:WINDOWS
    LIBRARIES kernel32.lib user32.lib ole32.lib)
target_compile_definitions(fsx PRIVATE _AFXDLL)
set_source_files_properties(${SRC}/fsx/startup_context.cpp PROPERTIES COMPILE_OPTIONS /EHsc)

# g2d.dll: controller_transition.cpp includes the window and DXGI headers.
fsx_add_module(g2d ID G2D
    SOURCES ${SRC}/g2d/controller_transition.cpp
    OPTIONS /Oy- /Gy /GL- /EHsc
    ALLOW_UNRESOLVED)

# gps.dll
fsx_add_module(gps ID GPS
    SOURCES ${SRC}/gps/registration.cpp ${SRC}/gps/module_data.cpp
    OPTIONS /Oy- /Gy /GL- /EHs /GR-
    LIBRARIES api-import multiplayer-import panels-import)

# simscheduler.dll: the scheduler object is compiled with frame pointer omission.
# MATCH_UNWIND_HELPERS compiles the annotated unwind helper definitions.
fsx_add_module(simscheduler ID SIMSCHEDULER
    SOURCES
        ${SRC}/simscheduler/scheduler_object.cpp
        ${SRC}/simscheduler/scheduler_object_accessors.cpp
        ${SRC}/simscheduler/scheduler_dll_startup.cpp
    OPTIONS /Oy- /Gy /GL- /EHs /GR-
    LIBRARIES simscheduler-api-import
    ALLOW_UNRESOLVED)
set_source_files_properties(${SRC}/simscheduler/scheduler_object.cpp PROPERTIES
    COMPILE_OPTIONS /Oy COMPILE_DEFINITIONS MATCH_UNWIND_HELPERS)

# sim1.dll: native COFF matching profile.
file(GLOB SIM1_SOURCES CONFIGURE_DEPENDS "${SRC}/sim1/*.cpp" "${SRC}/sim1/*.h")
fsx_add_module(sim1 ID SIM1
    SOURCES ${SIM1_SOURCES}
    OPTIONS /Oy- /Gy /GL- /fp:fast
    LIBRARIES api-import util-import)

reccmp_configure()

# Compare every target with reccmp after each build and write HTML reports to
# build/reports (index.html links the per-target reports). Turn off with
# -DFSX_RECCMP_REPORTS=OFF; the reccmp target stays available to run it on demand.
option(FSX_RECCMP_REPORTS "Run reccmp and write HTML reports as part of every build" ON)
set(FSX_RECCMP_PYTHON "${CMAKE_CURRENT_SOURCE_DIR}/.venv/Scripts/python.exe"
    CACHE FILEPATH "Python interpreter with reccmp installed (see scripts/setup-reccmp.ps1)")
if(EXISTS "${FSX_RECCMP_PYTHON}")
    get_property(reccmp_targets GLOBAL PROPERTY RECCMP_TARGETS)
    if(FSX_RECCMP_REPORTS)
        set(reccmp_all ALL)
    endif()
    add_custom_target(reccmp ${reccmp_all}
        COMMAND "${FSX_RECCMP_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/reccmp-run.py"
            reccmp --all --silent
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
        COMMENT "Comparing all targets with reccmp; reports in ${CMAKE_BINARY_DIR}/reports"
        USES_TERMINAL
        VERBATIM)
    add_dependencies(reccmp ${reccmp_targets})
else()
    message(STATUS "reccmp reports disabled: ${FSX_RECCMP_PYTHON} not found (run scripts/setup-reccmp.ps1)")
endif()
