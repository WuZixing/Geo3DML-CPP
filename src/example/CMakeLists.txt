if(MSVC)
  add_compile_options(/utf-8)
endif()

add_executable(libGeo3DMLExample main.cpp)
target_compile_definitions(libGeo3DMLExample PRIVATE
  EXAMPLE_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
)

target_include_directories(libGeo3DMLExample PRIVATE
  ${GEO3DML_INCLUDE_DIRS}
  ${G3DXML_INCLUDE_DIRS}
)
target_link_libraries(libGeo3DMLExample PRIVATE
  libGeo3DML
  libG3DXML
)
