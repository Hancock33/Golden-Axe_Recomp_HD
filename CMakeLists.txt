# Golden Axe Recomp HD for desktop: Linux (GCC/Clang) and Windows (MinGW-w64).
# Android has its own project in android/native (see android/build_apk.sh).
#   cmake -S . -B build && cmake --build build --parallel
cmake_minimum_required(VERSION 3.16)
project(GoldenAxe C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
    message(FATAL_ERROR "MSVC is not supported (dirent.h, GNU C extensions). Use MinGW-w64.")
endif()

option(GA_OPENMP "Render with several threads (OpenMP)" ON)

find_package(SDL2 REQUIRED)

add_executable(goldenaxe
    src/core/vdp.c src/core/png.c src/core/objhd.c src/core/ga_smoke.c
    src/core/z80.c src/core/ym2612.c src/core/sn76489.c
    src/host/main_intro.c src/host/ga_menu.c src/host/ga_update.c src/host/ga_audio.c
    src/host/ga_touch.c src/host/ga_android.c
    src/decomp/ga_machine.c src/decomp/ga_boot.c src/decomp/ga_vdp_sys.c
    src/decomp/ga_vblank.c src/decomp/ga_nemesis.c src/decomp/ga_objects.c
    src/decomp/ga_stage.c src/decomp/ga_modes.c src/decomp/ga_mode5.c
    src/decomp/ga_mode8.c src/decomp/ga_mode_fim.c src/decomp/ga_mode_duel.c
    src/decomp/ga_sound.c)

# gnu11, not c11: the host uses POSIX functions that strict mode hides on Linux
set_target_properties(goldenaxe PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)

# the decompiled 68000 code expects SIGNED char, as on x86 (ARM defaults to unsigned)
target_compile_options(goldenaxe PRIVATE -fsigned-char -Wall -Wextra -Wno-unused-parameter)
# same optimization level as build.sh
string(REGEX REPLACE "-O3" "-O2" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")

# SDL2 packages export targets (recent) or only variables (old sdl2-config.cmake)
if(TARGET SDL2::SDL2main)
    target_link_libraries(goldenaxe PRIVATE SDL2::SDL2main)
endif()
if(TARGET SDL2::SDL2)
    target_link_libraries(goldenaxe PRIVATE SDL2::SDL2)
else()
    target_include_directories(goldenaxe PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(goldenaxe PRIVATE ${SDL2_LIBRARIES})
endif()

if(GA_OPENMP)
    find_package(OpenMP COMPONENTS C)
    if(OpenMP_C_FOUND)
        target_link_libraries(goldenaxe PRIVATE OpenMP::OpenMP_C)
    else()
        message(WARNING "OpenMP not found: rendering will use a single thread")
    endif()
endif()

if(WIN32)
    target_link_libraries(goldenaxe PRIVATE comdlg32)
    set_target_properties(goldenaxe PROPERTIES WIN32_EXECUTABLE ON)
    set(GA_HELPER windows/downloads.ps1)
else()
    target_link_libraries(goldenaxe PRIVATE m)
    set(GA_HELPER linux/downloads.py)
endif()

# the download helper is looked up next to the executable
get_filename_component(GA_HELPER_NAME ${GA_HELPER} NAME)
add_custom_command(TARGET goldenaxe POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/${GA_HELPER}" "$<TARGET_FILE_DIR:goldenaxe>/${GA_HELPER_NAME}")

include(GNUInstallDirs)
install(TARGETS goldenaxe RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(WIN32)
    install(FILES ${GA_HELPER} DESTINATION ${CMAKE_INSTALL_BINDIR})
else()
    install(FILES ${GA_HELPER} DESTINATION share/goldenaxe)
endif()
