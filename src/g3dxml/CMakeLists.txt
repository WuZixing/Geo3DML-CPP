if(MSVC)
  add_compile_options(/utf-8)
endif()

# Geo3DML SDK
find_file(GEO3DML_HEADER "geo3dml/ObjectFactory.h" PATHS ${GEO3DML_INCLUDE_DIRS})
if(NOT GEO3DML_HEADER)
  message(SEND_ERROR "Can not find Geo3DML headers. Please set GEO3DML_INCLUDE_DIRS to the directory that contains file geo3dml/ObjectFactory.h.")
endif()

# output variables
set(G3DXML_INCLUDE_DIRS ${PROJECT_SOURCE_DIR}/include CACHE PATH "")
set(G3DXML_LIBRARIES libG3DXML CACHE STRING "")

add_subdirectory(libxml2)

aux_source_directory(. G3DXML_SOURCES)
list(APPEND G3DXML_HEADERS
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLIO.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLReaderHelper.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLProjectReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLModelReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLFeatureClassReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLFeatureReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLGeometryReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLFieldReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLWriter.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLFeatureClassWriter.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLGeometryWriter.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLShapePropertyWriter.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLTINReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLCornerPointGridReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLGeoDiscreteCoverageReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLLineStringReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLPointReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLAnnotationReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLMultiPointReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLLayerWriter.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLMapReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLLayerReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLStyleReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLFeatureTypeStyleReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLStyleRuleReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLPointSymbolizerReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLLineSymbolizerReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLSurfaceSymbolizerReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLMaterialReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLGeoDiscreteCoverageSymbolizerReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLTriangularPrismVolumeReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLRectifiedGridReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLTetrahedronVolumeReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLCuboidVolumeReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLTruncatedRegularGridReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/XMLMultiLineStringReader.h
	${PROJECT_SOURCE_DIR}/include/g3dxml/MultiTIN.h
)

include_directories(${GEO3DML_INCLUDE_DIRS})
add_library(${G3DXML_LIBRARIES} STATIC
	README.md
	$<TARGET_OBJECTS:g3dlibxml2>
	${G3DXML_SOURCES}
	${G3DXML_HEADERS}
	XMLFeatureRelationWriter.h
	Win32PathHelper.h
)
target_include_directories(${G3DXML_LIBRARIES} PRIVATE ${G3DLIBXML2_INCLUDE_DIRS})
target_compile_definitions(${G3DXML_LIBRARIES} PRIVATE LIBXML_STATIC)
target_link_libraries(${G3DXML_LIBRARIES} PRIVATE ${G3DLIBXML2_LINK_LIBRARIES})
