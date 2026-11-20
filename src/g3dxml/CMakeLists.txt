if(MSVC)
  add_compile_options(/utf-8)
endif()

# output variables (kept for compatibility with existing consumer scripts)
set(G3DXML_INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/include CACHE PATH "")
set(G3DXML_LIBRARIES libG3DXML CACHE STRING "")

add_subdirectory(libxml2)

file(GLOB G3DXML_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
)
file(GLOB G3DXML_PUBLIC_HEADERS CONFIGURE_DEPENDS LIST_DIRECTORIES false
  ${PROJECT_SOURCE_DIR}/include/g3dxml/*.h
)

add_library(libG3DXML STATIC
  $<TARGET_OBJECTS:g3dlibxml2>
  ${G3DXML_SOURCES}
  ${G3DXML_PUBLIC_HEADERS}
  XMLFeatureRelationWriter.h
  Win32PathHelper.h
)
add_library(Geo3DML::g3dxml ALIAS libG3DXML)

target_include_directories(libG3DXML PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_include_directories(libG3DXML PRIVATE ${G3DLIBXML2_INCLUDE_DIRS})
target_compile_definitions(libG3DXML PRIVATE LIBXML_STATIC)
target_link_libraries(libG3DXML
  PUBLIC libGeo3DML
  PRIVATE ${G3DLIBXML2_LINK_LIBRARIES}
)

set_target_properties(libG3DXML PROPERTIES EXPORT_NAME g3dxml)

install(TARGETS libG3DXML EXPORT Geo3DMLTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)