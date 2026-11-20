#include <gtest/gtest.h>
#include <g3dxml/XMLReader.h>
#include <g3dxml/XMLWriter.h>
#include <g3dxml/XMLGeometryWriter.h>
#include <g3dxml/XMLLayerWriter.h>
#include <g3dxml/XMLPointSymbolizerReader.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Project.h>
#include <geo3dml/Map.h>
#include <geo3dml/Layer.h>
#include <geo3dml/CuboidVolume.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/MultiPoint.h>
#include <geo3dml/Annotation.h>
#include <libxml/xmlreader.h>
#include <fstream>
#include <sstream>
#include "RoundTripHelper.h"

namespace {
	std::string ReadFileContent(const std::filesystem::path& path) {
		std::ifstream file(path, std::ios::binary);
		std::ostringstream buffer;
		buffer << file.rdbuf();
		return buffer.str();
	}
}

TEST(SerializationFixesTest, UnsupportedGeometryForSchemaFails) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CuboidVolume* volume = factory.NewCuboidVolume();
	for (int i = 0; i < 8; ++i) {
		volume->AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	volume->AppendCuboid(0, 1, 2, 3, 4, 5, 6, 7);
	geo3dml::Model* model = g3dtest::WrapGeometry(factory, volume, "volume-v1-model");
	std::filesystem::path filePath = g3dtest::TempOutputDir() / "serialization-volume-v1.xml";
	g3dxml::XMLWriter writer;
	EXPECT_FALSE(writer.Write(model, filePath.string(), g3dxml::Schema_1_0));
	EXPECT_FALSE(writer.Error().empty());
	delete model;
}

TEST(SerializationFixesTest, NullGeometryFails) {
	g3dxml::XMLGeometryWriter writer;
	std::ostringstream output;
	EXPECT_FALSE(writer.Write(nullptr, output, g3dxml::Schema_2_0));
	EXPECT_FALSE(writer.Error().empty());
}

TEST(SerializationFixesTest, GmlIdWithAlternatePrefixIsRead) {
	std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns:g32=\"http://www.opengis.net/gml/3.2\">"
		"<Name>alt-prefix</Name>"
		"<FeatureClasses><FeatureClass><GeoFeatureClass g32:id=\"fc\">"
		"<Features><Feature><GeoFeature g32:id=\"f\">"
		"<Geometry><Shape><GeoTin g32:id=\"alt-prefix-id\">"
		"<Vertices><Vertex>0 0 0</Vertex><Vertex>1 0 0</Vertex><Vertex>0 1 0</Vertex></Vertices>"
		"<Triangles><Triangle><VertexList>0 1 2</VertexList></Triangle></Triangles>"
		"</GeoTin></Shape></Geometry>"
		"</GeoFeature></Feature></Features>"
		"</GeoFeatureClass></FeatureClass></FeatureClasses></Geo3DModel>";
	std::string file = g3dtest::WriteTempFile("serialization-alt-prefix.xml", xml);
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile(file);
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object);
	ASSERT_NE(model, nullptr);
	geo3dml::Geometry* geometry = model->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry();
	ASSERT_NE(geometry, nullptr);
	EXPECT_EQ(geometry->GetID(), "alt-prefix-id");
	delete object;
}

TEST(SerializationFixesTest, InnerPointIdsAreValidNCNames) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::MultiPoint* multiPoint = factory.NewMultiPoint();
	multiPoint->AddPoint(0, 0, 0);
	multiPoint->AddPoint(1, 1, 1);
	geo3dml::Model* model = g3dtest::WrapGeometry(factory, multiPoint, "multipoint-id-model");
	std::filesystem::path filePath = g3dtest::WriteModelToFile(model, "serialization-multipoint-ids.xml");
	std::string content = ReadFileContent(filePath);
	EXPECT_EQ(content.find("gml:id=\"0\""), std::string::npos);
	EXPECT_NE(content.find("-p0"), std::string::npos);
	EXPECT_NE(content.find("-p1"), std::string::npos);
	geo3dml::Model* reloaded = g3dtest::LoadModelFromFile(filePath);
	ASSERT_NE(reloaded, nullptr);
	g3dtest::ExpectSameModel(model, reloaded);
	delete reloaded;
	delete model;
}

TEST(SerializationFixesTest, RectifiedGridOriginFormatAndPrecision) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(
		geo3dml::Point3D(1e-9, 123456.123456789, -1.23e-7), 1.0, 2.0, 3.0, 2, 3, 4);
	geo3dml::Model* model = g3dtest::WrapGeometry(factory, grid, "rectgrid-precision-model");
	std::filesystem::path filePath = g3dtest::WriteModelToFile(model, "serialization-rectgrid-precision.xml");
	std::string content = ReadFileContent(filePath);
	EXPECT_NE(content.find("<gml:origin>"), std::string::npos);
	EXPECT_NE(content.find("<gml:pos"), std::string::npos);
	geo3dml::Model* reloaded = g3dtest::LoadModelFromFile(filePath);
	ASSERT_NE(reloaded, nullptr);
	geo3dml::RectifiedGrid* reloadedGrid = dynamic_cast<geo3dml::RectifiedGrid*>(
		reloaded->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry());
	ASSERT_NE(reloadedGrid, nullptr);
	EXPECT_DOUBLE_EQ(reloadedGrid->Origin().x, 1e-9);
	EXPECT_DOUBLE_EQ(reloadedGrid->Origin().y, 123456.123456789);
	EXPECT_DOUBLE_EQ(reloadedGrid->Origin().z, -1.23e-7);
	delete reloaded;
	delete model;
}

