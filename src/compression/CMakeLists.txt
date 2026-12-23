#
#  src/compression/CMakeLists.txt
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

# Define this library as an object library; the objects will not be archived.
# The compression library is special in that each decompressor has a constructor
# which statically self-registers the decompressor into a global decompressors
# list. Because they are not each individually referenced in code, the linker
# will discard them if they are archived into a static library.
add_library(compression OBJECT
    # Sources
    # AIFFWriter.m
    Decompressor.cpp
    DecompressorLZX.cpp
    DecompressorPP20.cpp
    DecompressorUMX.cpp
    PP20.cpp
    unlzx.cpp

    # Headers
    # AIFFWriter.h
    Decompressor.h
    DecompressorLZX.h
    DecompressorPP20.h
    DecompressorUMX.h
    PP20.h
    unlzx.h
)

target_include_directories(compression
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../milkyplay
        ${CMAKE_CURRENT_SOURCE_DIR}/../ppui
        ${CMAKE_CURRENT_SOURCE_DIR}/../ppui/osinterface/posix
        ${CMAKE_CURRENT_SOURCE_DIR}/../tmm
)

# Under macOS and Windows, build sources from Git submodules if present
if(APPLE OR WIN32 OR AMIGA)
    set(LHASA_SUBMODULE_DIR ${PROJECT_SOURCE_DIR}/src/submodules/lhasa)
    set(ZLIB_SUBMODULE_DIR ${PROJECT_SOURCE_DIR}/src/submodules/zlib)
    set(ZZIPLIB_SUBMODULE_DIR ${PROJECT_SOURCE_DIR}/src/submodules/zziplib)
    if(AMIGA AND AMIGA_BUILD_ZLIB)
        set(ZLIB_FOUND TRUE)
        set(ZLIB_LIBRARY ZLIB::ZLIBSTATIC)
    else()
        find_package(ZLIB)
    endif()
endif()

# macOS: build the pinned library directly so Ninja knows the archive
# producer and CMake propagates the SDK, architectures and deployment target.
if(APPLE)
    # Older builds cached installation paths from in-source Autotools builds.
    foreach(lib LHASA ZZIPLIB)
        foreach(var FOUND INCLUDE_DIRS LIBRARIES)
            unset(${lib}_${var} CACHE)
        endforeach()
    endforeach()

    if(ZLIB_FOUND AND EXISTS "${ZZIPLIB_SUBMODULE_DIR}/zzip/CMakeLists.txt")
        function(add_bundled_zzip)
            # Scope these defaults to zziplib's CMake 3.1 subproject.
            set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
            set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
            list(APPEND CMAKE_MODULE_PATH "${ZZIPLIB_SUBMODULE_DIR}/CMakeScripts")
            set(BUILD_SHARED_LIBS OFF)
            set(ZZIP_COMPAT OFF)
            set(ZZIP_PKGCONFIG OFF)
            set(ZZIPFSEEKO OFF)
            set(ZZIPMMAPPED OFF)
            add_subdirectory("${ZZIPLIB_SUBMODULE_DIR}/zzip" zzip EXCLUDE_FROM_ALL)
        endfunction()
        add_bundled_zzip()

        # The subproject generates zzip/_config.h in the binary tree.
        set(ZZIPLIB_INCLUDE_DIRS "${CMAKE_CURRENT_BINARY_DIR}" "${ZZIPLIB_SUBMODULE_DIR}")
        target_include_directories(libzzip BEFORE PRIVATE ${ZZIPLIB_INCLUDE_DIRS})
        set(ZZIPLIB_FOUND ON)
        set(ZZIPLIB_FOUND ON PARENT_SCOPE)
        set(ZZIPLIB_LIBRARIES libzzip PARENT_SCOPE)
    endif()
endif()

