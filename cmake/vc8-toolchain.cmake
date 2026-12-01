# CMake toolchain for the Visual C++ 2005 (VC8) x86 compiler extracted by scripts/setup-vc8.ps1.
# The include and library search paths replace what vcvars32.bat would put into INCLUDE and LIB.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86)

set(VC8_ROOT "${CMAKE_CURRENT_LIST_DIR}/../tools/vs2005/Program Files/Microsoft Visual Studio 8"
    CACHE PATH "Root of the extracted Visual Studio 2005 tree")
get_filename_component(VC8_ROOT "${VC8_ROOT}" ABSOLUTE)

set(VC8_VC "${VC8_ROOT}/Vc7")
if(NOT EXISTS "${VC8_VC}/bin/cl.exe")
    message(FATAL_ERROR "VC8 compiler not found under ${VC8_VC}. Run scripts/setup-vc8.ps1 first.")
endif()

set(CMAKE_C_COMPILER "${VC8_VC}/bin/cl.exe")
set(CMAKE_CXX_COMPILER "${VC8_VC}/bin/cl.exe")
set(CMAKE_LINKER "${VC8_VC}/bin/link.exe")
set(CMAKE_AR "${VC8_VC}/bin/lib.exe")
set(CMAKE_RC_COMPILER "${VC8_ROOT}/SDK/v2.0/Bin/rc.exe")
set(CMAKE_MT "${VC8_ROOT}/SDK/v2.0/Bin/mt.exe")

set(VC8_INCLUDE_DIRECTORIES
    "${VC8_VC}/include"
    "${VC8_VC}/atlmfc/include"
    "${VC8_VC}/PlatformSDK/Include")
set(CMAKE_C_STANDARD_INCLUDE_DIRECTORIES ${VC8_INCLUDE_DIRECTORIES})
set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES ${VC8_INCLUDE_DIRECTORIES})
set(CMAKE_RC_STANDARD_INCLUDE_DIRECTORIES ${VC8_INCLUDE_DIRECTORIES})

set(VC8_LIBPATH_FLAGS
    "/LIBPATH:\"${VC8_VC}/lib\" /LIBPATH:\"${VC8_VC}/atlmfc/lib\" /LIBPATH:\"${VC8_VC}/PlatformSDK/Lib\"")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${VC8_LIBPATH_FLAGS}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${VC8_LIBPATH_FLAGS}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${VC8_LIBPATH_FLAGS}")
