#include <gtest/gtest.h>

#include <geo3dml/CuboidVolume.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/LineString.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/TIN.h>
#include <filesystem>
#include <memory>
#include <string>

#include "Container.h"
#include "GeometryElementCount.h"
#include "PropertyStore.h"
#include "PropertyValueCodec.h"
#include "ShapeStore.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class PropertyStoreTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
			ASSERT_TRUE(container_.Create(filePath_)) << container_.Error();
			ASSERT_TRUE(shapeStore_.EnsureSchema()) << shapeStore_.Error();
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
		g3dsqlite::ShapeStore shapeStore_{container_};
	};

	TEST(GeometryElementCountTest, CoreAndTINCounts) {
		geo3dml::DefaultObjectFactory factory;
		g3dsqlite::GeometryElementCount count;

		std::unique_ptr<geo3dml::Point> point(factory.NewPoint());
		ASSERT_TRUE(g3dsqlite::CountGeometryElements(point.get(), count));
		EXPECT_EQ(count.vertexCount, 1);
		EXPECT_EQ(count.edgeCount, 0);

		std::unique_ptr<geo3dml::LineString> line(factory.NewLineString());
		line->AddVertex(0, 0, 0);
		line->AddVertex(1, 0, 0);
		line->AddVertex(2, 0, 0);
		ASSERT_TRUE(g3dsqlite::CountGeometryElements(line.get(), count));
		EXPECT_EQ(count.vertexCount, 3);
		EXPECT_EQ(count.edgeCount, 2);

		std::unique_ptr<geo3dml::TIN> tin(factory.NewTIN());
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		tin->AppendVertex(1, 1, 0);
		tin->AppendTriangle(0, 1, 2);
		tin->AppendTriangle(1, 3, 2);
		ASSERT_TRUE(g3dsqlite::CountGeometryElements(tin.get(), count));
		EXPECT_EQ(count.vertexCount, 4);
		EXPECT_EQ(count.edgeCount, 5);
		EXPECT_EQ(count.faceCount, 2);
		EXPECT_EQ(count.voxelCount, 0);
		EXPECT_EQ(count.OfTarget(geo3dml::ShapeProperty::Edge), 5);
		EXPECT_EQ(count.OfTarget(geo3dml::ShapeProperty::Unknown), -1);
	}

	TEST(GeometryElementCountTest, VolumeCounts) {
		geo3dml::DefaultObjectFactory factory;
		g3dsqlite::GeometryElementCount count;

		std::unique_ptr<geo3dml::CuboidVolume> cuboid(factory.NewCuboidVolume());
		for (int i = 0; i < 8; ++i) {
			cuboid->AppendVertex(i % 2, (i / 2) % 2, i / 4);
		}
		cuboid->AppendCuboid(0, 1, 3, 2, 4, 5, 7, 6);
		ASSERT_TRUE(g3dsqlite::CountGeometryElements(cuboid.get(), count));
		EXPECT_EQ(count.vertexCount, 8);
		EXPECT_EQ(count.edgeCount, 12);
		EXPECT_EQ(count.faceCount, 6);
		EXPECT_EQ(count.voxelCount, 1);

		std::unique_ptr<geo3dml::CornerPointGrid> grid(factory.NewCornerPointGrid(2, 3, 4));
		ASSERT_TRUE(g3dsqlite::CountGeometryElements(grid.get(), count));
		EXPECT_EQ(count.vertexCount, 3 * 4 * 5);
		EXPECT_EQ(count.voxelCount, 24);
		EXPECT_EQ(count.edgeCount, 12 * 4 + 5 * (2 * 4 + 3 * 3));
		EXPECT_EQ(count.faceCount, 4 * (2 * 4 + 3 * 3) + 5 * 2 * 3);

		std::unique_ptr<geo3dml::RectifiedGrid> rectified(factory.NewRectifiedGrid(geo3dml::Point3D(0, 0, 0), 1, 1, 1, 2, 3, 4));
		ASSERT_TRUE(g3dsqlite::CountGeometryElements(rectified.get(), count));
		EXPECT_EQ(count.vertexCount, 3 * 4 * 5);
		EXPECT_EQ(count.voxelCount, 24);
		EXPECT_EQ(count.edgeCount, 2 * 4 * 5 + 3 * 3 * 5 + 3 * 4 * 4);
		EXPECT_EQ(count.faceCount, 2 * 3 * 5 + 2 * 4 * 4 + 3 * 3 * 4);

		EXPECT_FALSE(g3dsqlite::CountGeometryElements(nullptr, count));
	}

	TEST(PropertyValueCodecTest, RoundTrips) {
		std::string blob;
		std::vector<double> doubles = { 0.1, -9999.25, 1e300, 0 };
		g3dsqlite::PropertyValueCodec::EncodeDouble(doubles, blob);
		EXPECT_EQ(blob.size(), doubles.size() * 8);
		std::vector<double> decodedDoubles;
		ASSERT_TRUE(g3dsqlite::PropertyValueCodec::DecodeDouble(blob.data(), static_cast<int>(blob.size()), decodedDoubles));
		ASSERT_EQ(decodedDoubles.size(), doubles.size());
		for (size_t i = 0; i < doubles.size(); ++i) {
			EXPECT_DOUBLE_EQ(decodedDoubles[i], doubles[i]);
		}
		EXPECT_FALSE(g3dsqlite::PropertyValueCodec::DecodeDouble(blob.data(), 7, decodedDoubles));

		std::vector<int> ints = { 0, -1, 2147483647, (-2147483647 - 1) };
		g3dsqlite::PropertyValueCodec::EncodeInt(ints, blob);
		std::vector<int> decodedInts;
		ASSERT_TRUE(g3dsqlite::PropertyValueCodec::DecodeInt(blob.data(), static_cast<int>(blob.size()), decodedInts));
		EXPECT_EQ(decodedInts, ints);

		std::vector<bool> bools = { true, false, true, true };
		g3dsqlite::PropertyValueCodec::EncodeBool(bools, blob);
		EXPECT_EQ(blob.size(), 4u);
		std::vector<bool> decodedBools;
		ASSERT_TRUE(g3dsqlite::PropertyValueCodec::DecodeBool(blob.data(), static_cast<int>(blob.size()), decodedBools));
		EXPECT_EQ(decodedBools, bools);
		blob[0] = 2;
		EXPECT_FALSE(g3dsqlite::PropertyValueCodec::DecodeBool(blob.data(), static_cast<int>(blob.size()), decodedBools));

		std::vector<std::string> texts = { "砂岩", "", "limestone\nline2", "a" };
		g3dsqlite::PropertyValueCodec::EncodeText(texts, blob);
		std::vector<std::string> decodedTexts;
		ASSERT_TRUE(g3dsqlite::PropertyValueCodec::DecodeText(blob.data(), static_cast<int>(blob.size()), decodedTexts));
		EXPECT_EQ(decodedTexts, texts);

		std::vector<std::string> emptyTexts;
		g3dsqlite::PropertyValueCodec::EncodeText(emptyTexts, blob);
		EXPECT_EQ(blob.size(), 4u);
		ASSERT_TRUE(g3dsqlite::PropertyValueCodec::DecodeText(blob.data(), static_cast<int>(blob.size()), decodedTexts));
		EXPECT_TRUE(decodedTexts.empty());

		std::vector<std::string> emptyStrings = { "", "", "" };
		g3dsqlite::PropertyValueCodec::EncodeText(emptyStrings, blob);
		ASSERT_TRUE(g3dsqlite::PropertyValueCodec::DecodeText(blob.data(), static_cast<int>(blob.size()), decodedTexts));
		EXPECT_EQ(decodedTexts, emptyStrings);
	}

	TEST_F(PropertyStoreTest, TINVertexPropertyRoundTrip) {
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-prop");
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		tin->AppendTriangle(0, 1, 2);
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(shapeStore_.WriteShape(tin.get(), "fc_tin_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << shapeStore_.Error();

		std::unique_ptr<geo3dml::ShapeProperty> property(factory_.NewShapeProperty());
		property->SetID("prop-1");
		property->Name("孔隙度场");
		property->Target("tin-prop", geo3dml::ShapeProperty::Vertex);
		geo3dml::ShapeProperty::Version version;
		version.VersionNo("v1");
		version.Timestamp("2026-01-01T00:00:00Z");
		property->VersionInfo(version);
		property->AddField(geo3dml::Field().Name("porosity").DataType(geo3dml::Field::Double).Uom("%").NoDataValue("-9999.25"));
		property->AddField(geo3dml::Field().Name("lithology").DataType(geo3dml::Field::Category));
		property->AddField(geo3dml::Field().Name("valid").DataType(geo3dml::Field::Boolean));
		property->AddField(geo3dml::Field().Name("zone").DataType(geo3dml::Field::Integer));
		property->DoubleValue(0, 0, 0.1);
		property->DoubleValue(0, 1, 0.2);
		property->DoubleValue(0, 2, -9999.25);
		property->TextValue(1, 0, "砂岩");
		property->TextValue(1, 1, "");
		property->TextValue(1, 2, "灰岩");
		property->BooleanValue(2, 0, true);
		property->BooleanValue(2, 1, false);
		property->BooleanValue(2, 2, true);
		property->IntValue(3, 0, 10);
		property->IntValue(3, 1, -20);
		property->IntValue(3, 2, 30);

		g3dsqlite::PropertyStore store(container_);
		std::int64_t propertyRowId = 0;
		ASSERT_TRUE(store.WriteProperty(property.get(), tin.get(), g3dsqlite::PropertyWriteOptions(), propertyRowId)) << store.Error();
		const std::string valuesByField = " FROM g3d_property_values v JOIN g3d_property_field f ON f.id = v.property_field_id WHERE f.property_id = " + std::to_string(propertyRowId);
		EXPECT_EQ(QueryInt("SELECT COUNT(*)" + valuesByField + ";"), 4);
		EXPECT_EQ(QueryInt("SELECT v.value_count" + valuesByField + " AND f.field_index = 0;"), 3);
		EXPECT_EQ(QueryInt("SELECT v.compressed" + valuesByField + " AND f.field_index = 0;"), 1);
		EXPECT_EQ(QueryInt("SELECT v.chunked" + valuesByField + " AND f.field_index = 0;"), 0);

		std::unique_ptr<geo3dml::ShapeProperty> restored(store.ReadProperty(propertyRowId, &factory_));
		ASSERT_NE(restored, nullptr) << store.Error();
		EXPECT_EQ(restored->GetID(), "prop-1");
		EXPECT_EQ(restored->Name(), "孔隙度场");
		EXPECT_EQ(restored->TargetShape(), "tin-prop");
		EXPECT_EQ(restored->TargetComponent(), geo3dml::ShapeProperty::Vertex);
		EXPECT_EQ(restored->VersionInfo().VersionNo(), "v1");
		EXPECT_EQ(restored->VersionInfo().Timestamp(), "2026-01-01T00:00:00Z");
		ASSERT_EQ(restored->GetFieldCount(), 4);
		EXPECT_EQ(restored->GetFieldAt(0).Uom(), "%");
		EXPECT_EQ(restored->GetFieldAt(0).NoDataValue(), "-9999.25");
		EXPECT_EQ(restored->GetFieldAt(1).DataType(), geo3dml::Field::Category);
		EXPECT_DOUBLE_EQ(restored->DoubleValue(0, 0), 0.1);
		EXPECT_DOUBLE_EQ(restored->DoubleValue(0, 2), -9999.25);
		EXPECT_EQ(restored->TextValue(1, 0), "砂岩");
		EXPECT_EQ(restored->TextValue(1, 1), "");
		EXPECT_EQ(restored->TextValue(1, 2), "灰岩");
		EXPECT_TRUE(restored->BooleanValue(2, 0));
		EXPECT_FALSE(restored->BooleanValue(2, 1));
		EXPECT_EQ(restored->IntValue(3, 1), -20);

		std::vector<g3dsqlite::PropertyRecord> records;
		ASSERT_TRUE(store.ListPropertiesByShape("tin-prop", records)) << store.Error();
		ASSERT_EQ(records.size(), 1u);
		EXPECT_EQ(records[0].rowId, propertyRowId);
		EXPECT_EQ(records[0].samplingTarget, "Vertex");
	}

	TEST_F(PropertyStoreTest, ValueCountMismatchFails) {
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-mismatch");
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(shapeStore_.WriteShape(tin.get(), "fc_tin_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << shapeStore_.Error();

		std::unique_ptr<geo3dml::ShapeProperty> property(factory_.NewShapeProperty());
		property->Target("tin-mismatch", geo3dml::ShapeProperty::Vertex);
		property->AddField(geo3dml::Field().Name("v").DataType(geo3dml::Field::Double));
		property->DoubleValue(0, 0, 1.0);
		property->DoubleValue(0, 1, 2.0);
		g3dsqlite::PropertyStore store(container_);
		std::int64_t propertyRowId = 0;
		EXPECT_FALSE(store.WriteProperty(property.get(), tin.get(), g3dsqlite::PropertyWriteOptions(), propertyRowId));
		EXPECT_FALSE(store.Error().empty());
	}

	TEST_F(PropertyStoreTest, TargetShapeMismatchFails) {
		std::unique_ptr<geo3dml::TIN> tin(factory_.NewTIN());
		tin->SetID("tin-target");
		tin->AppendVertex(0, 0, 0);
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(shapeStore_.WriteShape(tin.get(), "fc_tin_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << shapeStore_.Error();
		std::unique_ptr<geo3dml::ShapeProperty> property(factory_.NewShapeProperty());
		property->Target("other-shape", geo3dml::ShapeProperty::Vertex);
		property->AddField(geo3dml::Field().Name("v").DataType(geo3dml::Field::Double));
		property->DoubleValue(0, 0, 1.0);
		g3dsqlite::PropertyStore store(container_);
		std::int64_t propertyRowId = 0;
		EXPECT_FALSE(store.WriteProperty(property.get(), tin.get(), g3dsqlite::PropertyWriteOptions(), propertyRowId));
	}

	TEST_F(PropertyStoreTest, CuboidVoxelPropertyAndEdgeSampling) {
		std::unique_ptr<geo3dml::CuboidVolume> cuboid(factory_.NewCuboidVolume());
		cuboid->SetID("cuboid-prop");
		for (int i = 0; i < 8; ++i) {
			cuboid->AppendVertex(i % 2, (i / 2) % 2, i / 4);
		}
		cuboid->AppendCuboid(0, 1, 3, 2, 4, 5, 7, 6);
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(shapeStore_.WriteShape(cuboid.get(), "fc_cuboid_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << shapeStore_.Error();

		std::unique_ptr<geo3dml::ShapeProperty> voxelProperty(factory_.NewShapeProperty());
		voxelProperty->Target("cuboid-prop", geo3dml::ShapeProperty::Voxel);
		voxelProperty->AddField(geo3dml::Field().Name("density").DataType(geo3dml::Field::Double));
		voxelProperty->DoubleValue(0, 0, 2.65);
		g3dsqlite::PropertyStore store(container_);
		std::int64_t voxelRowId = 0;
		ASSERT_TRUE(store.WriteProperty(voxelProperty.get(), cuboid.get(), g3dsqlite::PropertyWriteOptions(), voxelRowId)) << store.Error();

		std::unique_ptr<geo3dml::ShapeProperty> edgeProperty(factory_.NewShapeProperty());
		edgeProperty->Target("cuboid-prop", geo3dml::ShapeProperty::Edge);
		edgeProperty->AddField(geo3dml::Field().Name("length").DataType(geo3dml::Field::Double));
		for (int i = 0; i < 12; ++i) {
			edgeProperty->DoubleValue(0, i, i * 0.5);
		}
		std::int64_t edgeRowId = 0;
		ASSERT_TRUE(store.WriteProperty(edgeProperty.get(), cuboid.get(), g3dsqlite::PropertyWriteOptions(), edgeRowId)) << store.Error();

		std::unique_ptr<geo3dml::ShapeProperty> restoredEdge(store.ReadProperty(edgeRowId, &factory_));
		ASSERT_NE(restoredEdge, nullptr) << store.Error();
		EXPECT_EQ(restoredEdge->GetValueCount(0), 12);
		EXPECT_DOUBLE_EQ(restoredEdge->DoubleValue(0, 11), 5.5);

		std::vector<g3dsqlite::PropertyRecord> records;
		ASSERT_TRUE(store.ListPropertiesByShape("cuboid-prop", records)) << store.Error();
		EXPECT_EQ(records.size(), 2u);
	}

	TEST_F(PropertyStoreTest, EnsureSchemaRegistersExtensions) {
		g3dsqlite::PropertyStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN ('g3d_property', 'g3d_property_field', 'g3d_property_values', 'g3d_property_values_chunk');"), 4);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name IN ('g3d_property', 'g3d_property_field', 'g3d_property_values', 'g3d_property_values_chunk') AND extension_name = 'geo3dml_3d';"), 4);
	}

	TEST_F(PropertyStoreTest, LargeValueArrayIsChunkedAndCascadesOnDelete) {
		std::unique_ptr<geo3dml::RectifiedGrid> grid(factory_.NewRectifiedGrid(geo3dml::Point3D(0, 0, 0), 1, 1, 1, 200, 200, 60));
		grid->SetID("grid-chunk");
		std::int64_t shapeRowId = 0;
		ASSERT_TRUE(shapeStore_.WriteShape(grid.get(), "fc_grid_1", 1, 4326, g3dsqlite::ShapeWriteOptions(), shapeRowId)) << shapeStore_.Error();
		const int voxelCount = 200 * 200 * 60;
		std::unique_ptr<geo3dml::ShapeProperty> property(factory_.NewShapeProperty());
		property->SetID("prop-chunk");
		property->Target("grid-chunk", geo3dml::ShapeProperty::Voxel);
		property->AddField(geo3dml::Field().Name("v").DataType(geo3dml::Field::Double));
		property->FillDoubleValue("v", voxelCount, 0.25);
		property->DoubleValue(0, 0, 1.5);
		property->DoubleValue(0, voxelCount - 1, -9999.25);
		g3dsqlite::PropertyStore store(container_);
		g3dsqlite::PropertyWriteOptions options;
		options.compressBlobs = false;
		options.chunkThresholdMB = 1;
		std::int64_t propertyRowId = 0;
		ASSERT_TRUE(store.WriteProperty(property.get(), grid.get(), options, propertyRowId)) << store.Error();
		int valuesRowId = QueryInt("SELECT v.id FROM g3d_property_values v JOIN g3d_property_field f ON f.id = v.property_field_id WHERE f.property_id = " + std::to_string(propertyRowId) + ";");
		EXPECT_EQ(QueryInt("SELECT chunked FROM g3d_property_values WHERE id = " + std::to_string(valuesRowId) + ";"), 1);
		EXPECT_EQ(QueryInt("SELECT \"values\" IS NULL FROM g3d_property_values WHERE id = " + std::to_string(valuesRowId) + ";"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_property_values_chunk WHERE property_values_id = " + std::to_string(valuesRowId) + ";"), 2);
		EXPECT_EQ(QueryInt("SELECT MIN(chunk_no) FROM g3d_property_values_chunk WHERE property_values_id = " + std::to_string(valuesRowId) + ";"), 0);
		EXPECT_EQ(QueryInt("SELECT MAX(chunk_no) FROM g3d_property_values_chunk WHERE property_values_id = " + std::to_string(valuesRowId) + ";"), 1);
		std::unique_ptr<geo3dml::ShapeProperty> restored(store.ReadProperty(propertyRowId, &factory_));
		ASSERT_NE(restored, nullptr) << store.Error();
		ASSERT_EQ(restored->GetValueCount(0), voxelCount);
		EXPECT_DOUBLE_EQ(restored->DoubleValue(0, 0), 1.5);
		EXPECT_DOUBLE_EQ(restored->DoubleValue(0, voxelCount / 2), 0.25);
		EXPECT_DOUBLE_EQ(restored->DoubleValue(0, voxelCount - 1), -9999.25);
		ASSERT_TRUE(container_.Connection().Execute("DELETE FROM g3d_property WHERE id = " + std::to_string(propertyRowId) + ";"));
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_property_field;"), 0);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_property_values;"), 0);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_property_values_chunk;"), 0);
	}
}
