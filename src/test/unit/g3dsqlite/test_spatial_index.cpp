#include <gtest/gtest.h>

#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Feature.h>
#include <geo3dml/TIN.h>
#include <filesystem>
#include <memory>
#include <string>

#include "Container.h"
#include "CoreGeometryCodec.h"
#include "FeatureTableManager.h"
#include "ShapeStore.h"
#include "SpatialIndexBuilder.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class SpatialIndexTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
			ASSERT_TRUE(container_.Create(filePath_)) << container_.Error();
			ASSERT_TRUE(featureTables_.EnsureSchema()) << featureTables_.Error();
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

		double QueryDouble(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnDouble(0);
		}

		std::string PrepareFeatureTable(const std::string& tableName) {
			geo3dml::FeatureClass featureClass;
			featureClass.SetID("fc-" + tableName);
			featureClass.SetName(tableName);
			EXPECT_TRUE(featureTables_.CreateFeatureTable(featureClass, tableName, 4326));
			return tableName;
		}

		std::int64_t InsertPointFeature(const std::string& tableName, const std::string& featureId, double x, double y, double z) {
			geo3dml::FeatureClass featureClass;
			featureClass.SetID("fc-" + tableName);
			geo3dml::Feature feature;
			feature.SetID(featureId);
			geo3dml::Point* point = factory_.NewPoint();
			point->SetPosition(x, y, z);
			feature.SetGeometry(point);
			g3dsqlite::CoreGeometryCodec codec;
			std::string blob;
			EXPECT_TRUE(codec.Encode(point, 4326, blob));
			std::int64_t fid = 0;
			EXPECT_TRUE(featureTables_.InsertFeature(tableName, featureClass, feature, blob.data(), static_cast<int>(blob.size()), fid));
			return fid;
		}

		std::string filePath_;
		g3dsqlite::Container container_;
		geo3dml::DefaultObjectFactory factory_;
		g3dsqlite::FeatureTableManager featureTables_{container_};
	};

	TEST_F(SpatialIndexTest, FeatureIndexInitialLoadAndTriggers) {
		PrepareFeatureTable("fc_idx_1");
		InsertPointFeature("fc_idx_1", "f-1", 100, 200, -50);
		InsertPointFeature("fc_idx_1", "f-2", 300, 100, -80);
		g3dsqlite::SpatialIndexBuilder builder(container_);
		ASSERT_TRUE(builder.BuildFeatureTableIndex("fc_idx_1")) << builder.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM rtree_fc_idx_1_geom;"), 2);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'fc_idx_1' AND column_name = 'geom' AND extension_name = 'gpkg_rtree_index' AND scope = 'write-only';"), 1);
		double minx = QueryDouble("SELECT minx FROM rtree_fc_idx_1_geom WHERE id = 1;");
		EXPECT_LE(minx, 100 - 1e-3);
		EXPECT_GE(minx, 100 - 2e-3);
		double maxy = QueryDouble("SELECT maxy FROM rtree_fc_idx_1_geom WHERE id = 1;");
		EXPECT_GE(maxy, 200 + 1e-3);
		EXPECT_LE(maxy, 200 + 2e-3);

		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'trigger' AND name IN ('rtree_fc_idx_1_geom_insert', 'rtree_fc_idx_1_geom_update2', 'rtree_fc_idx_1_geom_update4', 'rtree_fc_idx_1_geom_update5', 'rtree_fc_idx_1_geom_update6', 'rtree_fc_idx_1_geom_update7', 'rtree_fc_idx_1_geom_delete');"), 7);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'trigger' AND name IN ('rtree_fc_idx_1_geom_update1', 'rtree_fc_idx_1_geom_update3');"), 0);

		InsertPointFeature("fc_idx_1", "f-3", 500, 600, 0);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM rtree_fc_idx_1_geom;"), 3);
		ASSERT_TRUE(container_.Connection().Execute("UPDATE fc_idx_1 SET geom = NULL WHERE fid = 1;"));
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM rtree_fc_idx_1_geom WHERE id = 1;"), 0);
		ASSERT_TRUE(container_.Connection().Execute("DELETE FROM fc_idx_1 WHERE fid = 2;"));
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM rtree_fc_idx_1_geom WHERE id = 2;"), 0);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM rtree_fc_idx_1_geom;"), 1);
	}

	TEST_F(SpatialIndexTest, LargeCoordinatesExpanded) {
		PrepareFeatureTable("fc_idx_big");
		InsertPointFeature("fc_idx_big", "big-1", 38500000.0, 4000000.0, 0);
		g3dsqlite::SpatialIndexBuilder builder(container_);
		ASSERT_TRUE(builder.BuildFeatureTableIndex("fc_idx_big")) << builder.Error();
		double minx = QueryDouble("SELECT minx FROM rtree_fc_idx_big_geom WHERE id = 1;");
		EXPECT_LT(minx, 38500000.0);
		EXPECT_GE(minx, 38500000.0 - 64.0);
		double maxx = QueryDouble("SELECT maxx FROM rtree_fc_idx_big_geom WHERE id = 1;");
		EXPECT_GT(maxx, 38500000.0);
		EXPECT_LE(maxx, 38500000.0 + 64.0);
	}

	TEST_F(SpatialIndexTest, ContentsLastChangeMaintained) {
		PrepareFeatureTable("fc_idx_lc");
		g3dsqlite::SpatialIndexBuilder builder(container_);
		ASSERT_TRUE(builder.BuildFeatureTableIndex("fc_idx_lc")) << builder.Error();
		ASSERT_TRUE(container_.Connection().Execute("UPDATE gpkg_contents SET last_change = '2000-01-01T00:00:00.000Z' WHERE table_name = 'fc_idx_lc';"));
		InsertPointFeature("fc_idx_lc", "lc-1", 0, 0, 0);
		g3dsqlite::SQLiteStatement statement;
		ASSERT_TRUE(container_.Connection().Prepare("SELECT last_change FROM gpkg_contents WHERE table_name = 'fc_idx_lc';", statement));
		ASSERT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
		std::string lastChange = statement.ColumnText(0);
		EXPECT_NE(lastChange, "2000-01-01T00:00:00.000Z");
		ASSERT_EQ(lastChange.size(), 24u);
	}

	TEST_F(SpatialIndexTest, Shape3DIndex) {
		g3dsqlite::ShapeStore shapes(container_);
		ASSERT_TRUE(shapes.EnsureSchema()) << shapes.Error();
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-idx");
		tin->AppendVertex(0, 0, -10);
		tin->AppendVertex(10, 0, -20);
		tin->AppendVertex(0, 10, -30);
		tin->AppendTriangle(0, 1, 2);
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(shapes.WriteShape(tin.get(), "fc_tin_idx", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << shapes.Error();

		g3dsqlite::SpatialIndexBuilder builder(container_);
		ASSERT_TRUE(builder.BuildShapeIndex()) << builder.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM rtree_g3d_shape_bbox;"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'rtree_g3d_shape_bbox' AND extension_name = 'geo3dml_3d' AND scope = 'write-only';"), 1);
		EXPECT_LT(QueryDouble("SELECT minz FROM rtree_g3d_shape_bbox WHERE id = " + std::to_string(shapeRowId) + ";"), -30);
		EXPECT_GT(QueryDouble("SELECT maxz FROM rtree_g3d_shape_bbox WHERE id = " + std::to_string(shapeRowId) + ";"), -10);
		EXPECT_LT(QueryDouble("SELECT minx FROM rtree_g3d_shape_bbox WHERE id = " + std::to_string(shapeRowId) + ";"), 0);
		EXPECT_GT(QueryDouble("SELECT maxx FROM rtree_g3d_shape_bbox WHERE id = " + std::to_string(shapeRowId) + ";"), 10);

		ASSERT_TRUE(container_.Connection().Execute("DELETE FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"));
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM rtree_g3d_shape_bbox;"), 0);
	}

	TEST_F(SpatialIndexTest, GeometryFunctionsRegistered) {
		g3dsqlite::SpatialIndexBuilder builder(container_);
		ASSERT_TRUE(builder.RegisterGeometryFunctions()) << builder.Error();
		geo3dml::Point* point = factory_.NewPoint();
		point->SetPosition(5, 6, 7);
		g3dsqlite::CoreGeometryCodec codec;
		std::string blob;
		ASSERT_TRUE(codec.Encode(point, 4326, blob));
		delete point;
		g3dsqlite::SQLiteStatement statement;
		ASSERT_TRUE(container_.Connection().Prepare("SELECT ST_MinX(?), ST_MaxX(?), ST_MinY(?), ST_MaxY(?), ST_IsEmpty(?);", statement));
		for (int i = 1; i <= 5; ++i) {
			ASSERT_TRUE(statement.BindBlob(i, blob.data(), static_cast<int>(blob.size())));
		}
		ASSERT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
		EXPECT_DOUBLE_EQ(statement.ColumnDouble(0), 5 - 1e-3);
		EXPECT_DOUBLE_EQ(statement.ColumnDouble(1), 5 + 1e-3);
		EXPECT_DOUBLE_EQ(statement.ColumnDouble(2), 6 - 1e-3);
		EXPECT_DOUBLE_EQ(statement.ColumnDouble(3), 6 + 1e-3);
		EXPECT_EQ(statement.ColumnInt(4), 0);
	}
}
