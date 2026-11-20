if(MSVC)
  add_compile_options(/utf-8)
endif()

add_executable(libGeo3DMLExample main.cpp)
target_compile_definitions(libGeo3DMLExample PRIVATE
  EXAMPLE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../test/data"
)

target_include_directories(libGeo3DMLExample PRIVATE
  ${GEO3DML_INCLUDE_DIRS}
  ${G3DXML_INCLUDE_DIRS}
)
target_link_libraries(libGeo3DMLExample PRIVATE
  ${GEO3DML_LIBRARIES}
  ${G3DXML_LIBRARIES}
)

if(USE_G3DVTK_LIBRARIES)
  find_package(VTK CONFIG REQUIRED)

  target_compile_definitions(libGeo3DMLExample PRIVATE ENABLE_G3DVTK)
  target_include_directories(libGeo3DMLExample PRIVATE
    ${G3DVTK_INCLUDE_DIRS}
  )
  target_link_libraries(libGeo3DMLExample PRIVATE
    ${VTK_LIBRARIES}
    ${G3DVTK_LIBRARIES}
  )
endif()