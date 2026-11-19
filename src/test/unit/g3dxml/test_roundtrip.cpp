#include <gtest/gtest.h>
#include <g3dxml/XMLReader.h>
#include <g3dxml/XMLWriter.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Project.h>
#include "../TestEnv.h"
#include "../GeometryCompare.h"

namespace {
	geo3dml::Model* WrapGeometry(geo3dml::ObjectFactory& factory, geo3dml::Geometry* geometry, const std::string& name) {
		geo3dml::Model* model = factory.NewModel();
		model->SetName(name);
		geo3dml::FeatureClass* featureClass = factory.NewFeatureClass();
		featureClass->SetName(name + "-class");
		geo3dml::Feature* feature = factory.NewFeature();
		feature->SetName(name + "-feature");
		feature->SetGeometry(geometry);
		featureClass->AddFeature(feature);
		model->AddFeatureClass(featureClass);
		return model;
	}

	void ExpectModelRoundTrip(geo3dml::Model* model, const std::string& fileName) {
		std::filesystem::path filePath = g3dtest::TempOutputDir() / fileName;
		g3dxml::XMLWriter writer;
		ASSERT_TRUE(writer.Write(model, filePath.string(), g3dxml::Schema_2_0)) << writer.Error();
		g3dxml::XMLReader reader;
		geo3dml::Object* loaded = reader.LoadXMLFile(filePath.string());
		ASSERT_TRUE(reader.IsOK()) << reader.Error();
		ASSERT_NE(loaded, nullptr);
		geo3dml::Model* reloaded = dynamic_cast<geo3dml::Model*>(loaded);
		if (reloaded == nullptr) {
			delete loaded;
			FAIL() << "Reloaded object is not a Model.";
			return;
		}
		g3dtest::ExpectSameModel(model, reloaded);
		delete loaded;
	}

	geo3dml::TIN* BuildTIN(geo3dml::ObjectFactory& factory) {
		geo3dml::TIN* tin = factory.NewTIN();
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		tin->AppendVertex(1, 1, 0.5);
		tin->AppendTriangle(0, 1, 2);
		tin->AppendTriangle(1, 3, 2);
		return tin;
	}
}

TEST(RoundTripTest, ExampleModelDrill) {
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile((g3dtest::Example1Dir() / "model_drill.xml").string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object);
	ASSERT_NE(model, nullptr);
	ExpectModelRoundTrip(model, "roundtrip-drill.xml");
	delete object;
}

TEST(RoundTripTest, ExampleModelSection) {
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile((g3dtest::Example1Dir() / "model_section.xml").string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object);
	ASSERT_NE(model, nullptr);
	ExpectModelRoundTrip(model, "roundtrip-section.xml");
	delete object;
}

TEST(RoundTripTest, ExampleModelVolume1) {
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile((g3dtest::Example1Dir() / "model_Volume_1.xml").string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object);
	ASSERT_NE(model, nullptr);
	ExpectModelRoundTrip(model, "roundtrip-volume1.xml");
	delete object;
}

TEST(RoundTripTest, ExampleModelVolume2) {
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile((g3dtest::Example1Dir() / "model_Volume_2.xml").string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object);
	ASSERT_NE(model, nullptr);
	ExpectModelRoundTrip(model, "roundtrip-volume2.xml");
	delete object;
}

TEST(RoundTripTest, ExampleProject) {
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile((g3dtest::Example1Dir() / "project.xml").string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(object);
	ASSERT_NE(project, nullptr);

	std::filesystem::path outputDir = g3dtest::TempOutputDir() / "roundtrip-project";
	std::filesystem::create_directories(outputDir);
	std::filesystem::path outputFile = outputDir / "project.xml";
	g3dxml::XMLWriter writer;
	ASSERT_TRUE(writer.Write(project, outputFile.string(), g3dxml::Schema_2_0)) << writer.Error();

	g3dxml::XMLReader reloadReader;
	geo3dml::Object* reloadedObject = reloadReader.LoadXMLFile(outputFile.string());
	ASSERT_TRUE(reloadReader.IsOK()) << reloadReader.Error();
	ASSERT_NE(reloadedObject, nullptr);
	geo3dml::Project* reloaded = dynamic_cast<geo3dml::Project*>(reloadedObject);
	ASSERT_NE(reloaded, nullptr);
	EXPECT_EQ(reloaded->GetName(), project->GetName());
	ASSERT_EQ(reloaded->GetModelCount(), project->GetModelCount());
	EXPECT_EQ(reloaded->GetMapCount(), project->GetMapCount());
	for (int i = 0; i < project->GetModelCount(); ++i) {
		g3dtest::ExpectSameModel(project->GetModelAt(i), reloaded->GetModelAt(i));
	}
	delete reloadedObject;
	delete object;
}

TEST(RoundTripTest, Point) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Point* point = factory.NewPoint();
	point->SetPosition(1.5, -2.25, 3.125);
	geo3dml::Model* model = WrapGeometry(factory, point, "point-model");
	ExpectModelRoundTrip(model, "roundtrip-point.xml");
	delete model;
}