TEST(SerializationFixesTest, LayerWriteDoesNotMutateLayer) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::FeatureClass* featureClass = factory.NewFeatureClass();
	featureClass->SetName("actor-class");
	geo3dml::Feature* feature = factory.NewFeature();
	feature->SetName("actor-feature");
	geo3dml::Point* point = factory.NewPoint();
	point->SetPosition(0, 0, 0);
	feature->SetGeometry(point);
	featureClass->AddFeature(feature);
	geo3dml::Layer* layer = factory.NewLayer();
	layer->SetName("actor-layer");
	layer->BindFeatureClass(featureClass);
	layer->BuildActorsFromFeatures(&factory);
	ASSERT_EQ(layer->GetStyleCount(), 0);
	ASSERT_GT(layer->GetActorCount(), 0);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	EXPECT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	EXPECT_EQ(layer->GetStyleCount(), 0);
	EXPECT_NE(output.str().find("<Styles>"), std::string::npos);
	delete layer;
	delete featureClass;
}

TEST(SerializationFixesTest, ProjectSubFileNamesSanitizedAndUnique) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Project* project = factory.NewProject();
	project->SetName("sanitize-project");
	geo3dml::Model* first = factory.NewModel();
	first->SetName("bad<>:\"/\\|?*name");
	geo3dml::Model* second = factory.NewModel();
	second->SetName("bad<>:\"/\\|?*name");
	project->AddModel(first);
	project->AddModel(second);
	std::filesystem::path outputDir = g3dtest::TempOutputDir() / "serialization-sanitize";
	std::filesystem::create_directories(outputDir);
	std::filesystem::path outputFile = outputDir / "project.xml";
	g3dxml::XMLWriter writer;
	ASSERT_TRUE(writer.Write(project, outputFile.string(), g3dxml::Schema_2_0)) << writer.Error();
	g3dxml::XMLReader reader;
	geo3dml::Object* reloadedObject = reader.LoadXMLFile(outputFile.string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(reloadedObject, nullptr);
	geo3dml::Project* reloaded = dynamic_cast<geo3dml::Project*>(reloadedObject);
	ASSERT_NE(reloaded, nullptr);
	ASSERT_EQ(reloaded->GetModelCount(), 2);
	EXPECT_EQ(reloaded->GetModelAt(0)->GetName(), "bad<>:\"/\\|?*name");
	EXPECT_EQ(reloaded->GetModelAt(1)->GetName(), "bad<>:\"/\\|?*name");
	delete reloadedObject;
	delete project;
}

TEST(SerializationFixesTest, FileWithoutGeo3DRootElementFails) {
	std::string file = g3dtest::WriteTempFile("serialization-no-root.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<root/>");
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile(file);
	EXPECT_EQ(object, nullptr);
	EXPECT_FALSE(reader.IsOK());
	EXPECT_NE(reader.Error().find("no Geo3DProject or Geo3DModel"), std::string::npos);
}

TEST(SerializationFixesTest, InvalidFeatureFieldValueFails) {
	std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns:gml=\"http://www.opengis.net/gml/3.2\" xmlns:swe=\"http://www.opengis.net/swe/2.0\">"
		"<Name>invalid-value</Name>"
		"<FeatureClasses><FeatureClass><GeoFeatureClass gml:id=\"fc\">"
		"<Schema><swe:field name=\"depth\"><swe:Quantity/></swe:field></Schema>"
		"<Features><Feature><GeoFeature gml:id=\"f\">"
		"<Fields><Field Name=\"depth\"><swe:Quantity><swe:value>abc</swe:value></swe:Quantity></Field></Fields>"
		"</GeoFeature></Feature></Features>"
		"</GeoFeatureClass></FeatureClass></FeatureClasses></Geo3DModel>";
	std::string file = g3dtest::WriteTempFile("serialization-invalid-value.xml", xml);
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile(file);
	EXPECT_EQ(object, nullptr);
	EXPECT_FALSE(reader.IsOK());
	EXPECT_FALSE(reader.Error().empty());
}

TEST(SerializationFixesTest, InvalidPointSymbolizerSizeFails) {
	std::string xml = "<root xmlns:se=\"http://www.opengis.net/se\">"
		"<GeoPointSymbolizer><se:Graphic><se:Size>abc</se:Size></se:Graphic></GeoPointSymbolizer></root>";
	xmlTextReaderPtr reader = xmlReaderForDoc(reinterpret_cast<const xmlChar*>(xml.c_str()), nullptr, "UTF-8", 0);
	ASSERT_NE(reader, nullptr);
	bool found = false;
	while (xmlTextReaderRead(reader) == 1) {
		if (xmlTextReaderNodeType(reader) == XML_READER_TYPE_ELEMENT
			&& std::string("GeoPointSymbolizer") == reinterpret_cast<const char*>(xmlTextReaderConstLocalName(reader))) {
			found = true;
			break;
		}
	}
	ASSERT_TRUE(found);
	geo3dml::DefaultObjectFactory factory;
	g3dxml::XMLPointSymbolizerReader symbolizerReader(&factory);
	geo3dml::PointSymbolizer* symbolizer = symbolizerReader.ReadPointSym(reader);
	EXPECT_EQ(symbolizer, nullptr);
	EXPECT_FALSE(symbolizerReader.IsOK());
	delete symbolizer;
	xmlFreeTextReader(reader);
}