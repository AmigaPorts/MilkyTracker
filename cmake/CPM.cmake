set(CPM_DOWNLOAD_VERSION 0.43.2)
if(NOT DEFINED CPM_SOURCE_CACHE)
    if(DEFINED ENV{CPM_SOURCE_CACHE})
        set(CPM_SOURCE_CACHE "$ENV{CPM_SOURCE_CACHE}" CACHE PATH "CPM package source cache")
    else()
        set(CPM_SOURCE_CACHE "${PROJECT_SOURCE_DIR}/external" CACHE PATH "CPM package source cache")
    endif()
endif()

if(CPM_SOURCE_CACHE)
    get_filename_component(_cpm_dir "${CPM_SOURCE_CACHE}/cpm" ABSOLUTE)
else()
    set(_cpm_dir "${CMAKE_BINARY_DIR}/cmake")
endif()
set(_cpm_file "${_cpm_dir}/CPM_${CPM_DOWNLOAD_VERSION}.cmake")
# EXPECTED_HASH also validates an existing copy and skips the download on a match.
file(DOWNLOAD
    "https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake"
    "${_cpm_file}"
    EXPECTED_HASH SHA256=49a3bef91ceb65bb66d57255e12d1ffd22abc2f6408fa9fe4534c544a2f232aa
    TLS_VERIFY ON)
include("${_cpm_file}")
