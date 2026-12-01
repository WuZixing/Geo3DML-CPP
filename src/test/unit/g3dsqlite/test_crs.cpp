#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "Container.h"
#include "CRSRegistry.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class CRSRegistryTest : public ::testing::Test {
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

		geo3dml::ModelMetadata MakeMetadata(const std::string& crsId, const std::string& crsParam = "",
			const std::string& verticalCategory = "", const std::string& verticalValue = "") {
			geo3dml::ModelMetadata metadata;
			metadata.SetCoordRefSysID(crsId);
			metadata.SetCoordRefSysParam(crsParam);
			metadata.SetVerticalRefSysCategory(verticalCategory);
			metadata.SetVerticalRefSysValue(verticalValue);
			return metadata;
		}

		std::string filePath_;
		g3dsqlite::Container container_;
	};

	TEST_F(CRSRegistryTest, EnsureSchemaCreatesTableAndRegistration) {
		g3dsqlite::CRSRegistry registry(container_);
		ASSERT_TRUE(registry.EnsureSchema()) << registry.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'g3d_crs_source';"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'g3d_crs_source' AND column_name IS NULL AND extension_name = 'geo3dml_3d' AND scope = 'read-write';"), 1);
		EXPECT_TRUE(registry.EnsureSchema());
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'g3d_crs_source';"), 1);
	}

	TEST_F(CRSRegistryTest, RegisterEPSG4326ReusesSeededRow) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG:4326"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4326);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = 4326;"), 1);
		EXPECT_EQ(QueryText("SELECT definition FROM gpkg_spatial_ref_sys WHERE srs_id = 4326;").substr(0, 6), "GEOGCS");
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_crs_source WHERE srs_id = 4326;"), 1);
		EXPECT_EQ(QueryText("SELECT geo3dml_crs_id FROM g3d_crs_source WHERE srs_id = 4326;"), "EPSG:4326");
	}

	TEST_F(CRSRegistryTest, RegisterEPSGCodeForms) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("urn:ogc:def:crs:EPSG::4526"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4526);
		EXPECT_EQ(QueryText("SELECT organization FROM gpkg_spatial_ref_sys WHERE srs_id = 4526;"), "EPSG");
		EXPECT_EQ(QueryText("SELECT definition FROM gpkg_spatial_ref_sys WHERE srs_id = 4526;").substr(0, 6), "PROJCS");
		EXPECT_EQ(QueryText("SELECT definition_12_063 FROM gpkg_spatial_ref_sys WHERE srs_id = 4526;").substr(0, 7), "PROJCRS");

		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("http://www.opengis.net/def/crs/EPSG/0/4490"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4490);
	}

	TEST_F(CRSRegistryTest, RegisterAuthorityIdentifierWithParameter) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG", "4526"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4526);
		EXPECT_EQ(QueryText("SELECT geo3dml_crs_id FROM g3d_crs_source WHERE srs_id = 4526;"), "EPSG");
		EXPECT_EQ(QueryText("SELECT geo3dml_crs_param FROM g3d_crs_source WHERE srs_id = 4526;"), "4526");
	}

	TEST_F(CRSRegistryTest, RegisterByNameAndAlias) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("CGCS2000"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4490);
		EXPECT_FALSE(registry.RegisterModelCRS(MakeMetadata("2000国家大地坐标系"), srsId));
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("WGS 84 / UTM zone 50N"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 32650);
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("西安80"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4610);
	}

	TEST_F(CRSRegistryTest, ChineseAliasResolvesToEPSGCode) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("2000国家大地坐标系"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4490);
		EXPECT_EQ(QueryText("SELECT organization FROM gpkg_spatial_ref_sys WHERE srs_id = 4490;"), "EPSG");
	}

	TEST_F(CRSRegistryTest, RegisterLocalEngineeringCRS) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId1 = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("Mine site"), srsId1)) << registry.Error();
		EXPECT_GE(srsId1, 1000000);
		EXPECT_EQ(QueryText("SELECT organization FROM gpkg_spatial_ref_sys WHERE srs_id = " + std::to_string(srsId1) + ";"), "Geo3DML");
		EXPECT_EQ(QueryText("SELECT definition FROM gpkg_spatial_ref_sys WHERE srs_id = " + std::to_string(srsId1) + ";").substr(0, 8), "LOCAL_CS");
		EXPECT_EQ(QueryText("SELECT definition_12_063 FROM gpkg_spatial_ref_sys WHERE srs_id = " + std::to_string(srsId1) + ";").substr(0, 6), "ENGCRS");
		int srsId2 = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("Other site"), srsId2)) << registry.Error();
		EXPECT_EQ(srsId2, srsId1 + 1);
	}

	TEST_F(CRSRegistryTest, SharedCRSReusesRowWithoutDuplicateSource) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId1 = 0;
		int srsId2 = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG", "4526", "国家高程系", "1985年国家高程系"), srsId1)) << registry.Error();
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG", "4526", "国家高程系", "1985年国家高程系"), srsId2)) << registry.Error();
		EXPECT_EQ(srsId1, srsId2);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_crs_source WHERE srs_id = 4526;"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = 4526;"), 1);
	}

	TEST_F(CRSRegistryTest, SameHorizontalDifferentVerticalKeepsMultipleRows) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId1 = 0;
		int srsId2 = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG", "4526", "国家高程系", "1985年国家高程系"), srsId1)) << registry.Error();
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG", "4526", "大地高程系", ""), srsId2)) << registry.Error();
		EXPECT_EQ(srsId1, srsId2);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_crs_source WHERE srs_id = 4526;"), 2);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = 4526;"), 1);
	}

	TEST_F(CRSRegistryTest, ConflictingRawStringsFail) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG:4526"), srsId)) << registry.Error();
		EXPECT_FALSE(registry.RegisterModelCRS(MakeMetadata("EPSG", "4526"), srsId));
		EXPECT_FALSE(registry.Error().empty());
	}

	TEST_F(CRSRegistryTest, RecognizedVerticalBuildsCompoundCRS) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG:4326", "", "国家高程系", "1985年国家高程系"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4326);
		EXPECT_EQ(QueryText("SELECT definition FROM gpkg_spatial_ref_sys WHERE srs_id = 4326;").substr(0, 8), "COMPD_CS");
		EXPECT_EQ(QueryText("SELECT definition_12_063 FROM gpkg_spatial_ref_sys WHERE srs_id = 4326;").substr(0, 11), "COMPOUNDCRS");
		EXPECT_EQ(QueryText("SELECT vertical_category FROM g3d_crs_source WHERE srs_id = 4326;"), "国家高程系");
		EXPECT_EQ(QueryText("SELECT vertical_value FROM g3d_crs_source WHERE srs_id = 4326;"), "1985年国家高程系");
	}

	TEST_F(CRSRegistryTest, VerticalEPSGCodeBuildsCompoundCRS) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG:4490", "", "大地高程系", "EPSG:5773"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 4490);
		EXPECT_EQ(QueryText("SELECT definition_12_063 FROM gpkg_spatial_ref_sys WHERE srs_id = 4490;").substr(0, 11), "COMPOUNDCRS");
	}

	TEST_F(CRSRegistryTest, UnrecognizedVerticalKeepsRawStrings) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG:4326", "", "自定义", "某矿区高程系"), srsId)) << registry.Error();
		EXPECT_EQ(QueryText("SELECT definition FROM gpkg_spatial_ref_sys WHERE srs_id = 4326;").substr(0, 6), "GEOGCS");
		EXPECT_EQ(QueryText("SELECT vertical_value FROM g3d_crs_source WHERE srs_id = 4326;"), "某矿区高程系");
	}

	TEST_F(CRSRegistryTest, UnknownEPSGCodeFailsWithoutWKT) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		EXPECT_FALSE(registry.RegisterModelCRS(MakeMetadata("EPSG:999999"), srsId));
		EXPECT_FALSE(registry.Error().empty());
		g3dsqlite::CRSWKT wkt;
		wkt.wkt1 = "GEOGCS[\"Custom\",DATUM[\"Custom\",SPHEROID[\"Custom\",6378137,298.257223563]],PRIMEM[\"Greenwich\",0],UNIT[\"degree\",0.0174532925199433]]";
		wkt.wkt2 = "GEODCRS[\"Custom\",DATUM[\"Custom\",ELLIPSOID[\"Custom\",6378137,298.257223563,LENGTHUNIT[\"metre\",1]]],CS[ellipsoidal,2],AXIS[\"latitude\",north],AXIS[\"longitude\",east],ANGLEUNIT[\"degree\",0.0174532925199433]]";
		registry.SetExplicitWKT("EPSG:999999", wkt);
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("EPSG:999999"), srsId)) << registry.Error();
		EXPECT_EQ(srsId, 999999);
		EXPECT_EQ(QueryText("SELECT definition FROM gpkg_spatial_ref_sys WHERE srs_id = 999999;"), wkt.wkt1);
	}

	TEST_F(CRSRegistryTest, ExplicitWKTForNonEPSGIdentifier) {
		g3dsqlite::CRSRegistry registry(container_);
		g3dsqlite::CRSWKT wkt;
		wkt.wkt1 = "LOCAL_CS[\"Injected\",LOCAL_DATUM[\"Injected\",10000],UNIT[\"metre\",1]]";
		wkt.wkt2 = "ENGCRS[\"Injected\",EDATUM[\"Injected\"],CS[Cartesian,2],AXIS[\"x\",east],AXIS[\"y\",north],LENGTHUNIT[\"metre\",1]]";
		registry.SetExplicitWKT("Injected", wkt);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata("Injected"), srsId)) << registry.Error();
		EXPECT_GE(srsId, 1000000);
		EXPECT_EQ(QueryText("SELECT definition FROM gpkg_spatial_ref_sys WHERE srs_id = " + std::to_string(srsId) + ";"), wkt.wkt1);
	}

	TEST_F(CRSRegistryTest, EmptyCRSIdentifierUsesUndefinedCartesian) {
		g3dsqlite::CRSRegistry registry(container_);
		int srsId = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata(""), srsId)) << registry.Error();
		EXPECT_EQ(srsId, -1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_crs_source WHERE srs_id = -1;"), 1);
		int srsId2 = 0;
		ASSERT_TRUE(registry.RegisterModelCRS(MakeMetadata(""), srsId2)) << registry.Error();
		EXPECT_EQ(srsId2, -1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_crs_source WHERE srs_id = -1;"), 1);
	}

	TEST(CRSRegistryStaticTest, ParseEPSGCode) {
		int code = 0;
		EXPECT_TRUE(g3dsqlite::CRSRegistry::ParseEPSGCode("EPSG:4326", code));
		EXPECT_EQ(code, 4326);
		EXPECT_TRUE(g3dsqlite::CRSRegistry::ParseEPSGCode(" epsg:4526 ", code));
		EXPECT_EQ(code, 4526);
		EXPECT_TRUE(g3dsqlite::CRSRegistry::ParseEPSGCode("urn:ogc:def:crs:EPSG::4326", code));
		EXPECT_EQ(code, 4326);
		EXPECT_TRUE(g3dsqlite::CRSRegistry::ParseEPSGCode("urn:ogc:def:crs:EPSG:6.6:4526", code));
		EXPECT_EQ(code, 4526);
		EXPECT_TRUE(g3dsqlite::CRSRegistry::ParseEPSGCode("http://www.opengis.net/def/crs/EPSG/0/4490", code));
		EXPECT_EQ(code, 4490);
		EXPECT_TRUE(g3dsqlite::CRSRegistry::ParseEPSGCode("https://www.opengis.net/def/crs/EPSG/9.8.1/32650", code));
		EXPECT_EQ(code, 32650);
		EXPECT_FALSE(g3dsqlite::CRSRegistry::ParseEPSGCode("EPSG", code));
		EXPECT_FALSE(g3dsqlite::CRSRegistry::ParseEPSGCode("EPSG:abc", code));
		EXPECT_FALSE(g3dsqlite::CRSRegistry::ParseEPSGCode("EPSG:4326x", code));
		EXPECT_FALSE(g3dsqlite::CRSRegistry::ParseEPSGCode("CGCS2000", code));
		EXPECT_FALSE(g3dsqlite::CRSRegistry::ParseEPSGCode("", code));
		EXPECT_FALSE(g3dsqlite::CRSRegistry::ParseEPSGCode("EPSG:-1", code));
	}
}
