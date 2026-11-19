#include <gtest/gtest.h>
#include <g3dxml/XMLReader.h>
#include <g3dxml/XMLReaderHelper.h>
#include <geo3dml/Model.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/Feature.h>
#include <geo3dml/LineString.h>
#include <geo3dml/Point.h>
#include "../TestEnv.h"

namespace {
	std::string ModelWithGeometry(const std::string& geometryXml) {
		return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
			"<Geo3DModel xmlns:gml=\"http://www.opengis.net/gml/3.2\">"
			"<Name>robustness</Name>"
			"<FeatureClasses><FeatureClass><GeoFeatureClass gml:id=\"fc\">"
			"<Features><Feature><GeoFeature gml:id=\"f\">"
			"<Geometry>" + geometryXml + "</Geometry>"
			"</GeoFeature></Feature></Features>"
			"</GeoFeatureClass></FeatureClass></FeatureClasses>"
			"</Geo3DModel>";
	}

	std::string ModelWithShape(const std::string& shapeXml) {
		return ModelWithGeometry("<Shape>" + shapeXml + "</Shape>");
	}

	void ExpectLoadFailure(const std::string& xml, const std::string& fileName) {
		std::string file = g3dtest::WriteTempFile(fileName, xml);
		g3dxml::XMLReader reader;
		geo3dml::Object* object = reader.LoadXMLFile(file);
		EXPECT_EQ(object, nullptr) << fileName;
		EXPECT_FALSE(reader.IsOK()) << fileName;
		EXPECT_FALSE(reader.Error().empty()) << fileName;
		delete object;
	}

	geo3dml::Model* ExpectLoadSuccess(const std::string& xml, const std::string& fileName) {
		std::string file = g3dtest::WriteTempFile(fileName, xml);
		g3dxml::XMLReader reader;
		geo3dml::Object* object = reader.LoadXMLFile(file);
		EXPECT_TRUE(reader.IsOK()) << fileName << ": " << reader.Error();
		EXPECT_NE(object, nullptr) << fileName;
		geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object);
		if (model == nullptr) {
			delete object;
		}
		return model;
	}

	const char* kThreeVertices = "<Vertices>"
		"<Vertex>0 0 0</Vertex><Vertex>1 0 0</Vertex><Vertex>0 1 0</Vertex>"
		"</Vertices>";

	std::string PillarsXml() {
		std::string pillars = "<Pillars>";
		for (int j = 0; j < 2; ++j) {
			for (int i = 0; i < 2; ++i) {
				pillars += "<Pillar><HeadPos>";
				pillars += std::to_string(i) + " " + std::to_string(j) + " 0";
				pillars += "</HeadPos><TailPos>";
				pillars += std::to_string(i) + " " + std::to_string(j) + " 1";
				pillars += "</TailPos></Pillar>";
			}
		}
		pillars += "</Pillars>";
		return pillars;
	}

	std::string CornerGridXml(const std::string& dimension, const std::string& pillars, const std::string& cells) {
		return "<GeoCornerPointGrid gml:id=\"g\"><Dimension>" + dimension + "</Dimension>"
			+ pillars + cells + "</GeoCornerPointGrid>";
	}
}

TEST(RobustnessTest, LineStringHugeCountFailsFast) {
	ExpectLoadFailure(ModelWithShape(
		"<gml:LineString gml:id=\"l\"><gml:posList srsDimension=\"3\" count=\"715827882\">0 0 0 1 1 1</gml:posList></gml:LineString>"),
		"robust-line-huge-count.xml");
}

TEST(RobustnessTest, LineStringMissingAttributesUsesActualNumbers) {
	geo3dml::Model* model = ExpectLoadSuccess(ModelWithShape(
		"<gml:LineString gml:id=\"l\"><gml:posList>0 0 0 1 1 1</gml:posList></gml:LineString>"),
		"robust-line-no-attrs.xml");
	ASSERT_NE(model, nullptr);
	geo3dml::LineString* line = dynamic_cast<geo3dml::LineString*>(model->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry());
	ASSERT_NE(line, nullptr);
	EXPECT_EQ(line->GetVertexCount(), 2);
	delete model;
}

