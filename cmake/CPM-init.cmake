include(CPM)
CPMUsePackageLock(package-lock.cmake)
CPMGetPackage(CPMLicenses.cmake)
CPMGetPackage(CMakeAmigaCommon)

if(NOT TARGET write-licenses)
    cpm_licenses_create_disclaimer_target(
        write-licenses "${CMAKE_BINARY_DIR}/third_party.txt" "${CPM_PACKAGES}"
    )
endif()
