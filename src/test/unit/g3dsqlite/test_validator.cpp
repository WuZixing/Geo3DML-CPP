#include <gtest/gtest.h>

#include <g3dsqlite/Writer.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Feature.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/Project.h>
#include <geo3dml/TIN.h>
#include <filesystem>
#include <memory>
#include <string>

#include "Container.h"
#include "SpatialIndexBuilder.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"
#include "Validator.h"

namespace {

	class ValidatorTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
		}

		void TearDown() override {
			std::filesystem::remove(filePath_);
		}

		void WriteValidProject() {
			geo3dml::Project project;
			project.SetID("project-validate");
			geo3dml::Model* model = factory_.NewModel();
			model->SetID("model-validate");
			geo3dml::FeatureClass* pointClass = factory_.NewFeatureClass();
			pointClass->SetID("fc-validate-point");
			pointClass->SetName("points");
			geo3dml::Feature* pointFeature = factory_.NewFeature();
			pointFeature->SetID("feature-validate-point");
			geo3dml::Point* point = factory_.NewPoint();
			point->SetID("point-validate");
			point->SetPosition(1, 2, 3);
			pointFeature->SetGeometry(point);
			pointClass->AddFeature(pointFeature);
			model->AddFeatureClass(pointClass);
			geo3dml::FeatureClass* tinClass = factory_.NewFeatureClass();
			tinClass->SetID("fc-validate-tin");
			tinClass->SetName("tin");
			geo3dml::Feature* tinFeature = factory_.NewFeature();
			tinFeature->SetID("feature-validate-tin");
			geo3dml::TIN* tin = factory_.NewTIN();
			tin->SetID("tin-validate");
			tin->AppendVertex(0, 0, 0);
			tin->AppendVertex(1, 0, 0);
			tin->AppendVertex(0, 1, 0);
			tin->AppendTriangle(0, 1, 2);
			geo3dml::ShapeProperty* property = factory_.NewShapeProperty();
			property->SetID("prop-validate");
			property->Target("tin-validate", geo3dml::ShapeProperty::Vertex);
			property->AddField(geo3dml::Field().Name("v").DataType(geo3dml::Field::Double));
			property->DoubleValue(0, 0, 1);
			property->DoubleValue(0, 1, 2);
			property->DoubleValue(0, 2, 3);
			tin->SetProperty(property, geo3dml::ShapeProperty::Vertex);
			tinFeature->SetGeometry(tin);
			tinClass->AddFeature(tinFeature);
			model->AddFeatureClass(tinClass);
			project.AddModel(model);
			g3dsqlite::Writer writer;
			ASSERT_TRUE(writer.WriteProject(project, filePath_)) << writer.Error();
		}

		bool Tamper(const std::string& sql) {
			g3dsqlite::Container container;
			if (!container.Open(filePath_, false)) {
				return false;
			}
			g3dsqlite::SpatialIndexBuilder builder(container);
			builder.RegisterGeometryFunctions();
			bool ok = container.Connection().Execute(sql);
			container.Close();
			return ok;
		}

		std::string filePath_;
		geo3dml::DefaultObjectFactory factory_;
	};

	TEST_F(ValidatorTest, ValidProjectPasses) {
		WriteValidProject();
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_TRUE(validator.Validate()) << validator.Error();
		EXPECT_TRUE(validator.IsOK());
		EXPECT_TRUE(validator.Issues().empty());
	}

	TEST_F(ValidatorTest, MissingTriggerFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("DROP TRIGGER rtree_fc_points_1_geom_update5;"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("update5"), std::string::npos);
	}

	TEST_F(ValidatorTest, DeprecatedTriggerFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("CREATE TRIGGER rtree_fc_points_1_geom_update1 AFTER UPDATE ON fc_points_1 BEGIN SELECT 1; END;"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("弃用"), std::string::npos);
	}

	TEST_F(ValidatorTest, MissingExtensionRegistrationFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("DELETE FROM gpkg_extensions WHERE table_name = 'g3d_shape';"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("g3d_shape"), std::string::npos);
	}

	TEST_F(ValidatorTest, WrongValueCountFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("UPDATE g3d_property_values SET value_count = 2 WHERE property_field_id IN (SELECT id FROM g3d_property_field WHERE property_id = (SELECT id FROM g3d_property WHERE g3d_id = 'prop-validate'));"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("value_count"), std::string::npos);
	}

	TEST_F(ValidatorTest, InconsistentChunkFlagFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("UPDATE g3d_property_values SET chunked = 1 WHERE property_field_id IN (SELECT id FROM g3d_property_field WHERE property_id = (SELECT id FROM g3d_property WHERE g3d_id = 'prop-validate'));"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("chunked"), std::string::npos);
	}

	TEST_F(ValidatorTest, MissingFeatureIndexFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("DROP TABLE rtree_fc_points_1_geom;"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("二维RTree"), std::string::npos);
	}

	TEST_F(ValidatorTest, MissingShapeIndexFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("DROP TABLE rtree_g3d_shape_bbox;"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("三维RTree"), std::string::npos);
	}

	TEST_F(ValidatorTest, MissingContentsTriggerFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("DROP TRIGGER fc_points_1_contents_update;"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("contents维护触发器"), std::string::npos);
	}

	TEST_F(ValidatorTest, DuplicateFeatureIdAcrossTablesFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("UPDATE fc_tin_2 SET g3d_id = 'feature-validate-point';"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("跨表重复"), std::string::npos);
	}

	TEST_F(ValidatorTest, BrokenRelationReferenceFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("INSERT INTO g3d_feature_relation (g3d_id, model_g3d_id, ordinal, relation_type, source_feature_g3d_id) VALUES ('rel-bad', 'model-validate', 0, 'GeoFeatureRelation', 'missing-feature');"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("missing-feature"), std::string::npos);
	}

	TEST_F(ValidatorTest, EmptyGeometryWithEnvelopeFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("UPDATE fc_points_1 SET geom = X'4750001AE9100000000000000000F03F000000000000F03F000000000000004000000000000000400000000000000840000000000000084001E9030000000000000000F87F000000000000F87F000000000000F87F' WHERE fid = 1;"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("Requirement 152"), std::string::npos);
	}

	TEST_F(ValidatorTest, MissingGeometryColumnDeclarationFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("DELETE FROM gpkg_geometry_columns WHERE table_name = 'fc_points_1';"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("gpkg_geometry_columns"), std::string::npos);
	}

	TEST_F(ValidatorTest, UnregisteredMetadataReferenceTableFails) {
		WriteValidProject();
		ASSERT_TRUE(Tamper("DELETE FROM gpkg_contents WHERE table_name = 'g3d_model';"));
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Open(filePath_, true)) << container.Error();
		g3dsqlite::Validator validator(container);
		EXPECT_FALSE(validator.Validate());
		EXPECT_NE(validator.Error().find("Requirement 97"), std::string::npos);
	}
}