TEST(RobustnessTest, LineStringCountMismatchFails) {
	ExpectLoadFailure(ModelWithShape(
		"<gml:LineString gml:id=\"l\"><gml:posList srsDimension=\"3\" count=\"3\">0 0 0 1 1 1</gml:posList></gml:LineString>"),
		"robust-line-count-mismatch.xml");
}

TEST(RobustnessTest, LineStringTwoDimensional) {
	geo3dml::Model* model = ExpectLoadSuccess(ModelWithShape(
		"<gml:LineString gml:id=\"l\"><gml:posList srsDimension=\"2\" count=\"2\">0 0 1 1</gml:posList></gml:LineString>"),
		"robust-line-2d.xml");
	ASSERT_NE(model, nullptr);
	geo3dml::LineString* line = dynamic_cast<geo3dml::LineString*>(model->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry());
	ASSERT_NE(line, nullptr);
	ASSERT_EQ(line->GetVertexCount(), 2);
	double x = 0, y = 0, z = -1;
	line->GetVertexAt(1, x, y, z);
	EXPECT_DOUBLE_EQ(x, 1.0);
	EXPECT_DOUBLE_EQ(y, 1.0);
	EXPECT_DOUBLE_EQ(z, 0.0);
	delete model;
}

TEST(RobustnessTest, LineStringGarbageTextFails) {
	ExpectLoadFailure(ModelWithShape(
		"<gml:LineString gml:id=\"l\"><gml:posList srsDimension=\"3\" count=\"1\">abc def ghi</gml:posList></gml:LineString>"),
		"robust-line-garbage.xml");
}

TEST(RobustnessTest, LineStringTrailingGarbageFails) {
	ExpectLoadFailure(ModelWithShape(
		"<gml:LineString gml:id=\"l\"><gml:posList srsDimension=\"3\" count=\"1\">0 0 0xyz</gml:posList></gml:LineString>"),
		"robust-line-trailing.xml");
}

TEST(RobustnessTest, TINTriangleIndexOutOfRangeFails) {
	ExpectLoadFailure(ModelWithShape(std::string("<GeoTin gml:id=\"t\">") + kThreeVertices
		+ "<Triangles><Triangle><VertexList>0 1 5</VertexList></Triangle></Triangles></GeoTin>"),
		"robust-tin-range.xml");
}

TEST(RobustnessTest, TINTriangleNegativeIndexFails) {
	ExpectLoadFailure(ModelWithShape(std::string("<GeoTin gml:id=\"t\">") + kThreeVertices
		+ "<Triangles><Triangle><VertexList>0 1 -1</VertexList></Triangle></Triangles></GeoTin>"),
		"robust-tin-negative.xml");
}

TEST(RobustnessTest, TINTriangleTooFewNumbersFails) {
	ExpectLoadFailure(ModelWithShape(std::string("<GeoTin gml:id=\"t\">") + kThreeVertices
		+ "<Triangles><Triangle><VertexList>0 1</VertexList></Triangle></Triangles></GeoTin>"),
		"robust-tin-few.xml");
}

TEST(RobustnessTest, TINVertexGarbageFails) {
	ExpectLoadFailure(ModelWithShape(
		"<GeoTin gml:id=\"t\"><Vertices><Vertex>1 2</Vertex></Vertices></GeoTin>"),
		"robust-tin-vertex.xml");
}

TEST(RobustnessTest, TetrahedronIndexOutOfRangeFails) {
	ExpectLoadFailure(ModelWithShape(
		"<GeoTetrahedronVolume gml:id=\"t\"><Vertices>"
		"<Vertex>0 0 0</Vertex><Vertex>1 0 0</Vertex><Vertex>0 1 0</Vertex><Vertex>0 0 1</Vertex>"
		"</Vertices><Tetrahedrons><Tetrahedron><VertexList>0 1 2 9</VertexList></Tetrahedron></Tetrahedrons></GeoTetrahedronVolume>"),
		"robust-tetra-range.xml");
}