TEST(RoundTripTest, MultiPoint) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::MultiPoint* multiPoint = factory.NewMultiPoint();
	multiPoint->AddPoint(0, 0, 0);
	multiPoint->AddPoint(1.25, 2.5, -3.75);
	multiPoint->AddPoint(-4, 5.5, 6);
	geo3dml::Model* model = WrapGeometry(factory, multiPoint, "multipoint-model");
	ExpectModelRoundTrip(model, "roundtrip-multipoint.xml");
	delete model;
}

TEST(RoundTripTest, LineString) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::LineString* line = factory.NewLineString();
	line->AddVertex(0, 0, 0);
	line->AddVertex(1, 2, 3);
	line->AddVertex(4, 5.5, 6);
	line->AddVertex(7, 8, -9.25);
	geo3dml::Model* model = WrapGeometry(factory, line, "linestring-model");
	ExpectModelRoundTrip(model, "roundtrip-linestring.xml");
	delete model;
}

TEST(RoundTripTest, MultiLineString) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::MultiLineString* multiLine = factory.NewMultiLineString();
	geo3dml::LineString* line1 = factory.NewLineString();
	line1->AddVertex(0, 0, 0);
	line1->AddVertex(1, 1, 1);
	line1->AddVertex(2, 2, 2);
	multiLine->AddLineString(line1);
	delete line1;
	geo3dml::LineString* line2 = factory.NewLineString();
	line2->AddVertex(10, 10, 10);
	line2->AddVertex(20, 20, 20);
	multiLine->AddLineString(line2);
	delete line2;
	geo3dml::Model* model = WrapGeometry(factory, multiLine, "multilinestring-model");
	ExpectModelRoundTrip(model, "roundtrip-multilinestring.xml");
	delete model;
}

TEST(RoundTripTest, TIN) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TIN* tin = BuildTIN(factory);
	geo3dml::Model* model = WrapGeometry(factory, tin, "tin-model");
	ExpectModelRoundTrip(model, "roundtrip-tin.xml");
	delete model;
}

TEST(RoundTripTest, TINWithVertexProperties) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TIN* tin = BuildTIN(factory);

	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field elevation;
	elevation.Name("elevation").DataType(geo3dml::Field::Double);
	property->CheckOrAddFieldAndFillDefaultValues(elevation, 4, 0.0);
	property->DoubleValue("elevation", 0, 1.25);
	property->DoubleValue("elevation", 1, -2.5);
	property->DoubleValue("elevation", 2, 3.75);
	property->DoubleValue("elevation", 3, 100.125);
	geo3dml::Field code;
	code.Name("code").DataType(geo3dml::Field::Integer);
	property->CheckOrAddFieldAndFillDefaultValues(code, 4, 0);
	property->IntValue("code", 0, 7);
	property->IntValue("code", 1, -3);
	property->IntValue("code", 2, 42);
	property->IntValue("code", 3, 0);
	geo3dml::Field label;
	label.Name("label").DataType(geo3dml::Field::Text);
	property->CheckOrAddFieldAndFillDefaultValues(label, 4, 0, 0, false, "");
	property->TextValue("label", 0, "alpha");
	property->TextValue("label", 1, "beta");
	property->TextValue("label", 2, "gamma");
	property->TextValue("label", 3, "delta");
	tin->SetProperty(property, geo3dml::ShapeProperty::Vertex);

	geo3dml::Model* model = WrapGeometry(factory, tin, "tin-property-model");
	ExpectModelRoundTrip(model, "roundtrip-tin-property.xml");
	delete model;
}

