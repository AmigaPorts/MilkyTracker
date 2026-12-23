# CPM Package Lock
# This file should be committed to version control

# CPMLicenses.cmake
CPMDeclarePackage(CPMLicenses.cmake
  VERSION 0.0.4
  GITHUB_REPOSITORY TheLartians/CPMLicenses.cmake
)
# Common CMake additions for Amiga
CPMDeclarePackage(CMakeAmigaCommon
  GIT_TAG 1.0.9
  GITHUB_REPOSITORY AmigaPorts/cmake-amiga-common-library
)
CPMDeclarePackage(MUIAmigaOS4
  NAME MUIAmigaOS4
  URL https://github.com/amiga-mui/muidev/releases/download/MUI-5.0-20210831/MUI-5.0-20210831-os4.lha
  URL_HASH SHA256=214781bafc7551499903aa39e16f53ea5fb7f62c0c35634eb7e5229afda8fef6
  DOWNLOAD_ONLY YES
)
CPMDeclarePackage(SDL2MorphOS
  NAME SDL2MorphOS
  URL https://www.morphos-storage.net/dl.php?id=2468135
  URL_HASH SHA256=aeaee6148b09577c12ee4e7c1848c156e5d6145989f6dcbd7fdaf392d5c5b818
  DOWNLOAD_ONLY YES
)
CPMDeclarePackage(AmigaZlib
  NAME AmigaZlib
  VERSION 1.3.2
  URL https://codeload.github.com/madler/zlib/tar.gz/da607da739fa6047df13e66a2af6b8bec7c2a498
  URL_HASH SHA256=b9258cf6254e7f7c37f1cd61dba943a1c5ea3cff5718c789834dac359094f5f7
  OPTIONS "ZLIB_BUILD_SHARED OFF" "ZLIB_BUILD_STATIC ON" "ZLIB_BUILD_TESTING OFF" "ZLIB_INSTALL OFF"
)