TEST(RobustnessTest, CuboidIndexOutOfRangeFails) {
	ExpectLoadFailure(ModelWithShape(
		"<GeoCuboidVolume gml:id=\"c\"><Vertices>"
		"<Vertex>0 0 0</Vertex><Vertex>1 0 0</Vertex><Vertex>1 1 0</Vertex><Vertex>0 1 0</Vertex>"
		"<Vertex>0 0 1</Vertex><Vertex>1 0 1</Vertex><Vertex>1 1 1</Vertex><Vertex>0 1 1</Vertex>"
		"</Vertices><Cuboids><Cuboid><VertexList>0 1 2 3 4 5 6 99</VertexList></Cuboid></Cuboids></GeoCuboidVolume>"),
		"robust-cuboid-range.xml");
}

TEST(RobustnessTest, PrismIndexOutOfRangeFails) {
	ExpectLoadFailure(ModelWithShape(
		"<GeoTriangularPrismVolume gml:id=\"p\"><Vertices>"
		"<Vertex>0 0 1</Vertex><Vertex>1 0 1</Vertex><Vertex>0 1 1</Vertex>"
		"<Vertex>0 0 0</Vertex><Vertex>1 0 0</Vertex><Vertex>0 1 0</Vertex>"
		"</Vertices><Prisms><Prism><TopTriangle>0 1 2</TopTriangle><BottomTriangle>3 4 99</BottomTriangle></Prism></Prisms></GeoTriangularPrismVolume>"),
		"robust-prism-range.xml");
}

TEST(RobustnessTest, TrGridHugeLengthFailsFast) {
	ExpectLoadFailure(ModelWithShape(std::string("<GeoTruncatedRegularGrid gml:id=\"t\">") + kThreeVertices
		+ "<Faces><Face><VertexList Length=\"1000000000\">0 1 2</VertexList></Face></Faces></GeoTruncatedRegularGrid>"),
		"robust-trgrid-huge-length.xml");
}

TEST(RobustnessTest, TrGridFaceVertexOutOfRangeFails) {
	ExpectLoadFailure(ModelWithShape(std::string("<GeoTruncatedRegularGrid gml:id=\"t\">") + kThreeVertices
		+ "<Faces><Face><VertexList Length=\"3\">0 1 5</VertexList></Face></Faces></GeoTruncatedRegularGrid>"),
		"robust-trgrid-face-range.xml");
}

TEST(RobustnessTest, TrGridCellFaceOutOfRangeFails) {
	ExpectLoadFailure(ModelWithShape(std::string("<GeoTruncatedRegularGrid gml:id=\"t\">") + kThreeVertices
		+ "<Faces><Face><VertexList Length=\"3\">0 1 2</VertexList></Face></Faces>"
		+ "<Cells><Cell I=\"0\" J=\"0\" K=\"0\"><FaceList Length=\"4\">0 1 2 3</FaceList></Cell></Cells></GeoTruncatedRegularGrid>"),
		"robust-trgrid-cell-range.xml");
}

TEST(RobustnessTest, TrGridLengthMismatchFails) {
	ExpectLoadFailure(ModelWithShape(std::string("<GeoTruncatedRegularGrid gml:id=\"t\">") + kThreeVertices
		+ "<Faces><Face><VertexList Length=\"5\">0 1 2</VertexList></Face></Faces></GeoTruncatedRegularGrid>"),
		"robust-trgrid-length-mismatch.xml");
}

TEST(RobustnessTest, AnnotationNegativeIndexNoFails) {
	ExpectLoadFailure(ModelWithShape(
		"<GeoAnnotation gml:id=\"a\"><gml:pointMembers><gml:Point gml:id=\"p0\"><gml:pos>0 0 0</gml:pos></gml:Point></gml:pointMembers>"
		"<Labels><Label IndexNo=\"-1\">x</Label></Labels></GeoAnnotation>"),
		"robust-anno-negative.xml");
}