TEST(RoundTripTest, MultiTIN) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::MultiTIN* multiTIN = factory.NewMultiTIN();
	geo3dml::TIN* tin1 = BuildTIN(factory);
	multiTIN->AddTIN(tin1);
	delete tin1;
	geo3dml::TIN* tin2 = factory.NewTIN();
	tin2->AppendVertex(10, 10, 10);
	tin2->AppendVertex(11, 10, 10);
	tin2->AppendVertex(10, 11, 10);
	tin2->AppendTriangle(0, 1, 2);
	multiTIN->AddTIN(tin2);
	delete tin2;
	geo3dml::Model* model = WrapGeometry(factory, multiTIN, "multitin-model");
	ExpectModelRoundTrip(model, "roundtrip-multitin.xml");
	delete model;
}

TEST(RoundTripTest, RectifiedGrid) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(
		geo3dml::Point3D(10, 20, 30), 1.0, 2.0, 3.0, 2, 3, 4);
	geo3dml::Model* model = WrapGeometry(factory, grid, "rectifiedgrid-model");
	ExpectModelRoundTrip(model, "roundtrip-rectifiedgrid.xml");
	delete model;
}

TEST(RoundTripTest, CuboidVolume) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CuboidVolume* volume = factory.NewCuboidVolume();
	for (int i = 0; i < 8; ++i) {
		volume->AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	volume->AppendCuboid(0, 1, 2, 3, 4, 5, 6, 7);
	geo3dml::Model* model = WrapGeometry(factory, volume, "cuboid-model");
	ExpectModelRoundTrip(model, "roundtrip-cuboid.xml");
	delete model;
}

TEST(RoundTripTest, TetrahedronVolume) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TetrahedronVolume* volume = factory.NewTetrahedronVolume();
	volume->AppendVertex(0, 0, 0);
	volume->AppendVertex(1, 0, 0);
	volume->AppendVertex(0, 1, 0);
	volume->AppendVertex(0, 0, 1);
	volume->AppendTetrahedron(0, 1, 2, 3);
	geo3dml::Model* model = WrapGeometry(factory, volume, "tetrahedron-model");
	ExpectModelRoundTrip(model, "roundtrip-tetrahedron.xml");
	delete model;
}

TEST(RoundTripTest, TriangularPrismVolume) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TriangularPrismVolume* volume = factory.NewTriangularPrismVolume();
	volume->AppendVertex(0, 0, 1);
	volume->AppendVertex(1, 0, 1);
	volume->AppendVertex(0, 1, 1);
	volume->AppendVertex(0, 0, 0);
	volume->AppendVertex(1, 0, 0);
	volume->AppendVertex(0, 1, 0);
	volume->AppendPrism(0, 1, 2, 3, 4, 5);
	geo3dml::Model* model = WrapGeometry(factory, volume, "prism-model");
	ExpectModelRoundTrip(model, "roundtrip-prism.xml");
	delete model;
}

TEST(RoundTripTest, TruncatedRegularGrid) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TruncatedRegularGrid* grid = factory.NewTruncatedRegularGrid();
	grid->SetPlaneGridOrigin(geo3dml::Point3D(1, 2, 3));
	grid->SetPlaneGridAzimuth(30);
	grid->SetPlaneGridCellSize(10, 20);
	grid->SetPlaneGridCellNumber(5, 6);
	for (int i = 0; i < 8; ++i) {
		grid->AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	grid->AppendFace({ 0, 1, 2, 3 });
	grid->AppendFace({ 4, 5, 6, 7 });
	grid->AppendFace({ 0, 1, 5, 4 });
	grid->AppendFace({ 1, 2, 6, 5 });
	grid->AppendFace({ 2, 3, 7, 6 });
	grid->AppendFace({ 3, 0, 4, 7 });
	grid->AppendCell({ 0, 1, 2, 3, 4, 5 }, 1, 2, 3);
	geo3dml::Model* model = WrapGeometry(factory, grid, "trgrid-model");
	ExpectModelRoundTrip(model, "roundtrip-trgrid.xml");
	delete model;
}