# Windows builds zlib separately and compiles zziplib with compression.
if(WIN32)
    include(ExternalProject)

    if(EXISTS ${ZLIB_SUBMODULE_DIR}/zlib.h)
        message(STATUS "Found ZLIB as a submodule")

        set(ZLIB_DESTDIR ${CMAKE_BINARY_DIR}/src/submodules/zlib)
        set(ZLIB_FOUND ON CACHE INTERNAL "ZLIB_FOUND")
        set(ZLIB_INCLUDE_DIRS
            ${ZLIB_DESTDIR}/include
            CACHE INTERNAL "ZLIB_INCLUDE_DIRS"
        )

        # zlib adds a 'd' suffix to debug builds of the library
        if(MINGW)
            set(ZLIB_LIBRARIES
                debug ${ZLIB_DESTDIR}/lib/libzlibstatic.a
                optimized ${ZLIB_DESTDIR}/lib/libzlibstatic.a
                CACHE INTERNAL "ZLIB_LIBRARIES"
            )
        else()
            set(ZLIB_LIBRARIES
                debug ${ZLIB_DESTDIR}/lib/zlibstaticd.lib
                optimized ${ZLIB_DESTDIR}/lib/zlibstatic.lib
                CACHE INTERNAL "ZLIB_LIBRARIES"
            )
        endif()

        ExternalProject_Add(zlib
            SOURCE_DIR ${ZLIB_SUBMODULE_DIR}
            PREFIX ${ZLIB_DESTDIR}
            CMAKE_ARGS -DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>
            -DCMAKE_C_FLAGS_DEBUG=${CMAKE_C_FLAGS_DEBUG}
            -DCMAKE_C_FLAGS_RELEASE=${CMAKE_C_FLAGS_RELEASE}
            -DCMAKE_C_FLAGS_RELWITHDEBINFO=${CMAKE_C_FLAGS_RELWITHDEBINFO}
            -DCMAKE_C_FLAGS_MINSIZEREL=${CMAKE_C_FLAGS_MINSIZEREL}
        )

        # Place target into IDE subfolder
        set_target_properties(zlib PROPERTIES FOLDER "Externals/zlib")
    endif()
endif()

# Both platforms use the same set of lhasa decoder sources.
if(APPLE OR WIN32)
    if(EXISTS ${LHASA_SUBMODULE_DIR}/lib/public/lhasa.h)
        message(STATUS "Found LHASA as a submodule")
        set(LHASA_FOUND ON)
        set(LHASA_INCLUDE_DIRS
            ${LHASA_SUBMODULE_DIR}/lib
            ${LHASA_SUBMODULE_DIR}/lib/public
        )
        set(LHASA_SOURCES
            ${LHASA_SUBMODULE_DIR}/lib/crc16.c
            ${LHASA_SUBMODULE_DIR}/lib/ext_header.c
            ${LHASA_SUBMODULE_DIR}/lib/lh1_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/lh5_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/lh6_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/lh7_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_arch_unix.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_arch_win32.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_basic_reader.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_endian.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_file_header.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_input_stream.c
            ${LHASA_SUBMODULE_DIR}/lib/lha_reader.c
            ${LHASA_SUBMODULE_DIR}/lib/lhx_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/lz5_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/lzs_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/macbinary.c
            ${LHASA_SUBMODULE_DIR}/lib/null_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/pm1_decoder.c
            ${LHASA_SUBMODULE_DIR}/lib/pm2_decoder.c
        )
        set(LHASA_HEADERS
            ${LHASA_SUBMODULE_DIR}/lib/crc16.h
            ${LHASA_SUBMODULE_DIR}/lib/ext_header.h
            ${LHASA_SUBMODULE_DIR}/lib/lha_arch.h
            ${LHASA_SUBMODULE_DIR}/lib/lha_basic_reader.h
            ${LHASA_SUBMODULE_DIR}/lib/lha_decoder.h
            ${LHASA_SUBMODULE_DIR}/lib/lha_endian.h
            ${LHASA_SUBMODULE_DIR}/lib/lha_file_header.h
            ${LHASA_SUBMODULE_DIR}/lib/lha_input_stream.h
            ${LHASA_SUBMODULE_DIR}/lib/macbinary.h
            ${LHASA_SUBMODULE_DIR}/lib/public/lha_decoder.h
            ${LHASA_SUBMODULE_DIR}/lib/public/lha_file_header.h
            ${LHASA_SUBMODULE_DIR}/lib/public/lha_input_stream.h
            ${LHASA_SUBMODULE_DIR}/lib/public/lha_reader.h
            ${LHASA_SUBMODULE_DIR}/lib/public/lhasa.h
        )
        if(APPLE)
            add_library(lhasa STATIC ${LHASA_SOURCES} ${LHASA_HEADERS})
            target_include_directories(lhasa PRIVATE ${LHASA_INCLUDE_DIRS})
            set(LHASA_FOUND ON PARENT_SCOPE)
            set(LHASA_LIBRARIES lhasa PARENT_SCOPE)
        else()
            target_sources(compression PRIVATE ${LHASA_SOURCES} ${LHASA_HEADERS})
        endif()
        source_group("Source Files\\lhasa" FILES ${LHASA_SOURCES})
        source_group("Header Files\\lhasa" FILES ${LHASA_HEADERS})
    endif()
