#include <gtest/gtest.h>

#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Feature.h>
#include <geo3dml/FieldValue.h>
#include <filesystem>
#include <string>

#include "Container.h"
#include "CoreGeometryCodec.h"
#include "FeatureTableManager.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class FeatureTableManagerTest : public ::testing::Test {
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

		bool IsNull(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.IsColumnNull(0);
		}

		geo3dml::FeatureClass* MakeFeatureClass(const std::string& id, const std::string& name) {
			geo3dml::FeatureClass* featureClass = factory_.NewFeatureClass();
			featureClass->SetID(id);
			featureClass->SetName(name);
			featureClass->AddField(geo3dml::Field().Name("name").DataType(geo3dml::Field::Text).Label("名称").Description("要素名称"));
			featureClass->AddField(geo3dml::Field().Name("count").DataType(geo3dml::Field::Integer).Uom("个"));
			featureClass->AddField(geo3dml::Field().Name("depth").DataType(geo3dml::Field::Double).Uom("m").NoDataValue("-9999.25"));
			featureClass->AddField(geo3dml::Field().Name("valid").DataType(geo3dml::Field::Boolean));
			featureClass->AddField(geo3dml::Field().Name("lithology").DataType(geo3dml::Field::Category).Definition("岩性类别"));
			featureClass->AddField(geo3dml::Field().Name("extra").DataType(geo3dml::Field::Object));
			return featureClass;
		}

		geo3dml::Feature* MakePointFeature(const std::string& id, double x, double y, double z) {
			geo3dml::Feature* feature = factory_.NewFeature();
			feature->SetID(id);
			geo3dml::Point* point = factory_.NewPoint();
			point->SetPosition(x, y, z);
			feature->SetGeometry(point);
			return feature;
		}

		std::string filePath_;
		g3dsqlite::Container container_;
		geo3dml::DefaultObjectFactory factory_;
	};

	TEST_F(FeatureTableManagerTest, EnsureSchemaCreatesTablesAndRegistrations) {
		g3dsqlite::FeatureTableManager manager(container_);
		ASSERT_TRUE(manager.EnsureSchema()) << manager.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN ('gpkg_data_columns', 'gpkg_data_column_constraints', 'g3d_field_meta');"), 3);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'gpkg_data_columns' AND extension_name = 'gpkg_schema';"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'gpkg_data_column_constraints' AND extension_name = 'gpkg_schema';"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'g3d_field_meta' AND extension_name = 'geo3dml_3d';"), 1);
		EXPECT_TRUE(manager.EnsureSchema());
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE extension_name IN ('gpkg_schema', 'geo3dml_3d') AND table_name IN ('gpkg_data_columns', 'gpkg_data_column_constraints', 'g3d_field_meta');"), 3);
	}

	TEST_F(FeatureTableManagerTest, CreateFeatureTableRegistersEverything) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(MakeFeatureClass("fc-id-1", "钻孔"));
		featureClass->AddFeature(MakePointFeature("f-1", 100, 200, -50));
		featureClass->AddFeature(MakePointFeature("f-2", 300, 100, -80));
		std::string tableName = g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName(featureClass->GetName(), 1);
		ASSERT_TRUE(manager.CreateFeatureTable(*featureClass, tableName, 4326)) << manager.Error();

		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = '" + tableName + "';"), 1);
		EXPECT_EQ(QueryText("SELECT data_type FROM gpkg_contents WHERE table_name = '" + tableName + "';"), "features");
		EXPECT_EQ(QueryText("SELECT identifier FROM gpkg_contents WHERE table_name = '" + tableName + "';"), "fc-id-1");
		EXPECT_EQ(QueryText("SELECT description FROM gpkg_contents WHERE table_name = '" + tableName + "';"), "钻孔");
		EXPECT_EQ(QueryInt("SELECT srs_id FROM gpkg_contents WHERE table_name = '" + tableName + "';"), 4326);
		EXPECT_EQ(QueryInt("SELECT min_x FROM gpkg_contents WHERE table_name = '" + tableName + "';"), 100);
		EXPECT_EQ(QueryInt("SELECT max_y FROM gpkg_contents WHERE table_name = '" + tableName + "';"), 200);
		EXPECT_EQ(QueryText("SELECT geometry_type_name FROM gpkg_geometry_columns WHERE table_name = '" + tableName + "';"), "POINT");
		EXPECT_EQ(QueryText("SELECT column_name FROM gpkg_geometry_columns WHERE table_name = '" + tableName + "';"), "geom");
		EXPECT_EQ(QueryInt("SELECT z FROM gpkg_geometry_columns WHERE table_name = '" + tableName + "';"), 2);
		EXPECT_EQ(QueryInt("SELECT m FROM gpkg_geometry_columns WHERE table_name = '" + tableName + "';"), 0);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_data_columns WHERE table_name = '" + tableName + "';"), 6);
		EXPECT_EQ(QueryText("SELECT name FROM gpkg_data_columns WHERE table_name = '" + tableName + "' AND column_name = 'f_name';"), "name");
		EXPECT_EQ(QueryText("SELECT title FROM gpkg_data_columns WHERE table_name = '" + tableName + "' AND column_name = 'f_name';"), "名称");
		EXPECT_EQ(QueryText("SELECT description FROM gpkg_data_columns WHERE table_name = '" + tableName + "' AND column_name = 'f_name';"), "要素名称");
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_field_meta WHERE table_name = '" + tableName + "';"), 6);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM pragma_table_info('g3d_field_meta');"), 7);
		EXPECT_EQ(QueryText("SELECT value_type FROM g3d_field_meta WHERE table_name = '" + tableName + "' AND column_name = 'f_depth';"), "Double");
		EXPECT_EQ(QueryText("SELECT uom FROM g3d_field_meta WHERE table_name = '" + tableName + "' AND column_name = 'f_depth';"), "m");
		EXPECT_EQ(QueryText("SELECT no_data_value FROM g3d_field_meta WHERE table_name = '" + tableName + "' AND column_name = 'f_depth';"), "-9999.25");
		EXPECT_EQ(QueryText("SELECT definition FROM g3d_field_meta WHERE table_name = '" + tableName + "' AND column_name = 'f_lithology';"), "岩性类别");
	}

	TEST_F(FeatureTableManagerTest, FieldColumnNamesAcceptArbitraryIdentifiers) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(factory_.NewFeatureClass());
		featureClass->SetID("fc-weird");
		featureClass->SetName("weird");
		featureClass->AddField(geo3dml::Field().Name("a b").DataType(geo3dml::Field::Text));
		featureClass->AddField(geo3dml::Field().Name("select").DataType(geo3dml::Field::Integer));
		featureClass->AddField(geo3dml::Field().Name("带中文").DataType(geo3dml::Field::Double));
		featureClass->AddField(geo3dml::Field().Name("q\"uote").DataType(geo3dml::Field::Boolean));
		featureClass->AddField(geo3dml::Field().Name("g3d_id").DataType(geo3dml::Field::Text));
		ASSERT_TRUE(manager.CreateFeatureTable(*featureClass, "fc_weird_1", 4326)) << manager.Error();

		geo3dml::Feature* feature = MakePointFeature("weird-1", 0, 0, 0);
		feature->SetField(geo3dml::FieldValue("a b", std::string("文本")));
		feature->SetField(geo3dml::FieldValue("select", 42));
		feature->SetField(geo3dml::FieldValue("带中文", 3.14));
		feature->SetField(geo3dml::FieldValue("q\"uote", true));
		feature->SetField(geo3dml::FieldValue("g3d_id", std::string("not-reserved")));
		featureClass->AddFeature(feature);
		std::int64_t fid = 0;
		g3dsqlite::CoreGeometryCodec codec;
		std::string blob;
		ASSERT_TRUE(codec.Encode(feature->GetGeometry(), 4326, blob)) << codec.Error();
		ASSERT_TRUE(manager.InsertFeature("fc_weird_1", *featureClass, *feature, blob.data(), static_cast<int>(blob.size()), fid)) << manager.Error();
		EXPECT_EQ(QueryText("SELECT \"f_a b\" FROM fc_weird_1 WHERE fid = 1;"), "文本");
		EXPECT_EQ(QueryInt("SELECT \"f_select\" FROM fc_weird_1 WHERE fid = 1;"), 42);
		EXPECT_EQ(QueryText("SELECT \"f_带中文\" FROM fc_weird_1 WHERE fid = 1;"), "3.14");
		EXPECT_EQ(QueryInt("SELECT \"f_q\"\"uote\" FROM fc_weird_1 WHERE fid = 1;"), 1);
		EXPECT_EQ(QueryText("SELECT \"f_g3d_id\" FROM fc_weird_1 WHERE fid = 1;"), "not-reserved");
		EXPECT_EQ(QueryText("SELECT g3d_id FROM fc_weird_1 WHERE fid = 1;"), "weird-1");
	}

	TEST_F(FeatureTableManagerTest, DuplicateFieldNamesFail) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(factory_.NewFeatureClass());
		featureClass->SetID("fc-dup");
		featureClass->AddField(geo3dml::Field().Name("Abc").DataType(geo3dml::Field::Text));
		featureClass->AddField(geo3dml::Field().Name("abc").DataType(geo3dml::Field::Integer));
		EXPECT_FALSE(manager.CreateFeatureTable(*featureClass, "fc_dup_1", 4326));
		EXPECT_FALSE(manager.Error().empty());
	}

	TEST_F(FeatureTableManagerTest, UnknownFieldTypeFails) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(factory_.NewFeatureClass());
		featureClass->SetID("fc-unknown");
		featureClass->AddField(geo3dml::Field().Name("x").DataType(geo3dml::Field::Unknown));
		EXPECT_FALSE(manager.CreateFeatureTable(*featureClass, "fc_unknown_1", 4326));
	}

	TEST_F(FeatureTableManagerTest, InsertFeatureBindsValuesByType) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(MakeFeatureClass("fc-values", "values"));
		ASSERT_TRUE(manager.CreateFeatureTable(*featureClass, "fc_values_1", 4326)) << manager.Error();

		geo3dml::Feature* feature = MakePointFeature("v-1", 1, 2, 3);
		feature->SetName("要素一");
		feature->SetField(geo3dml::FieldValue("name", std::string("花岗岩")));
		feature->SetField(geo3dml::FieldValue("count", 7));
		feature->SetField(geo3dml::FieldValue("depth", -9999.25));
		feature->SetField(geo3dml::FieldValue("valid", false));
		feature->SetField(geo3dml::FieldValue("lithology", std::string("灰岩")));
		featureClass->AddFeature(feature);
		g3dsqlite::CoreGeometryCodec codec;
		std::string blob;
		ASSERT_TRUE(codec.Encode(feature->GetGeometry(), 4326, blob)) << codec.Error();
		std::int64_t fid = 0;
		ASSERT_TRUE(manager.InsertFeature("fc_values_1", *featureClass, *feature, blob.data(), static_cast<int>(blob.size()), fid)) << manager.Error();
		EXPECT_EQ(fid, 1);
		EXPECT_EQ(QueryText("SELECT g3d_name FROM fc_values_1 WHERE fid = 1;"), "要素一");
		EXPECT_EQ(QueryText("SELECT f_name FROM fc_values_1 WHERE fid = 1;"), "花岗岩");
		EXPECT_EQ(QueryInt("SELECT f_count FROM fc_values_1 WHERE fid = 1;"), 7);
		EXPECT_EQ(QueryText("SELECT f_depth FROM fc_values_1 WHERE fid = 1;"), "-9999.25");
		EXPECT_EQ(QueryInt("SELECT f_valid FROM fc_values_1 WHERE fid = 1;"), 0);
		EXPECT_EQ(QueryText("SELECT f_lithology FROM fc_values_1 WHERE fid = 1;"), "灰岩");
		EXPECT_TRUE(IsNull("SELECT f_extra FROM fc_values_1 WHERE fid = 1;"));
		EXPECT_FALSE(IsNull("SELECT geom FROM fc_values_1 WHERE fid = 1;"));

		geo3dml::Feature* sparse = MakePointFeature("v-2", 4, 5, 6);
		featureClass->AddFeature(sparse);
		ASSERT_TRUE(manager.InsertFeature("fc_values_1", *featureClass, *sparse, nullptr, 0, fid)) << manager.Error();
		EXPECT_EQ(fid, 2);
		EXPECT_TRUE(IsNull("SELECT f_name FROM fc_values_1 WHERE fid = 2;"));
		EXPECT_TRUE(IsNull("SELECT g3d_name FROM fc_values_1 WHERE fid = 2;"));
		EXPECT_TRUE(IsNull("SELECT geom FROM fc_values_1 WHERE fid = 2;"));
	}

	TEST_F(FeatureTableManagerTest, FeatureIdMustBeUniqueAcrossTables) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> class1(MakeFeatureClass("fc-a", "a"));
		std::unique_ptr<geo3dml::FeatureClass> class2(MakeFeatureClass("fc-b", "b"));
		ASSERT_TRUE(manager.CreateFeatureTable(*class1, "fc_a_1", 4326)) << manager.Error();
		ASSERT_TRUE(manager.CreateFeatureTable(*class2, "fc_b_2", 4326)) << manager.Error();
		geo3dml::Feature* feature1 = MakePointFeature("same-id", 0, 0, 0);
		class1->AddFeature(feature1);
		std::int64_t fid = 0;
		ASSERT_TRUE(manager.InsertFeature("fc_a_1", *class1, *feature1, nullptr, 0, fid)) << manager.Error();
		geo3dml::Feature* feature2 = MakePointFeature("same-id", 1, 1, 1);
		class2->AddFeature(feature2);
		EXPECT_FALSE(manager.InsertFeature("fc_b_2", *class2, *feature2, nullptr, 0, fid));
		EXPECT_FALSE(manager.Error().empty());
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM fc_b_2;"), 0);
	}

	TEST_F(FeatureTableManagerTest, UndeclaredFieldValueFails) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(MakeFeatureClass("fc-undeclared", "u"));
		ASSERT_TRUE(manager.CreateFeatureTable(*featureClass, "fc_undeclared_1", 4326)) << manager.Error();
		geo3dml::Feature* feature = MakePointFeature("u-1", 0, 0, 0);
		feature->SetField(geo3dml::FieldValue("not_declared", 1));
		featureClass->AddFeature(feature);
		std::int64_t fid = 0;
		EXPECT_FALSE(manager.InsertFeature("fc_undeclared_1", *featureClass, *feature, nullptr, 0, fid));
	}

	TEST_F(FeatureTableManagerTest, ReadFieldDefinitionsRoundTrip) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(MakeFeatureClass("fc-fields", "fields"));
		ASSERT_TRUE(manager.CreateFeatureTable(*featureClass, "fc_fields_1", 4326)) << manager.Error();
		std::vector<geo3dml::Field> fields;
		ASSERT_TRUE(manager.ReadFieldDefinitions("fc_fields_1", fields)) << manager.Error();
		ASSERT_EQ(fields.size(), 6u);
		EXPECT_EQ(fields[0].Name(), "name");
		EXPECT_EQ(fields[0].DataType(), geo3dml::Field::Text);
		EXPECT_EQ(fields[0].Label(), "名称");
		EXPECT_EQ(fields[0].Description(), "要素名称");
		EXPECT_EQ(fields[2].Name(), "depth");
		EXPECT_EQ(fields[2].DataType(), geo3dml::Field::Double);
		EXPECT_EQ(fields[2].Uom(), "m");
		EXPECT_EQ(fields[2].NoDataValue(), "-9999.25");
		EXPECT_EQ(fields[3].DataType(), geo3dml::Field::Boolean);
		EXPECT_EQ(fields[4].DataType(), geo3dml::Field::Category);
		EXPECT_EQ(fields[4].Definition(), "岩性类别");
		EXPECT_EQ(fields[5].DataType(), geo3dml::Field::Object);
	}

	TEST_F(FeatureTableManagerTest, DetermineGeometryTypeName) {
		geo3dml::FeatureClass empty;
		EXPECT_EQ(g3dsqlite::FeatureTableManager::DetermineGeometryTypeName(empty), "GEOMETRY");

		geo3dml::FeatureClass points;
		points.AddFeature(MakePointFeature("p-1", 0, 0, 0));
		points.AddFeature(MakePointFeature("p-2", 1, 1, 1));
		EXPECT_EQ(g3dsqlite::FeatureTableManager::DetermineGeometryTypeName(points), "POINT");

		geo3dml::FeatureClass mixed;
		mixed.AddFeature(MakePointFeature("m-1", 0, 0, 0));
		geo3dml::Feature* lineFeature = factory_.NewFeature();
		lineFeature->SetID("m-2");
		geo3dml::LineString* line = factory_.NewLineString();
		line->AddVertex(0, 0, 0);
		line->AddVertex(1, 1, 1);
		lineFeature->SetGeometry(line);
		mixed.AddFeature(lineFeature);
		EXPECT_EQ(g3dsqlite::FeatureTableManager::DetermineGeometryTypeName(mixed), "GEOMETRY");

		geo3dml::FeatureClass withTin;
		withTin.AddFeature(MakePointFeature("t-1", 0, 0, 0));
		geo3dml::Feature* tinFeature = factory_.NewFeature();
		tinFeature->SetID("t-2");
		tinFeature->SetGeometry(factory_.NewTIN());
		withTin.AddFeature(tinFeature);
		EXPECT_EQ(g3dsqlite::FeatureTableManager::DetermineGeometryTypeName(withTin), "GEOMETRY");

		geo3dml::FeatureClass annotationOnly;
		geo3dml::Feature* annotationFeature = factory_.NewFeature();
		annotationFeature->SetID("a-1");
		geo3dml::Annotation* annotation = factory_.NewAnnotation();
		annotation->AddPoint(0, 0, 0);
		annotationFeature->SetGeometry(annotation);
		annotationOnly.AddFeature(annotationFeature);
		EXPECT_EQ(g3dsqlite::FeatureTableManager::DetermineGeometryTypeName(annotationOnly), "MULTIPOINT");
	}

	TEST_F(FeatureTableManagerTest, ExtendedGeometryStoresNullGeom) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(factory_.NewFeatureClass());
		featureClass->SetID("fc-tin");
		featureClass->SetName("tin");
		geo3dml::Feature* feature = factory_.NewFeature();
		feature->SetID("tin-1");
		feature->SetGeometry(factory_.NewTIN());
		featureClass->AddFeature(feature);
		ASSERT_TRUE(manager.CreateFeatureTable(*featureClass, "fc_tin_1", 4326)) << manager.Error();
		EXPECT_EQ(QueryText("SELECT geometry_type_name FROM gpkg_geometry_columns WHERE table_name = 'fc_tin_1';"), "GEOMETRY");
		std::int64_t fid = 0;
		ASSERT_TRUE(manager.InsertFeature("fc_tin_1", *featureClass, *feature, nullptr, 0, fid)) << manager.Error();
		EXPECT_TRUE(IsNull("SELECT geom FROM fc_tin_1 WHERE fid = 1;"));
	}

	TEST_F(FeatureTableManagerTest, UpdateBoundsRefreshesContents) {
		g3dsqlite::FeatureTableManager manager(container_);
		std::unique_ptr<geo3dml::FeatureClass> featureClass(MakeFeatureClass("fc-bounds", "bounds"));
		ASSERT_TRUE(manager.CreateFeatureTable(*featureClass, "fc_bounds_1", 4326)) << manager.Error();
		EXPECT_TRUE(IsNull("SELECT min_x FROM gpkg_contents WHERE table_name = 'fc_bounds_1';"));
		geo3dml::Box3D bounds(geo3dml::Point3D(-10, -20, -30), geo3dml::Point3D(10, 20, 30));
		ASSERT_TRUE(manager.UpdateBounds("fc_bounds_1", bounds)) << manager.Error();
		EXPECT_EQ(QueryInt("SELECT min_x FROM gpkg_contents WHERE table_name = 'fc_bounds_1';"), -10);
		EXPECT_EQ(QueryInt("SELECT max_y FROM gpkg_contents WHERE table_name = 'fc_bounds_1';"), 20);
		std::string lastChange = QueryText("SELECT last_change FROM gpkg_contents WHERE table_name = 'fc_bounds_1';");
		ASSERT_EQ(lastChange.size(), 24u);
		EXPECT_EQ(lastChange[23], 'Z');
	}

	TEST(FeatureTableManagerStaticTest, SanitizeFeatureClassTableName) {
		EXPECT_EQ(g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName("Drill", 3), "fc_Drill_3");
		EXPECT_EQ(g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName("钻孔", 1), std::string("fc_") + std::string(6, '_') + "_1");
		EXPECT_EQ(g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName("123abc", 2), "fc_123abc_2");
		EXPECT_EQ(g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName("a-b.c", 5), "fc_a_b_c_5");
		std::string longName(200, 'x');
		std::string tableName = g3dsqlite::FeatureTableManager::SanitizeFeatureClassTableName(longName, 12345);
		EXPECT_LE(tableName.size(), 64u);
		EXPECT_EQ(tableName.substr(0, 3), "fc_");
		EXPECT_EQ(tableName.substr(tableName.size() - 6), "_12345");
	}
}
