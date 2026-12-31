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

# 离线模式集（schemas/）编译期嵌入为字节数组，运行时由XMLValidator解压至临时目录使用。
file(GLOB_RECURSE G3DXML_SCHEMA_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/schemas/*.xsd)
list(SORT G3DXML_SCHEMA_FILES)
# 模式集内容变更（而非仅文件增删）也须触发重新配置，以重生成嵌入的SchemaData.cpp。
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${G3DXML_SCHEMA_FILES})
set(_schema_arrays "")
set(_schema_entries "")
set(_schema_all_hex "")
set(_schema_index 0)
foreach(_schema_file IN LISTS G3DXML_SCHEMA_FILES)
  file(RELATIVE_PATH _schema_rel ${PROJECT_SOURCE_DIR}/schemas ${_schema_file})
  file(READ ${_schema_file} _schema_hex HEX)
  string(APPEND _schema_all_hex "${_schema_hex}")
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _schema_array "${_schema_hex}")
  string(APPEND _schema_arrays "static const unsigned char s_schema_${_schema_index}[] = {${_schema_array}};\n")
  string(APPEND _schema_entries "\t{\"${_schema_rel}\", s_schema_${_schema_index}, sizeof(s_schema_${_schema_index})},\n")
  math(EXPR _schema_index "${_schema_index} + 1")
endforeach()
string(SHA256 _schema_hash "${_schema_all_hex}")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/SchemaData.cpp
  "// Generated from schemas/. Do not edit.\n#include \"SchemaData.h\"\nnamespace g3dxml {\nnamespace schemadata {\n${_schema_arrays}\nconst EmbeddedFile files[] = {\n${_schema_entries}};\nconst int fileCount = ${_schema_index};\nconst char* const bundleHash = \"${_schema_hash}\";\n}\n}\n")

add_library(libG3DXML STATIC
  $<TARGET_OBJECTS:g3dlibxml2>
  ${G3DXML_SOURCES}
  ${G3DXML_PUBLIC_HEADERS}
  ${CMAKE_CURRENT_BINARY_DIR}/SchemaData.cpp
  SchemaData.h
  XMLFeatureRelationWriter.h
  Win32PathHelper.h
)
add_library(Geo3DML::g3dxml ALIAS libG3DXML)

target_include_directories(libG3DXML PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_include_directories(libG3DXML PRIVATE ${G3DLIBXML2_INCLUDE_DIRS} ${CMAKE_CURRENT_SOURCE_DIR})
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