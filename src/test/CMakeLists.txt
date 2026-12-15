if(MSVC)
  add_compile_options(/utf-8)
endif()

find_package(GTest CONFIG REQUIRED)

add_executable(Geo3DMLUnitTest
  unit/TestEnv.h
  unit/GeometryCompare.h
  unit/GeometryCompare.cpp
  unit/geo3dml/test_feature_relation.cpp
  unit/geo3dml/test_context.cpp
  unit/geo3dml/test_corner_point_grid.cpp
  unit/geo3dml/test_matrix.cpp
  unit/geo3dml/test_vector_box.cpp
  unit/geo3dml/test_rectified_grid.cpp
  unit/geo3dml/test_field_value.cpp
  unit/geo3dml/test_utils_color.cpp
  unit/geo3dml/test_style_rule.cpp
  unit/geo3dml/test_ownership.cpp
  unit/geo3dml/test_default_bounds.cpp
  unit/geo3dml/test_numeric_fixes.cpp
  unit/geo3dml/test_cleanup.cpp
  unit/geo3dml/test_scene_style.cpp
  unit/g3dxml/test_encoding.cpp
  unit/g3dxml/test_xml_reader.cpp
  unit/g3dxml/test_layer_writer.cpp
  unit/g3dxml/test_text_node.cpp
  unit/g3dxml/test_material_roundtrip.cpp
  unit/g3dxml/test_roundtrip.cpp
  unit/g3dxml/test_roundtrip_phase2.cpp
  unit/g3dxml/test_robustness.cpp
  unit/g3dxml/test_serialization_fixes.cpp
  unit/g3dxml/RoundTripHelper.h
)
target_include_directories(Geo3DMLUnitTest PRIVATE
  ${G3DLIBXML2_INCLUDE_DIRS}
  ${CMAKE_CURRENT_SOURCE_DIR}/unit
)
target_compile_definitions(Geo3DMLUnitTest PRIVATE
  LIBXML_STATIC
  TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
)
target_link_libraries(Geo3DMLUnitTest PRIVATE
  libGeo3DML
  libG3DXML
  GTest::gtest
  GTest::gtest_main
)

add_custom_command(TARGET Geo3DMLUnitTest POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:GTest::gtest> $<TARGET_FILE:GTest::gtest_main>
    $<TARGET_FILE_DIR:Geo3DMLUnitTest>
)

include(GoogleTest)
gtest_discover_tests(Geo3DMLUnitTest PROPERTIES TIMEOUT 60)

if(USE_G3DSQLITE_LIBRARIES)
  add_executable(G3DSqliteUnitTest
    unit/g3dsqlite/test_container.cpp
    unit/g3dsqlite/test_core_geometry.cpp
    unit/g3dsqlite/test_crs.cpp
    unit/g3dsqlite/test_metadata.cpp
    unit/g3dsqlite/test_feature_table.cpp
    unit/g3dsqlite/test_wkb.cpp
    unit/g3dsqlite/test_shape_store.cpp
    unit/g3dsqlite/test_property.cpp
    unit/g3dsqlite/test_hierarchy.cpp
    unit/g3dsqlite/test_style.cpp
    unit/g3dsqlite/test_spatial_index.cpp
    unit/g3dsqlite/test_writer_reader.cpp
    unit/g3dsqlite/test_validator.cpp
  )
  target_include_directories(G3DSqliteUnitTest PRIVATE
    ${PROJECT_SOURCE_DIR}/src/g3dsqlite
    ${CMAKE_CURRENT_SOURCE_DIR}/unit
  )
  target_compile_definitions(G3DSqliteUnitTest PRIVATE
    TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
  )
  target_link_libraries(G3DSqliteUnitTest PRIVATE
    libG3DSqlite
    GTest::gtest
    GTest::gtest_main
  )
  add_custom_command(TARGET G3DSqliteUnitTest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:GTest::gtest> $<TARGET_FILE:GTest::gtest_main>
      $<TARGET_FILE_DIR:G3DSqliteUnitTest>
  )
  gtest_discover_tests(G3DSqliteUnitTest PROPERTIES TIMEOUT 60)
endif()

if(USE_G3DVTK_LIBRARIES)
  find_package(VTK REQUIRED COMPONENTS ${G3DVTK_VTK_COMPONENTS})

  add_executable(Geo3DVTKUnitTest
    unit/g3dvtk/test_g3dvtk_geometry.cpp
    unit/g3dvtk/test_g3dvtk_color.cpp
    unit/g3dvtk/test_g3dvtk_shape_property.cpp
    unit/g3dvtk/test_g3dvtk_cleanup.cpp
    unit/g3dvtk/test_g3dvtk_actor.cpp
  )
  target_link_libraries(Geo3DVTKUnitTest PRIVATE
    libGeo3DML
    libG3DVTK
    ${VTK_LIBRARIES}
    GTest::gtest
    GTest::gtest_main
  )
  if(USE_G3DSQLITE_LIBRARIES)
    target_sources(Geo3DVTKUnitTest PRIVATE unit/g3dvtk/test_g3dvtk_gpkg_texture.cpp)
    target_link_libraries(Geo3DVTKUnitTest PRIVATE libG3DSqlite)
  endif()
  target_compile_definitions(Geo3DVTKUnitTest PRIVATE
    TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
  )
  add_custom_command(TARGET Geo3DVTKUnitTest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:GTest::gtest> $<TARGET_FILE:GTest::gtest_main>
      $<TARGET_FILE_DIR:Geo3DVTKUnitTest>
  )
  add_custom_command(TARGET Geo3DVTKUnitTest POST_BUILD
    COMMAND ${CMAKE_COMMAND}
      -D TARGET_FILE=$<TARGET_FILE:Geo3DVTKUnitTest>
      -D DEST_DIR=$<TARGET_FILE_DIR:Geo3DVTKUnitTest>
      -D "SEARCH_DIRECTORIES=${VTK_PREFIX_PATH}/bin;${VTK_PREFIX_PATH}/bin/$<CONFIG>"
      -P ${PROJECT_SOURCE_DIR}/src/cmake/CopyRuntimeDependencies.cmake
  )
  gtest_discover_tests(Geo3DVTKUnitTest PROPERTIES TIMEOUT 60)
endif()