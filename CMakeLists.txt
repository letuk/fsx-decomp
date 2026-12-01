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

# Compiler options shared by the native COFF matching profile of the sim1 module.
set(SIM1_COMPILE_OPTIONS /nologo /W4 /O2 /Oy- /hotpatch /GS /Zi /Gy /GL- /fp:fast)

# sim1.dll: only the reconstructed functions. The image exists for function-level
# comparison with reccmp, so /OPT:NOREF keeps every function without an export or caller.
file(GLOB SIM1_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sim1/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sim1/*.h")
add_library(sim1 SHARED ${SIM1_SOURCES})
target_compile_options(sim1 PRIVATE ${SIM1_COMPILE_OPTIONS})
target_link_options(sim1 PRIVATE
    /NOLOGO /NOENTRY /DEBUG /INCREMENTAL:NO /OPT:NOREF /OPT:NOICF /MANIFEST:NO
    "/MAP:$<TARGET_FILE_DIR:sim1>/sim1.map")
target_link_libraries(sim1 PRIVATE api-import util-import)
set_target_properties(sim1 PROPERTIES PREFIX "" OUTPUT_NAME sim1)
reccmp_add_target(sim1 ID SIM1)

reccmp_configure()