TEST(RobustnessTest, AnnotationHugeIndexNoFailsFast) {
	ExpectLoadFailure(ModelWithShape(
		"<GeoAnnotation gml:id=\"a\"><gml:pointMembers><gml:Point gml:id=\"p0\"><gml:pos>0 0 0</gml:pos></gml:Point></gml:pointMembers>"
		"<Labels><Label IndexNo=\"999999999\">x</Label></Labels></GeoAnnotation>"),
		"robust-anno-huge.xml");
}

TEST(RobustnessTest, CornerGridNegativeDimensionFails) {
	ExpectLoadFailure(ModelWithShape(CornerGridXml("-1 2 1", "", "")), "robust-cpg-negative-dim.xml");
}

TEST(RobustnessTest, CornerGridHugeDimensionFailsFast) {
	ExpectLoadFailure(ModelWithShape(CornerGridXml("1000000 1000000 1000000", "", "")), "robust-cpg-huge-dim.xml");
}

TEST(RobustnessTest, CornerGridTooManyCellsFails) {
	ExpectLoadFailure(ModelWithShape(CornerGridXml("1 1 1", PillarsXml(),
		"<Cells ZValue=\"elevation\"><Cell Valid=\"1\">0 0 0 0 1 1 1 1</Cell><Cell Valid=\"1\">0 0 0 0 1 1 1 1</Cell></Cells>")),
		"robust-cpg-too-many-cells.xml");
}

TEST(RobustnessTest, CornerGridMissingPillarsFails) {
	ExpectLoadFailure(ModelWithShape(CornerGridXml("1 1 1", "",
		"<Cells ZValue=\"elevation\"><Cell Valid=\"1\">0 0 0 0 1 1 1 1</Cell></Cells>")),
		"robust-cpg-no-pillars.xml");
}

TEST(RobustnessTest, CornerGridInvalidZValueFails) {
	ExpectLoadFailure(ModelWithShape(CornerGridXml("1 1 1", PillarsXml(),
		"<Cells ZValue=\"bogus\"><Cell Valid=\"1\">0 0 0 0 1 1 1 1</Cell></Cells>")),
		"robust-cpg-bad-zvalue.xml");
}

TEST(RobustnessTest, CornerGridValidFileLoads) {
	geo3dml::Model* model = ExpectLoadSuccess(ModelWithShape(CornerGridXml("1 1 1", PillarsXml(),
		"<Cells ZValue=\"elevation\"><Cell Valid=\"1\">0 0 0 0 1 1 1 1</Cell></Cells>")),
		"robust-cpg-valid.xml");
	ASSERT_NE(model, nullptr);
	geo3dml::Geometry* geometry = model->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry();
	ASSERT_NE(geometry, nullptr);
	delete model;
}

TEST(RobustnessTest, PointGarbagePosFails) {
	ExpectLoadFailure(ModelWithShape(
		"<gml:Point gml:id=\"p\"><gml:pos srsDimension=\"3\">abc</gml:pos></gml:Point>"),
		"robust-point-garbage.xml");
}

TEST(RobustnessTest, PointTwoDimensionalPos) {
	geo3dml::Model* model = ExpectLoadSuccess(ModelWithShape(
		"<gml:Point gml:id=\"p\"><gml:pos srsDimension=\"2\">3 4</gml:pos></gml:Point>"),
		"robust-point-2d.xml");
	ASSERT_NE(model, nullptr);
	geo3dml::Point* point = dynamic_cast<geo3dml::Point*>(model->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry());
	ASSERT_NE(point, nullptr);
	EXPECT_DOUBLE_EQ(point->GetX(), 3.0);
	EXPECT_DOUBLE_EQ(point->GetY(), 4.0);
	EXPECT_DOUBLE_EQ(point->GetZ(), 0.0);
	delete model;
}

TEST(RobustnessTest, TruncatedFileFails) {
	std::string xml = ModelWithShape("<gml:Point gml:id=\"p\"><gml:pos>0 0 0</gml:pos></gml:Point>");
	ExpectLoadFailure(xml.substr(0, xml.size() * 3 / 5), "robust-truncated.xml");
}

