# Linux build of TestLogicimLib (BaseLib + TestLib + StandardLib + SupportLib +
# MicroprocessorLib + LogicimLib + TestLogicimLib).
#
# Builds 32-bit (-m32, needs g++-multilib) by default.  Add -DBASELIB_64=ON
# for a 64-bit build, in its own build directory:
#
#   cmake -S LogiCim/Tests/TestLogicimLib -B build/TestLogicimLib64 -G Ninja -DBASELIB_64=ON
#
#   cmake -S LogiCim/Tests/TestLogicimLib -B build/TestLogicimLib -G Ninja -DCMAKE_BUILD_TYPE=Debug
#   cmake --build build/TestLogicimLib
#   ctest --test-dir build/TestLogicimLib -V
#
# Add -DBASELIB_ASAN=ON for AddressSanitizer and LeakSanitizer.
#
# The targets are read from TestLogicimLib.sln (codaphela_solution): the libraries its GCC-x64 rows build, each one's
# sources from its .vcxproj, so Visual Studio stays the source of truth.  Building re-runs the configure step when the
# solution or a project changes.  Test directories can contain .cpp files that are test data, so never glob *.cpp to
# find sources.

cmake_minimum_required(VERSION 3.24)
project(TestLogicimLib CXX)


# This test is in the LogiCim repository (with LogicimLib and KicadImporterLib), which is beside CommonLibraries.
get_filename_component(LOGICIM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
get_filename_component(CODAPHELA_ROOT "${LOGICIM_ROOT}/.." ABSOLUTE)
set(COMMON_DIR "${CODAPHELA_ROOT}/CommonLibraries/Libraries")

include("${COMMON_DIR}/../CMake/Codaphela.cmake")

codaphela_options("${COMMON_DIR}" "${LOGICIM_ROOT}/Libraries")

codaphela_solution("${CMAKE_CURRENT_SOURCE_DIR}/TestLogicimLib.sln" TESTS TestLogicimLib)
