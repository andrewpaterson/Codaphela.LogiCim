# Linux build of LogiCim (BaseLib + StandardLib + SupportLib + InputLib +
# WindowLib + X11Lib + MicroprocessorLib + ThreadLib + LogicimLib + KicadImporterLib + LogiCim's window
# sources).
#
# 64-bit only: there is no 32-bit libX11 installed.  Needs libx11-dev.
#
# From the folder the LogiCim repository and CommonLibraries are in:
#
#   cmake -S LogiCim/LogiCim -B build/LogiCim -G Ninja -DCMAKE_BUILD_TYPE=Debug
#   cmake --build build/LogiCim
#   cd LogiCim/LogiCim/LogiCim && ../../../build/LogiCim/LogiCim
#
# Add -DBASELIB_ASAN=ON for AddressSanitizer and LeakSanitizer.
#
# The targets are read from LogiCim.sln (codaphela_solution): the libraries its GCC-x64 rows build, each one's sources
# from its .vcxproj, so Visual Studio stays the source of truth.  Building re-runs the configure step when the
# solution or a project changes.

cmake_minimum_required(VERSION 3.24)
project(LogiCim CXX)


# This solution is in the LogiCim repository (with LogicimLib and KicadImporterLib), which is beside CommonLibraries.
get_filename_component(LOGICIM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
get_filename_component(CODAPHELA_ROOT "${LOGICIM_ROOT}/.." ABSOLUTE)
set(COMMON_DIR "${CODAPHELA_ROOT}/CommonLibraries/Libraries")

include("${COMMON_DIR}/../CMake/Codaphela.cmake")

codaphela_options(ONLY_64 "${COMMON_DIR}" "${LOGICIM_ROOT}/Libraries")

codaphela_solution("${CMAKE_CURRENT_SOURCE_DIR}/LogiCim.sln" PROGRAMS LogiCim)
