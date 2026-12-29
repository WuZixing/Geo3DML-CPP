if(MSVC)
  add_compile_options(/utf-8)
endif()

# output variables (kept for compatibility with existing consumer scripts)
set(G3DVTK_INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/include CACHE PATH "")
set(G3DVTK_LIBRARIES libG3DVTK CACHE STRING "")

set(G3DVTK_VTK_COMPONENTS
  CommonCore
  CommonDataModel
  CommonExecutionModel
  CommonTransforms
  FiltersCore
  FiltersGeneral
  FiltersTexture
  ImagingCore
  ImagingGeneral
  IOImage
  RenderingCore
  RenderingLabel
  RenderingOpenGL2
  CACHE INTERNAL "VTK components required by libG3DVTK"
)
find_package(VTK 9.7 REQUIRED COMPONENTS ${G3DVTK_VTK_COMPONENTS})
message(STATUS "VTK_VERSION: ${VTK_VERSION}")

file(GLOB G3DVTK_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)
file(GLOB G3DVTK_PUBLIC_HEADERS CONFIGURE_DEPENDS LIST_DIRECTORIES false
  ${PROJECT_SOURCE_DIR}/include/g3dvtk/*.h
)

add_library(libG3DVTK STATIC
  ${G3DVTK_SOURCES}
  ${G3DVTK_PUBLIC_HEADERS}
  Utils.h
)
add_library(Geo3DML::g3dvtk ALIAS libG3DVTK)

target_include_directories(libG3DVTK PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(libG3DVTK
  PUBLIC libGeo3DML ${VTK_LIBRARIES}
)

set_target_properties(libG3DVTK PROPERTIES EXPORT_NAME g3dvtk)

install(TARGETS libG3DVTK EXPORT Geo3DMLTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)