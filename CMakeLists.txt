#
#  CMakeLists.txt
#
#  Copyright 2016 Dale Whinham
#
#  This file is part of MilkyTracker.
#
#  MilkyTracker is free software: you can redistribute it and/or modify
#  it under the terms of the GNU General Public License as published by
#  the Free Software Foundation, either version 3 of the License, or
#  (at your option) any later version.
#
#  MilkyTracker is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
#  You should have received a copy of the GNU General Public License
#  along with MilkyTracker.  If not, see <http://www.gnu.org/licenses/>.
#

cmake_minimum_required(VERSION 3.10)

# Additional CMake modules
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

# Preserve the two-digit minor and patch in MilkyTracker's version.
if(POLICY CMP0096)
    cmake_policy(SET CMP0096 NEW)
endif()
set(VER_X  1)
set(VER_YY 05)
set(VER_ZZ 01)
set(VER_FULL "${VER_X}.${VER_YY}.${VER_ZZ}")
project(MilkyTracker VERSION ${VER_FULL} LANGUAGES C CXX ASM)

# WarpOS cross toolchains may also advertise the host AmigaOS 3 SDK.
option(WARPOS "Target WarpOS PPC with the supplied SDL2 toolchain" OFF)
if(WARPOS)
    set(AMIGA ON)
    set(AMIGAOS3 OFF)
    add_definitions(-DWARPOS)
endif()

# Set C++ standard to C++11
set(CMAKE_CXX_STANDARD 11)
if(NOT AMIGAOS4)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

# Enable IDE solution folders
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Export Compile commands for VSCode
add_definitions(-DCMAKE_EXPORT_COMPILE_COMMANDS=ON)

# Enable tracker-specific functions in MilkyPlay
add_definitions(-DMILKYTRACKER)

# Adhere to GNU filesystem layout conventions
include(GNUInstallDirs)
if(AMIGA OR AROS)
    install(FILES docs/OpenMPT-LICENSE.txt docs/Amiga.md DESTINATION Docs)