TEST(RobustnessTest, EmptyModelInProjectFails) {
	ExpectLoadFailure("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject><Name>p</Name><Models><Model></Model></Models></Geo3DProject>",
		"robust-empty-model.xml");
}

TEST(RobustnessTest, MultipleShapeElementsFail) {
	ExpectLoadFailure(ModelWithGeometry(
		"<Shape><gml:Point gml:id=\"p1\"><gml:pos>0 0 0</gml:pos></gml:Point></Shape>"
		"<Shape><gml:Point gml:id=\"p2\"><gml:pos>1 1 1</gml:pos></gml:Point></Shape>"),
		"robust-multi-shape.xml");
}

TEST(RobustnessTest, MultipleGeometryElementsInShapeFail) {
	ExpectLoadFailure(ModelWithShape(
		"<gml:Point gml:id=\"p1\"><gml:pos>0 0 0</gml:pos></gml:Point>"
		"<gml:Point gml:id=\"p2\"><gml:pos>1 1 1</gml:pos></gml:Point>"),
		"robust-multi-geo.xml");
}

TEST(RobustnessTest, ShapePropertyBeforeShapeFails) {
	ExpectLoadFailure(ModelWithGeometry(
		"<ShapeProperty><GeoDiscreteCoverage gml:id=\"c\"><SamplingTarget>Vertex</SamplingTarget></GeoDiscreteCoverage></ShapeProperty>"
		"<Shape><gml:Point gml:id=\"p\"><gml:pos>0 0 0</gml:pos></gml:Point></Shape>"),
		"robust-prop-before-shape.xml");
}

TEST(RobustnessTest, UnknownGeometryElementFails) {
	ExpectLoadFailure(ModelWithShape("<UnknownGeometry/>"), "robust-unknown-geo.xml");
}

TEST(RobustnessTest, EmptyShapeFails) {
	ExpectLoadFailure(ModelWithGeometry("<Shape></Shape>"), "robust-empty-shape.xml");
}

TEST(RobustnessTest, MultiLineStringBadMemberFails) {
	ExpectLoadFailure(ModelWithShape(
		"<gml:MultiCurve gml:id=\"m\"><gml:curveMember><gml:LineString>"
		"<gml:posList srsDimension=\"3\" count=\"2\">0 0 0</gml:posList>"
		"</gml:LineString></gml:curveMember></gml:MultiCurve>"),
		"robust-mline-bad-member.xml");
}

TEST(RobustnessTest, SingleQuotedEncodingDeclarationLoads) {
	std::string file = g3dtest::WriteTempFile("robust-encoding-single-quote.xml",
		"<?xml version=\"1.0\" encoding='UTF-8'?>\n<Geo3DModel><Name>m</Name></Geo3DModel>");
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile(file);
	EXPECT_TRUE(reader.IsOK()) << reader.Error();
	EXPECT_NE(object, nullptr);
	delete object;
}

TEST(RobustnessTest, NoEncodingDeclarationLoads) {
	std::string file = g3dtest::WriteTempFile("robust-encoding-none.xml",
		"<Geo3DModel><Name>m</Name></Geo3DModel>");
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile(file);
	EXPECT_TRUE(reader.IsOK()) << reader.Error();
	EXPECT_NE(object, nullptr);
	delete object;
}

TEST(RobustnessTest, IsRelativePathRecognizesAbsolutePaths) {
#if defined(_WIN32)
	EXPECT_FALSE(g3dxml::XMLReaderHelper::IsRelativePath("C:\\data\\texture.png"));
	EXPECT_FALSE(g3dxml::XMLReaderHelper::IsRelativePath("C:/data/texture.png"));
	EXPECT_FALSE(g3dxml::XMLReaderHelper::IsRelativePath("\\\\server\\share\\texture.png"));
#else
	EXPECT_FALSE(g3dxml::XMLReaderHelper::IsRelativePath("/data/texture.png"));
#endif
	EXPECT_TRUE(g3dxml::XMLReaderHelper::IsRelativePath("data/texture.png"));
	EXPECT_TRUE(g3dxml::XMLReaderHelper::IsRelativePath(""));
}