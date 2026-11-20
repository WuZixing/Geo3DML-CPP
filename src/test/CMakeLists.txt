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
  unit/g3dxml/test_encoding.cpp
  unit/g3dxml/test_xml_reader.cpp
  unit/g3dxml/test_layer_writer.cpp
  unit/g3dxml/test_text_node.cpp
  unit/g3dxml/test_material_roundtrip.cpp
  unit/g3dxml/test_roundtrip.cpp
  unit/g3dxml/test_roundtrip_phase2.cpp
  unit/g3dxml/test_robustness.cpp
  unit/g3dxml/RoundTripHelper.h
)
target_include_directories(Geo3DMLUnitTest PRIVATE
  ${GEO3DML_INCLUDE_DIRS}
  ${G3DXML_INCLUDE_DIRS}
  ${PROJECT_SOURCE_DIR}/src/g3dxml/libxml2/include
  ${CMAKE_CURRENT_SOURCE_DIR}/unit
)
target_compile_definitions(Geo3DMLUnitTest PRIVATE
  LIBXML_STATIC
  TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
target_link_libraries(Geo3DMLUnitTest PRIVATE
  ${GEO3DML_LIBRARIES}
  ${G3DXML_LIBRARIES}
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

if(USE_G3DVTK_LIBRARIES)
  find_package(VTK CONFIG REQUIRED)

  add_executable(libGeo3DMLTest main.cpp)
  target_include_directories(libGeo3DMLTest PRIVATE
    ${GEO3DML_INCLUDE_DIRS}
    ${G3DXML_INCLUDE_DIRS}
    ${G3DVTK_INCLUDE_DIRS}
  )
  target_link_libraries(libGeo3DMLTest PRIVATE
    ${VTK_LIBRARIES}
    ${GEO3DML_LIBRARIES}
    ${G3DXML_LIBRARIES}
    ${G3DVTK_LIBRARIES}
  )

  add_executable(Geo3DVTKUnitTest
    unit/g3dvtk/test_g3dvtk_geometry.cpp
    unit/g3dvtk/test_g3dvtk_color.cpp
    unit/g3dvtk/test_g3dvtk_shape_property.cpp
  )
  target_include_directories(Geo3DVTKUnitTest PRIVATE
    ${GEO3DML_INCLUDE_DIRS}
    ${G3DVTK_INCLUDE_DIRS}
  )
  target_link_libraries(Geo3DVTKUnitTest PRIVATE
    ${GEO3DML_LIBRARIES}
    ${G3DVTK_LIBRARIES}
    ${VTK_LIBRARIES}
    GTest::gtest
    GTest::gtest_main
  )
  add_custom_command(TARGET Geo3DVTKUnitTest POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:GTest::gtest> $<TARGET_FILE:GTest::gtest_main>
      $<TARGET_FILE_DIR:Geo3DVTKUnitTest>
  )
  foreach(vtkLib IN LISTS VTK_LIBRARIES)
    if(TARGET ${vtkLib})
      get_target_property(vtkLibType ${vtkLib} TYPE)
      if(vtkLibType STREQUAL "SHARED_LIBRARY")
        add_custom_command(TARGET Geo3DVTKUnitTest POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:${vtkLib}> $<TARGET_FILE_DIR:Geo3DVTKUnitTest>
        )
      endif()
    endif()
  endforeach()
  gtest_discover_tests(Geo3DVTKUnitTest PROPERTIES TIMEOUT 60)
endif()