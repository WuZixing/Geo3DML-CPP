#include <gtest/gtest.h>

#include <g3dsqlite/Reader.h>
#include <g3dsqlite/Writer.h>
#include <g3dxml/XMLReader.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Feature.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/FeatureRelation.h>
#include <geo3dml/FeatureTypeStyle.h>
#include <geo3dml/FieldValue.h>
#include <geo3dml/Layer.h>
#include <geo3dml/Map.h>
#include <geo3dml/Project.h>
#include <geo3dml/Style.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/StyleRuleEqualTo.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/Texture.h>
#include <geo3dml/TIN.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "SQLiteConnection.h"
#include "TestEnv.h"
#include "XMLExport.h"

namespace {

	class WriterReaderTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
		}

		void TearDown() override {
			std::filesystem::remove(filePath_);
		}

		std::string filePath_;
		geo3dml::DefaultObjectFactory factory_;
	};

	std::string FirstBaseTextureURI(geo3dml::Project* project) {
		for (int m = 0; m < project->GetMapCount(); ++m) {
			geo3dml::Map* map = project->GetMapAt(m);
			for (int l = 0; l < map->GetLayerCount(); ++l) {
				geo3dml::Layer* layer = map->GetLayerAt(l);
				for (int s = 0; s < layer->GetStyleCount(); ++s) {
					geo3dml::Style* style = layer->GetStyleAt(s);
					for (int r = 0; r < style->GetRuleCount(); ++r) {
						geo3dml::SurfaceSymbolizer* sym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(style->GetRuleAt(r)->GetSymbolizer());
						if (sym == nullptr) {
							continue;
						}
						const std::string& uri = sym->GetFrontMaterial().GetBaseTexture().GetImageURI();
						if (!uri.empty()) {
							return uri;
						}
					}
				}
			}
		}
		return "";
	}

	TEST_F(WriterReaderTest, SyntheticProjectRoundTrip) {
		geo3dml::Project project;
		project.SetID("project-rt");
		project.SetName("往返工程");
		geo3dml::ProjectMetadata projectMetadata;
		projectMetadata.SetDescription("工程描述");
		projectMetadata.SetProjectName("工作项目");
		project.SetMetadata(projectMetadata);
		project.GetSceneStyle().SetBackgroundColor(geo3dml::Color(1, 2, 3, 255));

		geo3dml::Model* model = factory_.NewModel();
		model->SetID("model-rt");
		model->SetName("模型一");
		model->SetType(geo3dml::Model::Model3D);
		geo3dml::ModelMetadata modelMetadata;
		modelMetadata.SetCoordRefSysID("EPSG");
		modelMetadata.SetCoordRefSysParam("4526");
		modelMetadata.SetVerticalRefSysCategory("国家高程系");
		modelMetadata.SetVerticalRefSysValue("1985年国家高程系");
		modelMetadata.SetToolName("测试工具");
		model->SetMetadata(modelMetadata);

		geo3dml::FeatureClass* tinClass = factory_.NewFeatureClass();
		tinClass->SetID("fc-tin-rt");
		tinClass->SetName("边界面");
		tinClass->AddField(geo3dml::Field().Name("lithology").DataType(geo3dml::Field::Category));
		geo3dml::Feature* tinFeature = factory_.NewFeature();
		tinFeature->SetID("feature-tin-rt");
		tinFeature->SetName("边界面要素");
		tinFeature->SetField(geo3dml::FieldValue("lithology", std::string("砂岩")));
		geo3dml::TIN* tin = factory_.NewTIN();
		tin->SetID("tin-rt");
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(10, 0, -5);
		tin->AppendVertex(0, 10, -10);
		tin->AppendVertex(10, 10, -15);
		tin->AppendTriangle(0, 1, 2);
		tin->AppendTriangle(1, 3, 2);
		geo3dml::ShapeProperty* vertexProperty = factory_.NewShapeProperty();
		vertexProperty->SetID("prop-vertex-rt");
		vertexProperty->Target("tin-rt", geo3dml::ShapeProperty::Vertex);
		vertexProperty->AddField(geo3dml::Field().Name("depth").DataType(geo3dml::Field::Double).Uom("m"));
		vertexProperty->DoubleValue(0, 0, 0);
		vertexProperty->DoubleValue(0, 1, -5);
		vertexProperty->DoubleValue(0, 2, -10);
		vertexProperty->DoubleValue(0, 3, -15);
		tin->SetProperty(vertexProperty, geo3dml::ShapeProperty::Vertex);
		geo3dml::ShapeProperty* faceProperty = factory_.NewShapeProperty();
		faceProperty->SetID("prop-face-rt");
		faceProperty->Target("tin-rt", geo3dml::ShapeProperty::Face);
		faceProperty->AddField(geo3dml::Field().Name("zone").DataType(geo3dml::Field::Integer));
		faceProperty->IntValue(0, 0, 1);
		faceProperty->IntValue(0, 1, 2);
		tin->SetProperty(faceProperty, geo3dml::ShapeProperty::Face);
		tinFeature->SetGeometry(tin);
		tinClass->AddFeature(tinFeature);
		model->AddFeatureClass(tinClass);

		geo3dml::FeatureClass* pointClass = factory_.NewFeatureClass();
		pointClass->SetID("fc-point-rt");
		pointClass->SetName("钻孔");
		pointClass->AddField(geo3dml::Field().Name("depth").DataType(geo3dml::Field::Double).NoDataValue("-9999.25"));
		pointClass->AddField(geo3dml::Field().Name("valid").DataType(geo3dml::Field::Boolean));
		geo3dml::Feature* pointFeature = factory_.NewFeature();
		pointFeature->SetID("feature-point-rt");
		pointFeature->SetField(geo3dml::FieldValue("depth", -9999.25));
		pointFeature->SetField(geo3dml::FieldValue("valid", true));
		geo3dml::Point* point = factory_.NewPoint();
		point->SetID("point-rt");
		point->SetPosition(38500010.5, 4000020.25, -100.75);
		pointFeature->SetGeometry(point);
		pointClass->AddFeature(pointFeature);
		model->AddFeatureClass(pointClass);

		geo3dml::FeatureRelation* relation = new geo3dml::FeatureRelation(geo3dml::FeatureRelation::RelationType::CONTACT);
		relation->SetID("relation-rt");
		relation->SetName("接触关系");
		relation->SetSourceFeatureId("feature-tin-rt");
		relation->SetSourceRole("上覆");
		relation->SetTargetRole("下伏");
		relation->AddTargetFeatureId("feature-point-rt");
		model->AddFeatureRelation(relation);
		project.AddModel(model);

		geo3dml::Map* map = factory_.NewMap();
		map->SetID("map-rt");
		map->SetName("地质图");
		geo3dml::Layer* layer = factory_.NewLayer();
		layer->SetID("layer-rt");
		layer->SetName("边界面图层");
		layer->SetBindingFeatureClassID("fc-tin-rt");
		geo3dml::FeatureTypeStyle* style = new geo3dml::FeatureTypeStyle();
		style->SetID("style-rt");
		style->SetName("砂岩样式");
		geo3dml::StyleRuleEqualTo* rule = new geo3dml::StyleRuleEqualTo("lithology", "砂岩");
		geo3dml::SurfaceSymbolizer* symbolizer = new geo3dml::SurfaceSymbolizer();
		geo3dml::PBRMaterial material;
		material.SetBaseColor(geo3dml::Color(200, 150, 100, 255));
		symbolizer->SetFrontMaterial(material);
		rule->SetSymbolizer(symbolizer);
		style->AddRule(rule);
		layer->AddStyle(style);
		map->AddLayer(layer);
		project.AddMap(map);

		g3dsqlite::Writer writer;
		g3dsqlite::WriteOptions options;
		options.schemaVersion = g3dxml::Schema_2_x;
		ASSERT_TRUE(writer.WriteProject(project, filePath_, options)) << writer.Error();

		g3dsqlite::Reader reader(&factory_);
		std::unique_ptr<geo3dml::Object> loaded(reader.LoadFile(filePath_));
		ASSERT_NE(loaded, nullptr) << reader.Error();
		geo3dml::Project* loadedProject = dynamic_cast<geo3dml::Project*>(loaded.get());
		ASSERT_NE(loadedProject, nullptr);
		EXPECT_EQ(loadedProject->GetID(), "project-rt");
		EXPECT_EQ(loadedProject->GetName(), "往返工程");
		EXPECT_EQ(loadedProject->GetMetadata().GetProjectName(), "工作项目");
		EXPECT_EQ(loadedProject->GetSceneStyle().GetBackgroundColor().r(), 1);
		ASSERT_EQ(loadedProject->GetModelCount(), 1);
		geo3dml::Model* loadedModel = loadedProject->GetModelAt(0);
		EXPECT_EQ(loadedModel->GetID(), "model-rt");
		EXPECT_EQ(loadedModel->GetType(), geo3dml::Model::Model3D);
		EXPECT_EQ(loadedModel->GetMetadata().GetCoordRefSysParam(), "4526");
		EXPECT_EQ(loadedModel->GetMetadata().GetVerticalRefSysValue(), "1985年国家高程系");
		EXPECT_EQ(loadedModel->GetMetadata().GetToolName(), "测试工具");
		ASSERT_EQ(loadedModel->GetFeatureClassCount(), 2);

		geo3dml::FeatureClass* loadedTinClass = loadedModel->GetFeatureClassAt(0);
		EXPECT_EQ(loadedTinClass->GetID(), "fc-tin-rt");
		ASSERT_EQ(loadedTinClass->GetFeatureCount(), 1);
		geo3dml::Feature* loadedTinFeature = loadedTinClass->GetFeatureAt(0);
		EXPECT_EQ(loadedTinFeature->GetID(), "feature-tin-rt");
		EXPECT_EQ(loadedTinFeature->GetField("lithology")->GetString(), "砂岩");
		geo3dml::TIN* loadedTin = dynamic_cast<geo3dml::TIN*>(loadedTinFeature->GetGeometry());
		ASSERT_NE(loadedTin, nullptr);
		EXPECT_EQ(loadedTin->GetID(), "tin-rt");
		ASSERT_EQ(loadedTin->GetVertexCount(), 4);
		double x = 0, y = 0, z = 0;
		loadedTin->GetVertexAt(3, x, y, z);
		EXPECT_DOUBLE_EQ(x, 10);
		EXPECT_DOUBLE_EQ(y, 10);
		EXPECT_DOUBLE_EQ(z, -15);
		geo3dml::ShapeProperty* loadedVertexProperty = loadedTin->GetProperty(geo3dml::ShapeProperty::Vertex);
		ASSERT_NE(loadedVertexProperty, nullptr);
		EXPECT_EQ(loadedVertexProperty->GetID(), "prop-vertex-rt");
		EXPECT_EQ(loadedVertexProperty->GetValueCount(0), 4);
		EXPECT_DOUBLE_EQ(loadedVertexProperty->DoubleValue("depth", 2), -10);
		EXPECT_EQ(loadedVertexProperty->GetFieldAt(0).Uom(), "m");
		geo3dml::ShapeProperty* loadedFaceProperty = loadedTin->GetProperty(geo3dml::ShapeProperty::Face);
		ASSERT_NE(loadedFaceProperty, nullptr);
		EXPECT_EQ(loadedFaceProperty->IntValue("zone", 1), 2);

		geo3dml::FeatureClass* loadedPointClass = loadedModel->GetFeatureClassAt(1);
		ASSERT_EQ(loadedPointClass->GetFeatureCount(), 1);
		geo3dml::Feature* loadedPointFeature = loadedPointClass->GetFeatureAt(0);
		EXPECT_DOUBLE_EQ(loadedPointFeature->GetField("depth")->GetDouble(), -9999.25);
		EXPECT_TRUE(loadedPointFeature->GetField("valid")->GetBool());
		geo3dml::Point* loadedPoint = dynamic_cast<geo3dml::Point*>(loadedPointFeature->GetGeometry());
		ASSERT_NE(loadedPoint, nullptr);
		EXPECT_DOUBLE_EQ(loadedPoint->GetX(), 38500010.5);
		EXPECT_DOUBLE_EQ(loadedPoint->GetY(), 4000020.25);
		EXPECT_DOUBLE_EQ(loadedPoint->GetZ(), -100.75);

		ASSERT_EQ(loadedModel->GetFeatureRelationCount(), 1);
		geo3dml::FeatureRelation* loadedRelation = loadedModel->GetFeatureRelation(0);
		EXPECT_EQ(loadedRelation->GetID(), "relation-rt");
		EXPECT_EQ(loadedRelation->GetRelationType(), geo3dml::FeatureRelation::RelationType::CONTACT);
		EXPECT_EQ(loadedRelation->GetSourceFeatureId(), "feature-tin-rt");
		EXPECT_EQ(loadedRelation->GetSourceRole(), "上覆");
		ASSERT_EQ(loadedRelation->GetTargetFeatureCount(), 1);
		EXPECT_EQ(loadedRelation->GetTargetFeatureId(0), "feature-point-rt");

		ASSERT_EQ(loadedProject->GetMapCount(), 1);
		geo3dml::Map* loadedMap = loadedProject->GetMapAt(0);
		ASSERT_EQ(loadedMap->GetLayerCount(), 1);
		geo3dml::Layer* loadedLayer = loadedMap->GetLayerAt(0);
		EXPECT_EQ(loadedLayer->GetBindingFeatureClassID(), "fc-tin-rt");
		EXPECT_NE(loadedLayer->GetBindingFeatureClass(), nullptr);
		ASSERT_EQ(loadedLayer->GetStyleCount(), 1);
		geo3dml::Style* loadedStyle = loadedLayer->GetStyleAt(0);
		EXPECT_EQ(loadedStyle->GetID(), "style-rt");
		ASSERT_EQ(loadedStyle->GetRuleCount(), 1);
		geo3dml::StyleRuleEqualTo* loadedRule = dynamic_cast<geo3dml::StyleRuleEqualTo*>(loadedStyle->GetRuleAt(0));
		ASSERT_NE(loadedRule, nullptr);
		EXPECT_EQ(loadedRule->GetValueLiteral(), "砂岩");
	}

	TEST_F(WriterReaderTest, StandaloneModelRoundTrip) {
		geo3dml::Model model;
		model.SetID("model-standalone");
		model.SetName("独立模型");
		geo3dml::ModelMetadata metadata;
		metadata.SetCoordRefSysID("EPSG:4326");
		model.SetMetadata(metadata);
		geo3dml::FeatureClass* featureClass = factory_.NewFeatureClass();
		featureClass->SetID("fc-standalone");
		featureClass->SetName("points");
		geo3dml::Feature* feature = factory_.NewFeature();
		feature->SetID("feature-standalone");
		geo3dml::Point* point = factory_.NewPoint();
		point->SetID("point-standalone");
		point->SetPosition(116.5, 39.9, 50);
		feature->SetGeometry(point);
		featureClass->AddFeature(feature);
		model.AddFeatureClass(featureClass);

		g3dsqlite::Writer writer;
		g3dsqlite::WriteOptions options;
		options.schemaVersion = g3dxml::Schema_1_0;
		ASSERT_TRUE(writer.WriteModel(model, filePath_, options)) << writer.Error();

		g3dsqlite::Reader reader(&factory_);
		std::unique_ptr<geo3dml::Object> loaded(reader.LoadFile(filePath_));
		ASSERT_NE(loaded, nullptr) << reader.Error();
		geo3dml::Model* loadedModel = dynamic_cast<geo3dml::Model*>(loaded.get());
		ASSERT_NE(loadedModel, nullptr);
		EXPECT_EQ(loadedModel->GetID(), "model-standalone");
		EXPECT_EQ(loadedModel->GetMetadata().GetCoordRefSysID(), "EPSG:4326");
		ASSERT_EQ(loadedModel->GetFeatureClassCount(), 1);
		ASSERT_EQ(loadedModel->GetFeatureClassAt(0)->GetFeatureCount(), 1);
		geo3dml::Point* loadedPoint = dynamic_cast<geo3dml::Point*>(loadedModel->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry());
		ASSERT_NE(loadedPoint, nullptr);
		EXPECT_DOUBLE_EQ(loadedPoint->GetX(), 116.5);
	}

	TEST_F(WriterReaderTest, PreviewGeometryOption) {
		geo3dml::Model model;
		model.SetID("model-preview");
		geo3dml::FeatureClass* featureClass = factory_.NewFeatureClass();
		featureClass->SetID("fc-preview");
		featureClass->SetName("tin");
		geo3dml::Feature* feature = factory_.NewFeature();
		feature->SetID("feature-preview");
		geo3dml::TIN* tin = factory_.NewTIN();
		tin->SetID("tin-preview");
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		tin->AppendTriangle(0, 1, 2);
		feature->SetGeometry(tin);
		featureClass->AddFeature(feature);
		model.AddFeatureClass(featureClass);

		g3dsqlite::Writer writer;
		g3dsqlite::WriteOptions options;
		options.previewGeometry = true;
		ASSERT_TRUE(writer.WriteModel(model, filePath_, options)) << writer.Error();

		g3dsqlite::SQLiteConnection connection;
		ASSERT_TRUE(connection.Open(filePath_, true));
		g3dsqlite::SQLiteStatement statement;
		ASSERT_TRUE(connection.Prepare("SELECT geom IS NOT NULL FROM fc_tin_1;", statement));
		ASSERT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
		EXPECT_EQ(statement.ColumnInt(0), 1);
		connection.Close();

		g3dsqlite::Reader reader(&factory_);
		std::unique_ptr<geo3dml::Object> loaded(reader.LoadFile(filePath_));
		ASSERT_NE(loaded, nullptr) << reader.Error();
		geo3dml::Model* loadedModel = dynamic_cast<geo3dml::Model*>(loaded.get());
		ASSERT_NE(loadedModel, nullptr);
		geo3dml::Geometry* geometry = loadedModel->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry();
		EXPECT_NE(dynamic_cast<geo3dml::TIN*>(geometry), nullptr);
	}

	TEST_F(WriterReaderTest, Example1XMLToGeoPackageRoundTrip) {
		std::string xmlPath = (g3dtest::Example1Dir() / "project.xml").string();
		g3dxml::XMLReader xmlReader(&factory_);
		std::unique_ptr<geo3dml::Object> xmlObject(xmlReader.LoadXMLFile(xmlPath));
		ASSERT_NE(xmlObject, nullptr) << xmlReader.Error();
		geo3dml::Project* xmlProject = dynamic_cast<geo3dml::Project*>(xmlObject.get());
		ASSERT_NE(xmlProject, nullptr);

		g3dsqlite::Writer writer;
		g3dsqlite::WriteOptions options;
		options.schemaVersion = g3dxml::Schema_2_0;
		options.sourceDirectory = g3dtest::Example1Dir().string();
		ASSERT_TRUE(writer.WriteProject(*xmlProject, filePath_, options)) << writer.Error();

		g3dsqlite::Reader reader(&factory_);
		std::unique_ptr<geo3dml::Object> loaded(reader.LoadFile(filePath_));
		ASSERT_NE(loaded, nullptr) << reader.Error();
		geo3dml::Project* gpkgProject = dynamic_cast<geo3dml::Project*>(loaded.get());
		ASSERT_NE(gpkgProject, nullptr);

		EXPECT_EQ(gpkgProject->GetID(), xmlProject->GetID());
		ASSERT_EQ(gpkgProject->GetModelCount(), xmlProject->GetModelCount());
		for (int m = 0; m < xmlProject->GetModelCount(); ++m) {
			geo3dml::Model* xmlModel = xmlProject->GetModelAt(m);
			geo3dml::Model* gpkgModel = gpkgProject->GetModelAt(m);
			EXPECT_EQ(gpkgModel->GetID(), xmlModel->GetID());
			EXPECT_EQ(gpkgModel->GetName(), xmlModel->GetName());
			EXPECT_EQ(gpkgModel->GetType(), xmlModel->GetType());
			EXPECT_EQ(gpkgModel->GetMetadata().GetCoordRefSysID(), xmlModel->GetMetadata().GetCoordRefSysID());
			EXPECT_EQ(gpkgModel->GetMetadata().GetCoordRefSysParam(), xmlModel->GetMetadata().GetCoordRefSysParam());
			ASSERT_EQ(gpkgModel->GetFeatureClassCount(), xmlModel->GetFeatureClassCount());
			for (int f = 0; f < xmlModel->GetFeatureClassCount(); ++f) {
				geo3dml::FeatureClass* xmlClass = xmlModel->GetFeatureClassAt(f);
				geo3dml::FeatureClass* gpkgClass = gpkgModel->GetFeatureClassAt(f);
				EXPECT_EQ(gpkgClass->GetID(), xmlClass->GetID());
				EXPECT_EQ(gpkgClass->GetFieldCount(), xmlClass->GetFieldCount());
				ASSERT_EQ(gpkgClass->GetFeatureCount(), xmlClass->GetFeatureCount());
				for (int i = 0; i < xmlClass->GetFeatureCount(); ++i) {
					geo3dml::Feature* xmlFeature = xmlClass->GetFeatureAt(i);
					geo3dml::Feature* gpkgFeature = gpkgClass->GetFeatureAt(i);
					EXPECT_EQ(gpkgFeature->GetID(), xmlFeature->GetID());
					geo3dml::Geometry* xmlGeometry = xmlFeature->GetGeometry();
					geo3dml::Geometry* gpkgGeometry = gpkgFeature->GetGeometry();
					if (xmlGeometry == nullptr) {
						EXPECT_EQ(gpkgGeometry, nullptr);
						continue;
					}
					ASSERT_NE(gpkgGeometry, nullptr);
					EXPECT_EQ(gpkgGeometry->GetID(), xmlGeometry->GetID());
					geo3dml::Box3D xmlBox = xmlGeometry->GetMinimumBoundingRectangle();
					geo3dml::Box3D gpkgBox = gpkgGeometry->GetMinimumBoundingRectangle();
					EXPECT_DOUBLE_EQ(gpkgBox.min.x, xmlBox.min.x);
					EXPECT_DOUBLE_EQ(gpkgBox.max.y, xmlBox.max.y);
					EXPECT_DOUBLE_EQ(gpkgBox.min.z, xmlBox.min.z);
					const geo3dml::ShapeProperty::SamplingTarget targets[] = {
						geo3dml::ShapeProperty::Vertex, geo3dml::ShapeProperty::Edge, geo3dml::ShapeProperty::Face, geo3dml::ShapeProperty::Voxel
					};
					for (geo3dml::ShapeProperty::SamplingTarget target : targets) {
						geo3dml::ShapeProperty* xmlProperty = xmlGeometry->GetProperty(target);
						geo3dml::ShapeProperty* gpkgProperty = gpkgGeometry->GetProperty(target);
						if (xmlProperty == nullptr) {
							EXPECT_EQ(gpkgProperty, nullptr);
							continue;
						}
						ASSERT_NE(gpkgProperty, nullptr);
						EXPECT_EQ(gpkgProperty->GetID(), xmlProperty->GetID());
						ASSERT_EQ(gpkgProperty->GetFieldCount(), xmlProperty->GetFieldCount());
						for (int p = 0; p < xmlProperty->GetFieldCount(); ++p) {
							const geo3dml::Field& xmlField = xmlProperty->GetFieldAt(p);
							EXPECT_EQ(gpkgProperty->GetValueCount(p), xmlProperty->GetValueCount(p));
							if (xmlField.DataType() == geo3dml::Field::Double && xmlProperty->GetValueCount(p) > 0) {
								EXPECT_DOUBLE_EQ(gpkgProperty->DoubleValue(p, 0), xmlProperty->DoubleValue(p, 0));
							}
						}
					}
				}
			}
			EXPECT_EQ(gpkgModel->GetFeatureRelationCount(), xmlModel->GetFeatureRelationCount());
		}
		ASSERT_EQ(gpkgProject->GetMapCount(), xmlProject->GetMapCount());
		for (int m = 0; m < xmlProject->GetMapCount(); ++m) {
			geo3dml::Map* xmlMap = xmlProject->GetMapAt(m);
			geo3dml::Map* gpkgMap = gpkgProject->GetMapAt(m);
			EXPECT_EQ(gpkgMap->GetID(), xmlMap->GetID());
			ASSERT_EQ(gpkgMap->GetLayerCount(), xmlMap->GetLayerCount());
			for (int l = 0; l < xmlMap->GetLayerCount(); ++l) {
				geo3dml::Layer* xmlLayer = xmlMap->GetLayerAt(l);
				geo3dml::Layer* gpkgLayer = gpkgMap->GetLayerAt(l);
				EXPECT_EQ(gpkgLayer->GetID(), xmlLayer->GetID());
				EXPECT_EQ(gpkgLayer->GetBindingFeatureClassID(), xmlLayer->GetBindingFeatureClassID());
				EXPECT_NE(gpkgLayer->GetBindingFeatureClass(), nullptr);
				EXPECT_EQ(gpkgLayer->GetStyleCount(), xmlLayer->GetStyleCount());
			}
		}
	}

	TEST_F(WriterReaderTest, GeoPackageToXMLRoundTripWithTexture) {
		std::filesystem::path textureDir = g3dtest::TempOutputDir() / "export-textures";
		std::filesystem::create_directories(textureDir);
		{
			std::ofstream imageFile(textureDir / "rock.png", std::ios::binary | std::ios::trunc);
			imageFile << "\x89PNG\r\n\x1a\nexport-test-image";
		}
		geo3dml::Project project;
		project.SetID("project-export");
		project.SetName("导出工程");
		geo3dml::Model* model = factory_.NewModel();
		model->SetID("model-export");
		model->SetName("导出模型");
		geo3dml::FeatureClass* featureClass = factory_.NewFeatureClass();
		featureClass->SetID("fc-export");
		featureClass->SetName("导出要素类");
		featureClass->AddField(geo3dml::Field().Name("depth").DataType(geo3dml::Field::Double));
		geo3dml::Feature* feature = factory_.NewFeature();
		feature->SetID("feature-export");
		feature->SetField(geo3dml::FieldValue("depth", 12.5));
		geo3dml::Point* point = factory_.NewPoint();
		point->SetID("point-export");
		point->SetPosition(100.25, 200.5, -300.75);
		feature->SetGeometry(point);
		featureClass->AddFeature(feature);
		model->AddFeatureClass(featureClass);
		project.AddModel(model);
		geo3dml::Map* map = factory_.NewMap();
		map->SetID("map-export");
		map->SetName("导出地图");
		geo3dml::Layer* layer = factory_.NewLayer();
		layer->SetID("layer-export");
		layer->SetBindingFeatureClassID("fc-export");
		geo3dml::FeatureTypeStyle* style = new geo3dml::FeatureTypeStyle();
		style->SetID("style-export");
		geo3dml::StyleRuleEqualTo* rule = new geo3dml::StyleRuleEqualTo("gml:id", "feature-export");
		geo3dml::SurfaceSymbolizer* symbolizer = new geo3dml::SurfaceSymbolizer();
		geo3dml::PBRMaterial material;
		geo3dml::Texture texture;
		texture.SetImageURI("rock.png");
		texture.SetImageMime("image/png");
		material.SetBaseTexture(texture);
		symbolizer->SetFrontMaterial(material);
		rule->SetSymbolizer(symbolizer);
		style->AddRule(rule);
		layer->AddStyle(style);
		map->AddLayer(layer);
		project.AddMap(map);

		g3dsqlite::Writer writer;
		g3dsqlite::WriteOptions options;
		options.sourceDirectory = textureDir.string();
		ASSERT_TRUE(writer.WriteProject(project, filePath_, options)) << writer.Error();

		std::filesystem::path exportDir = g3dtest::TempOutputDir() / "export-xml";
		std::filesystem::remove_all(exportDir);
		std::filesystem::create_directories(exportDir);
		std::string xmlPath = (exportDir / "project.xml").string();
		std::string errorMessage;
		ASSERT_TRUE(g3dsqlite::ExportGeoPackageToXML(filePath_, xmlPath, errorMessage)) << errorMessage;
		EXPECT_TRUE(std::filesystem::exists(exportDir / "rock.png"));

		g3dxml::XMLReader xmlReader(&factory_);
		std::unique_ptr<geo3dml::Object> reloaded(xmlReader.LoadXMLFile(xmlPath));
		ASSERT_NE(reloaded, nullptr) << xmlReader.Error();
		geo3dml::Project* reloadedProject = dynamic_cast<geo3dml::Project*>(reloaded.get());
		ASSERT_NE(reloadedProject, nullptr);
		ASSERT_EQ(reloadedProject->GetModelCount(), 1);
		geo3dml::Model* reloadedModel = reloadedProject->GetModelAt(0);
		EXPECT_EQ(reloadedModel->GetID(), "model-export");
		ASSERT_EQ(reloadedModel->GetFeatureClassCount(), 1);
		ASSERT_EQ(reloadedModel->GetFeatureClassAt(0)->GetFeatureCount(), 1);
		geo3dml::Feature* reloadedFeature = reloadedModel->GetFeatureClassAt(0)->GetFeatureAt(0);
		EXPECT_EQ(reloadedFeature->GetID(), "feature-export");
		EXPECT_DOUBLE_EQ(reloadedFeature->GetField("depth")->GetDouble(), 12.5);
		geo3dml::Point* reloadedPoint = dynamic_cast<geo3dml::Point*>(reloadedFeature->GetGeometry());
		ASSERT_NE(reloadedPoint, nullptr);
		EXPECT_DOUBLE_EQ(reloadedPoint->GetX(), 100.25);
		EXPECT_DOUBLE_EQ(reloadedPoint->GetZ(), -300.75);
		ASSERT_EQ(reloadedProject->GetMapCount(), 1);
		geo3dml::Layer* reloadedLayer = reloadedProject->GetMapAt(0)->GetLayerAt(0);
		ASSERT_EQ(reloadedLayer->GetStyleCount(), 1);
		geo3dml::StyleRuleEqualTo* reloadedRule = dynamic_cast<geo3dml::StyleRuleEqualTo*>(reloadedLayer->GetStyleAt(0)->GetRuleAt(0));
		ASSERT_NE(reloadedRule, nullptr);
		EXPECT_EQ(reloadedRule->GetValueLiteral(), "feature-export");
		geo3dml::SurfaceSymbolizer* reloadedSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(reloadedRule->GetSymbolizer());
		ASSERT_NE(reloadedSym, nullptr);
		EXPECT_EQ(std::filesystem::path(reloadedSym->GetFrontMaterial().GetBaseTexture().GetImageURI()).filename().string(), "rock.png");
		std::filesystem::remove_all(exportDir);
		std::filesystem::remove_all(textureDir);
	}

	TEST_F(WriterReaderTest, Example1GeoPackageToXMLRoundTrip) {
		std::string xmlPath = (g3dtest::Example1Dir() / "project.xml").string();
		g3dxml::XMLReader xmlReader(&factory_);
		std::unique_ptr<geo3dml::Object> xmlObject(xmlReader.LoadXMLFile(xmlPath));
		ASSERT_NE(xmlObject, nullptr) << xmlReader.Error();
		geo3dml::Project* xmlProject = dynamic_cast<geo3dml::Project*>(xmlObject.get());
		ASSERT_NE(xmlProject, nullptr);

		g3dsqlite::Writer writer;
		g3dsqlite::WriteOptions options;
		options.schemaVersion = g3dxml::Schema_2_0;
		options.sourceDirectory = g3dtest::Example1Dir().string();
		ASSERT_TRUE(writer.WriteProject(*xmlProject, filePath_, options)) << writer.Error();

		std::filesystem::path exportDir = g3dtest::TempOutputDir() / "example1-export-xml";
		std::filesystem::remove_all(exportDir);
		std::filesystem::create_directories(exportDir);
		std::string exportedXmlPath = (exportDir / "project.xml").string();
		std::string errorMessage;
		ASSERT_TRUE(g3dsqlite::ExportGeoPackageToXML(filePath_, exportedXmlPath, errorMessage)) << errorMessage;

		g3dxml::XMLReader reloadedReader(&factory_);
		std::unique_ptr<geo3dml::Object> reloadedObject(reloadedReader.LoadXMLFile(exportedXmlPath));
		ASSERT_NE(reloadedObject, nullptr) << reloadedReader.Error();
		geo3dml::Project* reloadedProject = dynamic_cast<geo3dml::Project*>(reloadedObject.get());
		ASSERT_NE(reloadedProject, nullptr);
		ASSERT_EQ(reloadedProject->GetModelCount(), xmlProject->GetModelCount());
		for (int m = 0; m < xmlProject->GetModelCount(); ++m) {
			geo3dml::Model* originalModel = xmlProject->GetModelAt(m);
			geo3dml::Model* reloadedModel = reloadedProject->GetModelAt(m);
			EXPECT_EQ(reloadedModel->GetID(), originalModel->GetID());
			ASSERT_EQ(reloadedModel->GetFeatureClassCount(), originalModel->GetFeatureClassCount());
			for (int f = 0; f < originalModel->GetFeatureClassCount(); ++f) {
				geo3dml::FeatureClass* originalClass = originalModel->GetFeatureClassAt(f);
				geo3dml::FeatureClass* reloadedClass = reloadedModel->GetFeatureClassAt(f);
				EXPECT_EQ(reloadedClass->GetID(), originalClass->GetID());
				ASSERT_EQ(reloadedClass->GetFeatureCount(), originalClass->GetFeatureCount());
				for (int i = 0; i < originalClass->GetFeatureCount(); ++i) {
					geo3dml::Feature* originalFeature = originalClass->GetFeatureAt(i);
					geo3dml::Feature* reloadedFeature = reloadedClass->GetFeatureAt(i);
					EXPECT_EQ(reloadedFeature->GetID(), originalFeature->GetID());
					geo3dml::Geometry* originalGeometry = originalFeature->GetGeometry();
					geo3dml::Geometry* reloadedGeometry = reloadedFeature->GetGeometry();
					if (originalGeometry == nullptr) {
						EXPECT_EQ(reloadedGeometry, nullptr);
						continue;
					}
					ASSERT_NE(reloadedGeometry, nullptr);
					geo3dml::Box3D originalBox = originalGeometry->GetMinimumBoundingRectangle();
					geo3dml::Box3D reloadedBox = reloadedGeometry->GetMinimumBoundingRectangle();
					EXPECT_DOUBLE_EQ(reloadedBox.min.x, originalBox.min.x);
					EXPECT_DOUBLE_EQ(reloadedBox.max.y, originalBox.max.y);
					EXPECT_DOUBLE_EQ(reloadedBox.min.z, originalBox.min.z);
				}
			}
			EXPECT_EQ(reloadedModel->GetFeatureRelationCount(), originalModel->GetFeatureRelationCount());
		}
		ASSERT_EQ(reloadedProject->GetMapCount(), xmlProject->GetMapCount());
		std::filesystem::remove_all(exportDir);
	}

	TEST_F(WriterReaderTest, Example1EmbeddedTextureMaterialization) {
		std::string gpkgPath = (g3dtest::DataDir() / "example-1.gpkg").string();
		ASSERT_TRUE(std::filesystem::exists(gpkgPath));

		g3dsqlite::Reader internalReader(&factory_);
		std::unique_ptr<geo3dml::Object> internalObject(internalReader.LoadFile(gpkgPath));
		ASSERT_NE(internalObject, nullptr) << internalReader.Error();
		geo3dml::Project* internalProject = dynamic_cast<geo3dml::Project*>(internalObject.get());
		ASSERT_NE(internalProject, nullptr);
		std::string internalURI = FirstBaseTextureURI(internalProject);
		ASSERT_FALSE(internalURI.empty());
		EXPECT_EQ(internalURI.compare(0, 13, "gpkg-texture:"), 0);

		g3dsqlite::Reader materializeReader(&factory_);
		std::unique_ptr<geo3dml::Object> materializedObject(materializeReader.LoadFile(gpkgPath, true));
		ASSERT_NE(materializedObject, nullptr) << materializeReader.Error();
		geo3dml::Project* materializedProject = dynamic_cast<geo3dml::Project*>(materializedObject.get());
		ASSERT_NE(materializedProject, nullptr);
		std::string materializedURI = FirstBaseTextureURI(materializedProject);
		ASSERT_FALSE(materializedURI.empty());
		EXPECT_NE(materializedURI.compare(0, 13, "gpkg-texture:"), 0);
		std::filesystem::path texturePath = std::filesystem::u8path(materializedURI);
		EXPECT_TRUE(std::filesystem::exists(texturePath));
		EXPECT_GT(std::filesystem::file_size(texturePath), 0u);
	}
}
