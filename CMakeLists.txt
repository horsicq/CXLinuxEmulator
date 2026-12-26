cmake_minimum_required(VERSION 3.21)
project(CXLinuxEmulator VERSION 0.1.0 LANGUAGES C)

include(CTest)
set(_cx_frontend_dir "${CMAKE_CURRENT_SOURCE_DIR}/dep/xxemul")
if(NOT EXISTS "${_cx_frontend_dir}/cmake/NativeFrontend.cmake")
    set(_cx_frontend_dir "${CMAKE_CURRENT_SOURCE_DIR}/../_mylibs/xxemul")
endif()
set(CX_EMULATOR_DIR "${_cx_frontend_dir}" CACHE PATH "Directory containing the shared CXEmulator front end")
unset(_cx_frontend_dir)
include("${CX_EMULATOR_DIR}/cmake/NativeFrontend.cmake")
cx_native_frontends(CXLinuxEmulator linux elf "x86,arm,mips,riscv,ppc,sparc")

if(BUILD_TESTING AND (NOT DEFINED XXEMUL_ARCHITECTURES OR
    XXEMUL_ARCHITECTURES STREQUAL "all" OR
    XXEMUL_ARCHITECTURES MATCHES "(^|[,;])arm($|[,;])"))
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME CXLinuxEmulator.ARMELF
            COMMAND "${Python3_EXECUTABLE}" -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_arm_elf_cli.py"
                "$<TARGET_FILE:CXLinuxEmulator>")
    endif()
endif()