else()
    install(FILES docs/OpenMPT-LICENSE.txt DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()

option(SYNTH "Include milkysynths" ON)
if(SYNTH)
	add_definitions(-DSYNTH)
endif()

# Force SDL if requested
option(FORCESDL "Force SDL instead of native" OFF)
if(FORCESDL)
    unset(APPLE)
    unset(WIN32)
    add_definitions(-D__FORCE_SDL_AUDIO__)
endif()

# Lowercase project name for binaries and packaging
string(TOLOWER ${PROJECT_NAME} PROJECT_NAME_LOWER)
string(TOLOWER ${CMAKE_SYSTEM_NAME} SYSTEM_NAME_LOWER)

# Build date Information
string(TIMESTAMP VER_YEAR "%Y")
string(TIMESTAMP VER_MONTH "%m")
string(TIMESTAMP VER_DAY "%d")
string(REGEX REPLACE "^0+" "" VER_MONTH "${VER_MONTH}")
string(REGEX REPLACE "^0+" "" VER_DAY "${VER_DAY}")

if(AMIGAOS3)
    option(AMIGA_LINK "Build the Ableton Link clock receiver" ON)
    option(AMIGA_CAMD "Build MIDI support for camd.library" ON)
elseif(AMIGAOS4 OR MORPHOS)
    option(AMIGA_FETCH_PPC_SDK "Fetch the OS4 MUI or MorphOS SDL2 SDK with CPM" OFF)
endif()

# Source archives have no Git metadata for get_verstring().
set(AMIGA_VERSTRING "$VER: MilkyTracker ${VER_X}.${VER_YY} (${VER_DAY}.${VER_MONTH}.${VER_YEAR})")
if(AMIGAOS3 OR AMIGAOS4 OR MORPHOS)
    # Give the shared license target a destination without moving tracker.
    if(DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        include(CPM-init)
    else()
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
        include(CPM-init)
        unset(CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    endif()

    # The static zlib in some SDKs was built for a different C runtime.
    option(AMIGA_BUILD_ZLIB "Build static zlib with the tracker toolchain" OFF)
    if(AMIGA_BUILD_ZLIB AND NOT AMIGA_FRONTEND STREQUAL "GADTOOLS")
        CPMGetPackage(AmigaZlib)
        if(AMIGAOS3 AND M68K_CRT STREQUAL "newlib")
            target_compile_options(zlibstatic PRIVATE
                -include "${PROJECT_SOURCE_DIR}/platforms/m68k-amigaos/zlib-newlib.h")
        endif()
    endif()

    if(AMIGA_FETCH_PPC_SDK AND AMIGAOS4)
        CPMGetPackage(MUIAmigaOS4)
        set(AMIGA_MUI_INCLUDE "${MUIAmigaOS4_SOURCE_DIR}/SDK/MUI/C/include")
    elseif(AMIGA_FETCH_PPC_SDK AND MORPHOS)
        CPMGetPackage(SDL2MorphOS)
        set(_sdl2_sdk "${SDL2MorphOS_SOURCE_DIR}/SDL_2.32.11_Libraries/SDK")
        set(AMIGA_SDL_INCLUDE "${_sdl2_sdk}/include/SDL2")
        set(AMIGA_SDL_LIBRARY "${_sdl2_sdk}/lib/libSDL2.a")
    endif()

    if(EXISTS "${PROJECT_SOURCE_DIR}/.git" AND GIT_EXECUTABLE)
        get_verstring(AMIGA_VERSTRING)
    endif()
endif()

# Generate version header from the above
configure_file(
    ${PROJECT_SOURCE_DIR}/src/tracker/version.h.in
    ${PROJECT_BINARY_DIR}/src/tracker/version.h
)

configure_file(
    ${PROJECT_SOURCE_DIR}/src/tracker/amigaversion.h.in
    ${PROJECT_BINARY_DIR}/src/tracker/amigaversion.h
)

function(add_amiga_stack_swap target)
    set(source "${PROJECT_SOURCE_DIR}/src/tracker/amiga/Amiga_StackSwap.cpp")
    target_sources(${target} PRIVATE "${source}")
    # Pop main2 arguments before Exec restores the caller stack. Deferred
    # cleanup would discard two longwords from the wrong stack on exit.
    set_source_files_properties("${source}" PROPERTIES COMPILE_FLAGS "-fno-lto -fno-defer-pop")
endfunction()

set(COMPACT_TRACKER_SOURCES
    src/tracker/PatternTools.cpp
    src/tracker/CompactPlayback.cpp
    src/tracker/CompactTracker.cpp
    src/tracker/CompactRange.cpp
    src/tracker/CompactTranspose.cpp
    src/tracker/CompactSample.cpp
    src/tracker/TrackerLayout.cpp
    src/tracker/MEDPlayLayout.cpp
    src/tracker/MEDPageLayout.cpp)

# Use the same MilkyPlay library as the other frontends without pulling
# the desktop windowing and compression dependencies into GadTools.
if(AMIGAOS3 AND AMIGA_FRONTEND STREQUAL "GADTOOLS")
    if(NOT M68K_CPU STREQUAL "68000" OR NOT M68K_FPU STREQUAL "soft")
        message(FATAL_ERROR "Use -DM68K_CPU=68000 -DM68K_FPU=soft for the A500 profile")
    endif()
    add_definitions(-DAMIGA_ARCH=${M68K_CPU})
    add_subdirectory(src/tmm)
    add_subdirectory(src/milkyplay)
    add_executable(tracker src/tracker/amiga/GadToolsInterface.cpp ${COMPACT_TRACKER_SOURCES})
    add_amiga_stack_swap(tracker)
    target_link_libraries(tracker PRIVATE milkyplay)
    set(no_unwind_script "${PROJECT_SOURCE_DIR}/cmake/Platform/Amiga-68000.ld")
    target_link_options(tracker PRIVATE "-Wl,-T,${no_unwind_script}")
    set_property(TARGET tracker APPEND PROPERTY LINK_DEPENDS "${no_unwind_script}")
    target_include_directories(tracker PRIVATE src/tracker src/milkyplay src/ppui src/ppui/osinterface src/ppui/osinterface/posix
        ${PROJECT_BINARY_DIR}/src/tracker)
    target_compile_definitions(tracker PRIVATE MILKY_GADTOOLS)
    # 68000 LoadSeg cannot relocate unaligned pointers in unwind records.
    foreach(component IN ITEMS tracker milkyplay tmm)
        target_compile_options(${component} PRIVATE -Os -flto -fno-unwind-tables
            -fno-asynchronous-unwind-tables
            $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>)
    endforeach()
    set_target_properties(tracker PROPERTIES OUTPUT_NAME milkytracker
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/src/tracker"
        LINK_FLAGS "-s -flto -Os")
    install(TARGETS tracker RUNTIME DESTINATION .)
    install(FILES resources/packaging/amigaos/milkytracker.info DESTINATION .)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_NAME ${PROJECT_NAME_LOWER})
    set(CPACK_PACKAGE_VERSION ${VER_FULL})
    include(CPack)
    return()
endif()

# Packaging
option(BUILD_DMG "Build DMG package on macOS" ON)

if(APPLE AND BUILD_DMG)
    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_DMG_VOLUME_NAME "${PROJECT_NAME} ${VER_FULL}")
    set(
        CPACK_DMG_DS_STORE_SETUP_SCRIPT
        ${PROJECT_SOURCE_DIR}/resources/packaging/osx/DMGSetup.scpt
    )
    set(
        CPACK_DMG_BACKGROUND_IMAGE
        ${PROJECT_SOURCE_DIR}/resources/packaging/osx/DMGBackground.tif
    )
elseif(WIN32)
    set(CPACK_GENERATOR ZIP)
elseif(AMIGA)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR ZIP)
endif()
set(CPACK_PACKAGE_NAME ${PROJECT_NAME_LOWER})
set(CPACK_PACKAGE_VENDOR "MilkyTracker Team")
set(CPACK_PACKAGE_CONTACT "support@milkytracker.org")
set(CPACK_PACKAGE_VERSION_MAJOR ${VER_X})
set(CPACK_PACKAGE_VERSION_MINOR ${VER_YY})
set(CPACK_PACKAGE_VERSION_PATCH ${VER_ZZ})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "FastTracker II compatible music tracker")
include(CPack)

