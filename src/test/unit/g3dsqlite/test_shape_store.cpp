#include <gtest/gtest.h>

#include <geo3dml/Annotation.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/TIN.h>
#include <filesystem>
#include <memory>
#include <string>

#include "Container.h"
#include "Geo3DMLWKBCodec.h"
#include "ShapeParams.h"
#include "ShapeStore.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class ShapeStoreTest : public ::testing::Test {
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

		std::string filePath_;
		g3dsqlite::Container container_;
		geo3dml::DefaultObjectFactory factory_;
	};

	TEST_F(ShapeStoreTest, EnsureSchemaCreatesTablesAndRegistration) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN ('g3d_shape', 'g3d_shape_chunk');"), 2);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name IN ('g3d_shape', 'g3d_shape_chunk') AND extension_name = 'geo3dml_3d';"), 2);
	}

	TEST_F(ShapeStoreTest, WriteTINShapeCompressedAndReadBack) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-1");
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		tin->AppendTriangle(0, 1, 2);
		g3dsqlite::Geo3DMLWKBCodec codec;
		std::string expectedBytes;
		ASSERT_TRUE(codec.Encode(tin.get(), expectedBytes)) << codec.Error();

		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(store.WriteShape(tin.get(), "fc_tin_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << store.Error();
		EXPECT_EQ(QueryInt("SELECT compressed FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 1);
		EXPECT_EQ(QueryInt("SELECT chunked FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 0);
		EXPECT_EQ(QueryInt("SELECT min_x FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 0);
		EXPECT_EQ(QueryInt("SELECT max_y FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 1);
		std::string readBytes;
		ASSERT_TRUE(store.ReadShapeBytes(shapeRowId, readBytes)) << store.Error();
		EXPECT_EQ(readBytes, expectedBytes);

		g3dsqlite::ShapeRecord record;
		ASSERT_TRUE(store.FindShapeByFeature("fc_tin_1", 1, record)) << store.Error();
		EXPECT_EQ(record.rowId, shapeRowId);
		EXPECT_EQ(record.g3dId, "tin-1");
		EXPECT_EQ(record.kind, "TIN");
		EXPECT_TRUE(record.params.empty());
		EXPECT_DOUBLE_EQ(record.bounds.max.x, 1);
	}

	TEST_F(ShapeStoreTest, WriteShapeWithoutCompression) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-raw");
		tin->AppendVertex(0, 0, 0);
		g3dsqlite::ShapeWriteOptions options;
		options.compressBlobs = false;
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(store.WriteShape(tin.get(), "fc_tin_1", 1, 4326, options, shapeRowId)) << store.Error();
		EXPECT_EQ(QueryInt("SELECT compressed FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 0);
		std::string readBytes;
		ASSERT_TRUE(store.ReadShapeBytes(shapeRowId, readBytes)) << store.Error();
		EXPECT_EQ(static_cast<unsigned char>(readBytes[0]), 1);
	}

	TEST_F(ShapeStoreTest, LargeShapeIsChunked) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-large");
		for (int i = 0; i < 480000; ++i) {
			tin->AppendVertex(i, i * 0.5, i * 0.25);
		}
		g3dsqlite::ShapeWriteOptions options;
		options.compressBlobs = false;
		options.chunkThresholdMB = 1;
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(store.WriteShape(tin.get(), "fc_tin_1", 1, 4326, options, shapeRowId)) << store.Error();
		EXPECT_EQ(QueryInt("SELECT chunked FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 1);
		EXPECT_EQ(QueryInt("SELECT shape IS NULL FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_shape_chunk WHERE shape_id = " + std::to_string(shapeRowId) + ";"), 2);
		std::string readBytes;
		ASSERT_TRUE(store.ReadShapeBytes(shapeRowId, readBytes)) << store.Error();
		EXPECT_EQ(readBytes.size(), 5u + 4u + 480000u * 38u + 4u);
		std::unique_ptr<geo3dml::Geometry> decoded(g3dsqlite::Geo3DMLWKBCodec().Decode(readBytes.data(), static_cast<int>(readBytes.size()), &factory_));
		ASSERT_NE(decoded, nullptr);
		EXPECT_EQ(dynamic_cast<geo3dml::TIN*>(decoded.get())->GetVertexCount(), 480000);
	}

	TEST_F(ShapeStoreTest, ByteCopyPathPreservesBytes) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-copy");
		tin->AppendVertex(1, 2, 3);
		g3dsqlite::Geo3DMLWKBCodec codec;
		std::string originalBytes;
		ASSERT_TRUE(codec.Encode(tin.get(), originalBytes)) << codec.Error();
		g3dsqlite::ShapeWriteOptions options;
		options.compressBlobs = false;
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(store.WriteShapeBytes("tin-copy", "TIN", originalBytes.data(), static_cast<int>(originalBytes.size()),
			"", tin->GetMinimumBoundingRectangle(), "fc_tin_1", 1, 4326, options, shapeRowId)) << store.Error();
		std::string readBytes;
		ASSERT_TRUE(store.ReadShapeBytes(shapeRowId, readBytes)) << store.Error();
		EXPECT_EQ(readBytes, originalBytes);
	}

	TEST_F(ShapeStoreTest, CoreGeometryRegistersNullShape) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::Point> point(factory_.NewPoint());
		point->SetID("point-1");
		point->SetPosition(1, 2, 3);
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(store.WriteShape(point.get(), "fc_point_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << store.Error();
		EXPECT_EQ(QueryInt("SELECT shape IS NULL FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 1);
		EXPECT_EQ(QueryInt("SELECT kind = 'Point' FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 1);
		std::string readBytes;
		ASSERT_TRUE(store.ReadShapeBytes(shapeRowId, readBytes)) << store.Error();
		EXPECT_TRUE(readBytes.empty());
	}

	TEST_F(ShapeStoreTest, AnnotationParamsRoundTrip) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::Annotation> annotation(factory_.NewAnnotation());
		annotation->SetID("anno-1");
		annotation->AddPoint(0, 0, 0);
		annotation->AddPoint(1, 1, 1);
		annotation->SetLabelOfPointAt(0, "标注\"一\"");
		annotation->SetLabelOfPointAt(1, "标注二\n换行");
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(store.WriteShape(annotation.get(), "fc_anno_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << store.Error();
		g3dsqlite::ShapeRecord record;
		ASSERT_TRUE(store.ReadShapeRecord(shapeRowId, record)) << store.Error();
		EXPECT_EQ(record.kind, "Annotation");
		std::vector<std::string> labels;
		ASSERT_TRUE(g3dsqlite::shape_params::ParseAnnotationLabels(record.params, labels));
		ASSERT_EQ(labels.size(), 2u);
		EXPECT_EQ(labels[0], "标注\"一\"");
		EXPECT_EQ(labels[1], "标注二\n换行");
	}

	TEST_F(ShapeStoreTest, RectifiedGridParamsRoundTrip) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::RectifiedGrid> grid(factory_.NewRectifiedGrid(
			geo3dml::Point3D(100, 200, 300), geo3dml::Vector3D(10, 0, 0), geo3dml::Vector3D(0, 20, 0), geo3dml::Vector3D(0, 0, 30), 5, 6, 7, 1, 2, 3));
		grid->SetID("grid-1");
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(store.WriteShape(grid.get(), "fc_grid_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << store.Error();
		g3dsqlite::ShapeRecord record;
		ASSERT_TRUE(store.ReadShapeRecord(shapeRowId, record)) << store.Error();
		EXPECT_EQ(record.kind, "RectifiedGrid");
		EXPECT_EQ(QueryInt("SELECT shape IS NULL FROM g3d_shape WHERE id = " + std::to_string(shapeRowId) + ";"), 1);
		double origin[3], axisI[3], axisJ[3], axisK[3];
		int low[3], high[3];
		ASSERT_TRUE(g3dsqlite::shape_params::ParseRectifiedGridParams(record.params, origin, axisI, axisJ, axisK, low, high));
		EXPECT_DOUBLE_EQ(origin[0], 100);
		EXPECT_DOUBLE_EQ(origin[2], 300);
		EXPECT_DOUBLE_EQ(axisI[0], 10);
		EXPECT_DOUBLE_EQ(axisJ[1], 20);
		EXPECT_DOUBLE_EQ(axisK[2], 30);
		EXPECT_EQ(low[0], 1);
		EXPECT_EQ(low[2], 3);
		EXPECT_EQ(high[0], 5);
		EXPECT_EQ(high[1], 6);
	}

	TEST_F(ShapeStoreTest, MissingGeometryIdFails) {
		g3dsqlite::ShapeStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("");
		std::int64_t shapeRowId = 0;
		EXPECT_FALSE(store.WriteShape(tin.get(), "fc_tin_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId));
	}

	TEST(ShapeParamsTest, RejectsMalformedJSON) {
		std::vector<std::string> labels;
		EXPECT_FALSE(g3dsqlite::shape_params::ParseAnnotationLabels("{\"labels\":[1,2]}", labels));
		EXPECT_FALSE(g3dsqlite::shape_params::ParseAnnotationLabels("{\"labels\":", labels));
		EXPECT_FALSE(g3dsqlite::shape_params::ParseAnnotationLabels("{}", labels));
		double origin[3], axisI[3], axisJ[3], axisK[3];
		int low[3], high[3];
		EXPECT_FALSE(g3dsqlite::shape_params::ParseRectifiedGridParams("{\"origin\":[0,0,0]}", origin, axisI, axisJ, axisK, low, high));
		EXPECT_FALSE(g3dsqlite::shape_params::ParseRectifiedGridParams(
			"{\"origin\":[0,0,0],\"axisI\":[1,0,0],\"axisJ\":[0,1,0],\"axisK\":[0,0,1],\"low\":[0,0,0],\"high\":[1.5,2,3]}",
			origin, axisI, axisJ, axisK, low, high));
	}
}
