#include <gtest/gtest.h>

#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Feature.h>
#include <geo3dml/FeatureRelation.h>
#include <filesystem>
#include <memory>
#include <string>

#include "Container.h"
#include "CRSRegistry.h"
#include "FeatureTableManager.h"
#include "HierarchyStore.h"
#include "MetadataStore.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class HierarchyStoreTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
			ASSERT_TRUE(container_.Create(filePath_)) << container_.Error();
		}

		void TearDown() override {
			container_.Close();
			std::filesystem::remove(filePath_);
		}

		int QueryInt(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnInt(0);
		}

		std::string QueryText(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnText(0);
		}

		std::string filePath_;
		g3dsqlite::Container container_;
		geo3dml::DefaultObjectFactory factory_;
	};

	TEST_F(HierarchyStoreTest, ProjectWriteAndSingleRowConstraint) {
		g3dsqlite::HierarchyStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		geo3dml::Project project;
		project.SetID("project-1");
		project.SetName("示例工程");
		geo3dml::ProjectMetadata metadata;
		metadata.SetProjectName("工作项目");
		metadata.SetProjectCode("P-001");
		metadata.SetDescription("工程描述");
		metadata.SetResponsibleIndividualName("张三");
		project.SetMetadata(metadata);
		std::int64_t projectRowId = 0;
		std::int64_t projectMetadataId = 0;
		ASSERT_TRUE(store.WriteProject(project, g3dxml::Schema_2_x, projectRowId, projectMetadataId)) << store.Error();
		EXPECT_EQ(QueryText("SELECT project_name FROM g3d_project WHERE id = " + std::to_string(projectRowId) + ";"), "工作项目");
		EXPECT_EQ(QueryText("SELECT project_code FROM g3d_project;"), "P-001");
		EXPECT_EQ(QueryText("SELECT responsible_individual FROM g3d_project;"), "张三");
		EXPECT_GT(projectMetadataId, 0);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_metadata_reference WHERE reference_scope = 'geopackage';"), 1);

		geo3dml::Project second;
		second.SetID("project-2");
		std::int64_t secondRowId = 0;
		std::int64_t secondMetadataId = 0;
		EXPECT_FALSE(store.WriteProject(second, g3dxml::Schema_2_x, secondRowId, secondMetadataId));

		g3dsqlite::ProjectRecord record;
		ASSERT_TRUE(store.ReadProject(record)) << store.Error();
		EXPECT_EQ(record.g3dId, "project-1");
		EXPECT_EQ(record.name, "示例工程");
	}

	TEST_F(HierarchyStoreTest, ModelWriteStandaloneAndWithParent) {
		g3dsqlite::HierarchyStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		geo3dml::Model model;
		model.SetID("model-1");
		model.SetName("独立模型");
		model.SetType(geo3dml::Model::Model3D);
		geo3dml::ModelMetadata metadata;
		metadata.SetCoordRefSysID("EPSG");
		metadata.SetCoordRefSysParam("4526");
		metadata.SetDateStamp("2026-01-01", false);
		metadata.SetVersion("2.0");
		model.SetMetadata(metadata);
		g3dsqlite::CRSRegistry crsRegistry(container_);
		int srsId = 0;
		ASSERT_TRUE(crsRegistry.RegisterModelCRS(metadata, srsId)) << crsRegistry.Error();
		std::int64_t modelRowId = 0;
		ASSERT_TRUE(store.WriteModel(model, "", 0, srsId, g3dxml::Schema_2_x, 0, modelRowId)) << store.Error();
		EXPECT_EQ(QueryText("SELECT model_type FROM g3d_model WHERE id = " + std::to_string(modelRowId) + ";"), "3DModel");
		EXPECT_EQ(QueryInt("SELECT srs_id FROM g3d_model;"), 4526);
		EXPECT_EQ(QueryText("SELECT crs_id FROM g3d_model;"), "EPSG");
		EXPECT_EQ(QueryInt("SELECT date_stamp_is_datetime FROM g3d_model;"), 0);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_metadata_reference WHERE md_parent_id IS NULL AND reference_scope = 'row';"), 1);

		std::vector<g3dsqlite::ModelRecord> records;
		ASSERT_TRUE(store.ListModels(records)) << store.Error();
		ASSERT_EQ(records.size(), 1u);
		EXPECT_EQ(records[0].g3dId, "model-1");
		EXPECT_EQ(records[0].modelType, "3DModel");
		EXPECT_TRUE(records[0].projectG3dId.empty());

		g3dsqlite::MetadataStore metadataStore(container_);
		geo3dml::ModelMetadata restored;
		ASSERT_TRUE(metadataStore.ReadModelMetadata(modelRowId, restored)) << metadataStore.Error();
		EXPECT_EQ(restored.GetCoordRefSysParam(), "4526");
		EXPECT_EQ(restored.GetVersion(), "2.0");
	}

	TEST_F(HierarchyStoreTest, FeatureClassRegistrationAndBounds) {
		g3dsqlite::HierarchyStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		geo3dml::Model model;
		model.SetID("model-fc");
		std::int64_t modelRowId = 0;
		ASSERT_TRUE(store.WriteModel(model, "", 0, 4326, g3dxml::Schema_2_x, 0, modelRowId)) << store.Error();

		std::unique_ptr<geo3dml::FeatureClass> featureClass(factory_.NewFeatureClass());
		featureClass->SetID("fc-1");
		featureClass->SetName("钻孔");
		std::int64_t featureClassRowId = 0;
		ASSERT_TRUE(store.RegisterFeatureClass(*featureClass, "model-fc", 0, featureClassRowId)) << store.Error();
		std::string tableName = g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName(featureClass->GetName(), featureClassRowId);
		ASSERT_TRUE(store.SetFeatureClassTableName(featureClassRowId, tableName)) << store.Error();
		EXPECT_EQ(QueryText("SELECT table_name FROM g3d_feature_class WHERE id = " + std::to_string(featureClassRowId) + ";"), tableName);
		EXPECT_EQ(QueryInt("SELECT min_x IS NULL FROM g3d_feature_class;"), 1);

		geo3dml::Box3D bounds(geo3dml::Point3D(-1, -2, -3), geo3dml::Point3D(4, 5, 6));
		ASSERT_TRUE(store.UpdateFeatureClassBounds("fc-1", bounds)) << store.Error();
		std::vector<g3dsqlite::FeatureClassRecord> records;
		ASSERT_TRUE(store.ListFeatureClasses("model-fc", records)) << store.Error();
		ASSERT_EQ(records.size(), 1u);
		EXPECT_EQ(records[0].tableName, tableName);
		EXPECT_DOUBLE_EQ(records[0].bounds.min.z, -3);
		EXPECT_DOUBLE_EQ(records[0].bounds.max.y, 5);
	}

	TEST_F(HierarchyStoreTest, MapLayerAndRelationRoundTrip) {
		g3dsqlite::HierarchyStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		geo3dml::Project project;
		project.SetID("project-ml");
		std::int64_t projectRowId = 0;
		std::int64_t projectMetadataId = 0;
		ASSERT_TRUE(store.WriteProject(project, g3dxml::Schema_2_x, projectRowId, projectMetadataId)) << store.Error();
		geo3dml::Model model;
		model.SetID("model-ml");
		std::int64_t modelRowId = 0;
		ASSERT_TRUE(store.WriteModel(model, "project-ml", 0, 4326, g3dxml::Schema_2_x, projectMetadataId, modelRowId)) << store.Error();

		g3dsqlite::FeatureTableManager featureTables(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(factory_.NewFeatureClass());
		featureClass->SetID("fc-ml");
		featureClass->SetName("fcml");
		std::int64_t featureClassRowId = 0;
		ASSERT_TRUE(store.RegisterFeatureClass(*featureClass, "model-ml", 0, featureClassRowId)) << store.Error();
		std::string tableName = g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName("fcml", featureClassRowId);
		ASSERT_TRUE(store.SetFeatureClassTableName(featureClassRowId, tableName)) << store.Error();
		ASSERT_TRUE(featureTables.CreateFeatureTable(*featureClass, tableName, 4326)) << featureTables.Error();
		for (const char* featureId : { "feature-a", "feature-b", "feature-c" }) {
			geo3dml::Feature* feature = factory_.NewFeature();
			feature->SetID(featureId);
			featureClass->AddFeature(feature);
			std::int64_t fid = 0;
			ASSERT_TRUE(featureTables.InsertFeature(tableName, *featureClass, *feature, nullptr, 0, fid)) << featureTables.Error();
		}

		geo3dml::FeatureRelation relation(geo3dml::FeatureRelation::RelationType::CONTACT);
		relation.SetID("relation-1");
		relation.SetName("不整合接触");
		relation.SetSourceFeatureId("feature-a");
		relation.SetSourceRole("上覆地层");
		relation.SetTargetRole("下伏地层");
		relation.AddTargetFeatureId("feature-b");
		relation.AddTargetFeatureId("feature-c");
		std::int64_t relationRowId = 0;
		ASSERT_TRUE(store.WriteFeatureRelation(relation, "model-ml", 0, relationRowId)) << store.Error();
		EXPECT_EQ(QueryText("SELECT relation_type FROM g3d_feature_relation;"), "ContactRelation");

		geo3dml::FeatureRelation badRelation(geo3dml::FeatureRelation::RelationType::GENERAL);
		badRelation.SetID("relation-bad");
		badRelation.SetSourceFeatureId("feature-a");
		badRelation.AddTargetFeatureId("missing-feature");
		std::int64_t badRowId = 0;
		EXPECT_FALSE(store.WriteFeatureRelation(badRelation, "model-ml", 1, badRowId));

		std::vector<g3dsqlite::FeatureRelationRecord> relations;
		ASSERT_TRUE(store.ListFeatureRelations("model-ml", relations)) << store.Error();
		ASSERT_EQ(relations.size(), 1u);
		EXPECT_EQ(relations[0].relationType, "ContactRelation");
		EXPECT_EQ(relations[0].sourceRole, "上覆地层");
		EXPECT_EQ(relations[0].targetRole, "下伏地层");
		ASSERT_EQ(relations[0].targetFeatureG3dIds.size(), 2u);
		EXPECT_EQ(relations[0].targetFeatureG3dIds[0], "feature-b");
		EXPECT_EQ(relations[0].targetFeatureG3dIds[1], "feature-c");

		geo3dml::Map map;
		map.SetID("map-1");
		map.SetName("三维地质图");
		map.SetDescription("图描述");
		std::int64_t mapRowId = 0;
		ASSERT_TRUE(store.WriteMap(map, "project-ml", 0, mapRowId)) << store.Error();
		geo3dml::Layer layer;
		layer.SetID("layer-1");
		layer.SetName("地层图层");
		layer.SetBindingFeatureClassID("fc-ml");
		std::int64_t layerRowId = 0;
		ASSERT_TRUE(store.WriteLayer(layer, "map-1", 0, layerRowId)) << store.Error();

		std::vector<g3dsqlite::MapRecord> maps;
		ASSERT_TRUE(store.ListMaps(maps)) << store.Error();
		ASSERT_EQ(maps.size(), 1u);
		EXPECT_EQ(maps[0].description, "图描述");
		std::vector<g3dsqlite::LayerRecord> layers;
		ASSERT_TRUE(store.ListLayers("map-1", layers)) << store.Error();
		ASSERT_EQ(layers.size(), 1u);
		EXPECT_EQ(layers[0].featureClassG3dId, "fc-ml");
	}

	TEST_F(HierarchyStoreTest, EnsureSchemaRegistersExtensions) {
		g3dsqlite::HierarchyStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN ('g3d_project', 'g3d_model', 'g3d_feature_class', 'g3d_map', 'g3d_layer', 'g3d_feature_relation', 'g3d_relation_target');"), 7);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name IN ('g3d_project', 'g3d_model', 'g3d_feature_class', 'g3d_map', 'g3d_layer', 'g3d_feature_relation', 'g3d_relation_target') AND extension_name = 'geo3dml_3d';"), 7);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_contents WHERE table_name = 'g3d_model' AND data_type = 'attributes';"), 1);
	}
}