if(APPLE)
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libc++")

    # Set variables for generating the Info.plist file
    set(MACOSX_BUNDLE_BUNDLE_VERSION "${VER_FULL}")
    set(MACOSX_BUNDLE_EXECUTABLE ${PROJECT_NAME})
    set(MACOSX_BUNDLE_GUI_IDENTIFIER "com.Titan.MilkyTracker")
    set(MACOSX_BUNDLE_ICON_FILE "carton")
    set(MACOSX_BUNDLE_NAME ${PROJECT_NAME})
    set(MACOSX_BUNDLE_SHORT_VERSION_STRING "${VER_FULL}")

    # Carbon only required for HIToolbox/Events.h (virtual keycodes)
    find_library(CARBON_LIBRARY Carbon)
    find_library(COCOA_LIBRARY Cocoa)
    find_library(CORE_AUDIO_LIBRARY CoreAudio)
    find_library(CORE_FOUNDATION_LIBRARY CoreFoundation)
    find_library(CORE_MIDI_LIBRARY CoreMIDI)
    find_library(CORE_VIDEO_LIBRARY CoreVideo)
    find_library(OPENGL_LIBRARY OpenGL)

    # OS X MIDI support requires no external libraries
    message(STATUS "Enabled MIDI support (Core MIDI)")
    add_subdirectory(src/midi)
