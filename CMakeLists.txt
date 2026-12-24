cmake_minimum_required (VERSION 3.21)

project ("Geo3DML-CPP" VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_DEBUG_POSTFIX "d")

set(VCPKG_INSTALL_OPTIONS "--clean-buildtrees-after-build --clean-packages-after-build")

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

enable_testing()

add_subdirectory(src)

install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  FILES_MATCHING PATTERN "*.h"
)

install(EXPORT Geo3DMLTargets
  FILE Geo3DMLTargets.cmake
  NAMESPACE Geo3DML::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Geo3DML
)

configure_package_config_file(
  ${PROJECT_SOURCE_DIR}/src/cmake/Geo3DMLConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/Geo3DMLConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Geo3DML
)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/Geo3DMLConfigVersion.cmake
  COMPATIBILITY SameMajorVersion
)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/Geo3DMLConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Geo3DMLConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Geo3DML
)