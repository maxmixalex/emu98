# Configure with fxsdk build-fx, not the desktop emulator toolchain.
cmake_minimum_required(VERSION 3.15)
project(Emu98RomDump LANGUAGES C CXX ASM)
if(NOT "${FXSDK_PLATFORM_LONG}" STREQUAL "fx9860G")
    message(FATAL_ERROR "Use fxsdk build-fx for the SH4 GII companion")
endif()
include(GenerateG1A)
find_package(Gint 2.9 REQUIRED)
add_executable(emu98-rom-dump main.c mini_glyph.S)
target_compile_features(emu98-rom-dump PRIVATE c_std_11)
target_compile_options(emu98-rom-dump PRIVATE -Wall -Wextra -Werror -Os)
target_link_libraries(emu98-rom-dump PRIVATE Gint::Gint)
generate_g1a(TARGET emu98-rom-dump OUTPUT "E98DUMP.G1A" NAME "E98Dump"
    VERSION "00.05.0001" ICON "menu.png")