elseif(WIN32)
    # Visual C++ Compiler options
    if(MSVC)
        # Warn if platform toolset may not be targetting Windows XP upwards
        if(NOT CMAKE_VS_PLATFORM_TOOLSET MATCHES "xp")
            message(WARNING
                "Your currently-selected platform toolset may generate "
                "executables which are incompatible with Windows XP.\n"
                "Please set your toolset to be one of v110_xp, v120_xp or "
                "v140_xp for VS2012, VS2013, and VS2015 respectively.\n"
                "You can do so with the '-T' argument to CMake, or by entering "
                "it in the CMake GUI."
            )
        endif()

        # Suppress secure string function warnings
        add_definitions(-D_CRT_SECURE_NO_WARNINGS)

        # Enable parallel compilation
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /MP")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /MP")

        # Enable static linkage of the Microsoft Visual C/C++ Runtime
        set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} /MTd")
        set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} /MT")
        set(CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO} /MTd")
        set(CMAKE_C_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL} /MT")
        set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MTd")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MT")
        set(
            CMAKE_CXX_FLAGS_RELWITHDEBINFO
            "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} /MTd"
        )
        set(CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL} /MT")
    endif()

    # Prevent Windows.h from clashing with the Standard Template Library so we
    # can use std::min/std::max (see https://support.microsoft.com/kb/143208)
    add_definitions(-DNOMINMAX)

    # Windows MIDI support requires no external libraries
    message(STATUS "Enabled MIDI support (WinMM)")
    add_subdirectory(src/midi)

    # MingW support
    if(MINGW)
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -DWIN32")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DWIN32")
    endif()