endif()

if(WIN32)
    if(EXISTS ${ZZIPLIB_SUBMODULE_DIR}/zzip/zzip.h)
        message(STATUS "Found ZZIPLIB as a submodule")
        set(ZZIPLIB_FOUND ON)
        set(ZZIPLIB_INCLUDE_DIRS ${ZZIPLIB_SUBMODULE_DIR})
        set(ZZIPLIB_SOURCES
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/dir.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/err.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/fetch.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/file.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/fseeko.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/info.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/memdisk.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/mmapped.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/plugin.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/stat.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/write.c
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/zip.c
        )
        set(ZZIPLIB_HEADERS
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/__debug.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/__dirent.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/__fnmatch.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/__hints.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/__mmap.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/_msvc.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/autoconf.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/conf.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/fetch.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/file.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/format.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/fseeko.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/info.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/lib.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/memdisk.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/mmapped.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/plugin.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/stdint.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/types.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/write.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/zzip.h
            ${ZZIPLIB_SUBMODULE_DIR}/zzip/zzip32.h
        )
        target_sources(compression PRIVATE ${ZZIPLIB_SOURCES} ${ZZIPLIB_HEADERS})
        source_group("Source Files\\zziplib" FILES ${ZZIPLIB_SOURCES})
        source_group("Header Files\\zziplib" FILES ${ZZIPLIB_HEADERS})
    endif()
endif()

# Optional decompressors
if(LHASA_FOUND)
    message(STATUS "Enabled LHA decompressor")
    target_sources(compression PRIVATE
        # Sources
        DecompressorLHA.cpp

        # Headers
        DecompressorLHA.h
    )
    target_include_directories(compression PRIVATE ${LHASA_INCLUDE_DIRS})
else()
    message("LHA decompressor disabled (lhasa unavailable)")
endif()

if(ZLIB_FOUND)
    message(STATUS "Enabled GZIP decompressor")
    target_sources(compression PRIVATE
        # Sources
        DecompressorGZIP.cpp

        # Headers
        DecompressorGZIP.h
    )
    target_include_directories(compression PRIVATE ${ZLIB_INCLUDE_DIRS})
else()
    message("GZIP decompressor disabled (zlib unvailable)")
endif()

if(ZLIB_FOUND AND ZZIPLIB_FOUND)
    message(STATUS "Enabled ZIP decompressor")
    target_sources(compression PRIVATE
        # Sources
        DecompressorZIP.cpp
        ZipExtractor.cpp
        zziplib/MyIO.cpp

        # Headers
        DecompressorZIP.h
        ZipExtractor.h
        zziplib/MyIO.h
    )
    target_include_directories(compression
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/zziplib
            ${ZZIPLIB_INCLUDE_DIRS}
    )
else()
    if(NOT ZLIB_FOUND AND NOT ZZIPLIB_FOUND)
        message("ZIP decompressor disabled (zlib and zziplib unavailble)")
    elseif(ZZIPLIB_FOUND)
        message("ZIP decompressor disabled (zlib unavailable)")
    else()
        message("ZIP decompressor disabled (zziplib unavailable)")
    endif()
endif()

# Ensure dependencies are built before this library
if(WIN32)
    if(ZLIB_FOUND)
        add_dependencies(compression zlib)
    endif()
endif()

if(AMIGA)
    if(ZLIB_FOUND)
        target_link_libraries(compression ${ZLIB_LIBRARY})
    endif()
endif()