elseif(AMIGA OR AROS)
    if(AMIGAOS3)
        add_definitions(-DAMIGA_ARCH=${M68K_CPU})
        if(AMIGA_CAMD)
            if(CMAKE_VERSION VERSION_LESS 3.19)
                message(FATAL_ERROR "CAMD header generation requires CMake 3.19 or later")
            endif()
            find_program(SFDC_EXECUTABLE sfdc HINTS "${TOOLCHAIN_PATH}/bin" NO_CMAKE_FIND_ROOT_PATH REQUIRED)
            add_executable(sfdc IMPORTED)
            set_target_properties(sfdc PROPERTIES IMPORTED_LOCATION "${SFDC_EXECUTABLE}")
        endif()
    endif()
    install(FILES ${PROJECT_SOURCE_DIR}/resources/packaging/amigaos/milkytracker.info DESTINATION .)
	
    if(AMIGA)
        if(MORPHOS)
            add_compile_options(-noixemul)
            set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -noixemul")
        endif()
        if(AMIGAOS3)
            set(_frontends NATIVE MUI SDL12 SDL2 GADTOOLS)
        elseif(WARPOS)
            set(_frontends SDL2)
        else()
            set(_frontends SDL2 SDL3)
        endif()
        list(GET _frontends 0 _default_frontend)
        set(AMIGA_FRONTEND "${_default_frontend}" CACHE STRING "Amiga display and input backend")
        set_property(CACHE AMIGA_FRONTEND PROPERTY STRINGS ${_frontends})
        if(NOT AMIGA_FRONTEND IN_LIST _frontends)
            message(FATAL_ERROR "Choose AMIGA_FRONTEND from ${_frontends}")
        endif()
        # MUI is a runtime choice independent of display, input and sound.
        # Keep the older MUI frontend as a native build defaulting to MUI.
        find_path(AMIGA_MUI_INCLUDE NAMES proto/muimaster.h
            HINTS "${TOOLCHAIN_PATH}/include" "${TOOLCHAIN_PATH}/os-include"
                  "${TOOLCHAIN_PATH}/m68k-amigaos/include")
        set(_has_mui_sdk OFF)
        if(AMIGA_MUI_INCLUDE OR AMIGA_FRONTEND STREQUAL "MUI")
            set(_has_mui_sdk ON)
        endif()
        option(AMIGA_MUI "Include the optional standard MUI interface" ${_has_mui_sdk})
        option(AMIGA_MUI_OCTAMED "Include the optional OctaMED-style MUI interface" ${_has_mui_sdk})
        if(AMIGA_FRONTEND STREQUAL "MUI" AND NOT AMIGA_MUI)
            message(FATAL_ERROR "The legacy MUI frontend requires AMIGA_MUI. Use NATIVE for a build without it.")
        endif()
        if(AMIGA_FRONTEND MATCHES "^SDL")
            if(AMIGA_FRONTEND STREQUAL "SDL12")
                set(_sdl SDL)
            else()
                # SDL3 runs the SDL2 API via the sdl2-compat development package.
                set(_sdl SDL2)
            endif()
            if(AMIGA_FRONTEND STREQUAL "SDL3")
                # Do not silently link the platform's SDL2 when SDL3 was requested.
                find_path(AMIGA_COMPAT_INCLUDE SDL.h PATHS "${SDL2_COMPAT_ROOT}/include/SDL2" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
                find_library(AMIGA_COMPAT_LIBRARY SDL2 PATHS "${SDL2_COMPAT_ROOT}/lib" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
                if(NOT SDL2_COMPAT_ROOT OR NOT AMIGA_COMPAT_INCLUDE OR NOT AMIGA_COMPAT_LIBRARY)
                    message(FATAL_ERROR "SDL3 requires SDL2_COMPAT_ROOT pointing to a target sdl2-compat installation")
                endif()
                set(AMIGA_SDL_INCLUDE "${AMIGA_COMPAT_INCLUDE}")
                set(AMIGA_SDL_LIBRARY "${AMIGA_COMPAT_LIBRARY}")
            else()
                find_path(AMIGA_SDL_INCLUDE SDL.h HINTS "${TOOLCHAIN_PATH}/usr/include" PATH_SUFFIXES ${_sdl})
            endif()
            if(AMIGAOS3 AND AMIGA_FRONTEND STREQUAL "SDL2" AND AMIGA_SDL2_INLINES)
                # Generated fd2pragma headers from AmigaPorts/SDL feature/AmigaOS3
                if(NOT EXISTS "${AMIGA_SDL2_INLINES}/sdl2.h")
                    message(FATAL_ERROR "Generate the SDL2 inline header with fd2pragma first")
                endif()
                set(AMIGA_SDL_LIBRARY "")
                set(_sdl2_inlines ON)
                add_definitions(-DMILKY_SDL2_LIBRARY)
            else()
                find_library(AMIGA_SDL_LIBRARY NAMES ${_sdl} HINTS "${TOOLCHAIN_PATH}/usr/lib")
            endif()
            if(NOT AMIGA_SDL_INCLUDE OR (NOT AMIGA_SDL_LIBRARY AND NOT _sdl2_inlines))
                message(FATAL_ERROR "Supply AMIGA_SDL_INCLUDE and AMIGA_SDL_LIBRARY for ${AMIGA_FRONTEND}")
            endif()
            set(SDL_INCLUDE_DIRS ${AMIGA_SDL_INCLUDE})
            set(SDL2_INCLUDE_DIRS ${AMIGA_SDL_INCLUDE})
            set(SDL_LIBRARY ${AMIGA_SDL_LIBRARY})
            if(AMIGAOS3)
                add_definitions(-DMILKY_AMIGA_SDL)
            else()
                add_definitions(-D__FORCE_SDL_AUDIO__ -DMILKY_AMIGA_PPC)
            endif()
        endif()
    endif()

    # AROS will provide the SDL dependency via makefile.
elseif(HAIKU)
    # Haiku MIDI support requires no external libraries
    message(STATUS "Enabled MIDI support (Haiku)")
    add_subdirectory(src/midi)
else()
    # Workaround for SDL bug #3295, which occurs in SDL2 <2.0.5
    # https://bugzilla.libsdl.org/show_bug.cgi?id=3295
    if(${CMAKE_VERSION} VERSION_LESS "4.0.0")
        cmake_policy(SET CMP0004 OLD)
    endif()

    find_package(SDL2 REQUIRED)
endif()

# Prefer static linkage under OS X for libraries located with find_package()
if(APPLE)
    set(SUFFIXES_ORIG ${CMAKE_FIND_LIBRARY_SUFFIXES})
    set(CMAKE_FIND_LIBRARY_SUFFIXES .a ${CMAKE_FIND_LIBRARY_SUFFIXES})
endif()

# Under macOS and Windows we use Git Submodules to locate the decompression libs
if(UNIX AND NOT AMIGA)
    # zlib is provided by Linux and macOS
    find_package(ZLIB)

    # We can't use Brew for these due to OSX target version mismatch
    # (we're targeting an older version of OSX to increase compatibility)
    if(NOT APPLE)
      find_package(LHASA)
      find_package(ZZIPLIB)
    endif()

    if(${CMAKE_SYSTEM_NAME} MATCHES "Linux")
        find_package(ALSA)
        find_package(JACK)

        # Linux MIDI support requires ALSA and RtMidi
        if(ALSA_FOUND)
            find_package(RTMIDI 2.1)              # 2.1.0 and compatible versions
            if(RTMIDI_FOUND)                      # https://github.com/milkytracker/MilkyTracker/issues/309
                set(CMAKE_CXX_STANDARD 11)        # https://github.com/milkytracker/MilkyTracker/issues/262  
                message(STATUS "Enabled MIDI support (ALSA/RtMidi)")
                add_subdirectory(src/midi)
            else()
                message("MIDI support disabled (RtMidi unavailable)")
            endif()
        else()
            message("MIDI support disabled (ALSA unavailable)")
        endif()

        # Metainfo version and timestamp configuration, mandatory for flathub
        string( TIMESTAMP METAINFO_DATE "%Y-%m-%d" UTC )
        configure_file(
            ${PROJECT_SOURCE_DIR}/resources/org.milkytracker.MilkyTracker.metainfo.xml.in
            ${PROJECT_BINARY_DIR}/resources/org.milkytracker.MilkyTracker.metainfo.xml
            @ONLY
        )
    endif()
endif()

# Restore library suffixes
if(APPLE)
    set(CMAKE_FIND_LIBRARY_SUFFIXES ${SUFFIXES_ORIG})
endif()

add_subdirectory(docs)
add_subdirectory(resources/music)
add_subdirectory(src/compression)
add_subdirectory(src/fx)
add_subdirectory(src/tmm)
add_subdirectory(src/milkyplay)
add_subdirectory(src/ppui)
add_subdirectory(src/tracker)
if(NOT AMIGA)
    add_subdirectory(src/tools/milkycli)
endif()

# Set MilkyTracker target as startup project in Visual Studio
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT tracker)

option(MILKYPLAY_TESTS "Build MilkyPlay regression tests" OFF)
if(MILKYPLAY_TESTS)
    enable_testing()
    add_executable(milkyplay_tests tests/MEDAndMixer.cpp tests/PaulaSplitLoop.cpp
        src/tracker/PatternEditorTools.cpp src/tracker/PatternTools.cpp)
    target_include_directories(milkyplay_tests PRIVATE src/ppui
        src/ppui/osinterface/posix src/ppui/osinterface/win32)
    target_link_libraries(milkyplay_tests PRIVATE milkyplay)
    add_test(NAME med_and_mixer COMMAND milkyplay_tests)
    add_executable(tracker_layout_tests tests/TrackerLayout.cpp src/tracker/TrackerLayout.cpp src/tracker/MEDPlayLayout.cpp src/tracker/MEDPageLayout.cpp)
    target_include_directories(tracker_layout_tests PRIVATE src/tracker)
    add_test(NAME tracker_layout COMMAND tracker_layout_tests)
    add_executable(compact_tracker_tests tests/CompactTracker.cpp ${COMPACT_TRACKER_SOURCES})
    target_include_directories(compact_tracker_tests PRIVATE src/tracker src/milkyplay src/ppui src/ppui/osinterface src/ppui/osinterface/posix src/ppui/osinterface/win32)
    target_link_libraries(compact_tracker_tests PRIVATE milkyplay)
    add_test(NAME compact_tracker COMMAND compact_tracker_tests)
    add_executable(ppui_play_tests tests/PPUIPlay.cpp src/tracker/MEDPlayLayout.cpp src/tracker/MEDPageLayout.cpp
        src/tracker/PPUIControlPanel.cpp src/tracker/MEDSynthView.cpp src/tracker/TrackerSettingsDatabase.cpp
        src/tracker/MEDSampleView.cpp src/tracker/PatternTools.cpp
        src/tracker/GlobalColorConfig.cpp src/tracker/TrackerConfig.cpp)
    target_include_directories(ppui_play_tests PRIVATE src/tracker ${PROJECT_BINARY_DIR}/src/tracker src/ppui/osinterface/posix)
    target_link_libraries(ppui_play_tests PRIVATE ppui milkyplay)
    add_test(NAME ppui_play COMMAND ppui_play_tests)
    add_executable(link_clock_tests tests/LinkClock.cpp src/tracker/LinkClock.cpp)
    target_include_directories(link_clock_tests PRIVATE src/tracker src/milkyplay)
    add_test(NAME link_clock COMMAND link_clock_tests)
endif()
