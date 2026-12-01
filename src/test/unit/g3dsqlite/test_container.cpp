#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "Container.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class ContainerTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
		}

		void TearDown() override {
			std::filesystem::remove(filePath_);
		}

		bool Tamper(const std::string& sql) {
			g3dsqlite::SQLiteConnection connection;
			if (!connection.Open(filePath_, false)) {
				return false;
			}
			bool ok = connection.Execute(sql);
			connection.Close();
			return ok;
		}

		int QueryInt(g3dsqlite::SQLiteConnection& connection, const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(connection.Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnInt(0);
		}

		std::string QueryText(g3dsqlite::SQLiteConnection& connection, const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(connection.Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnText(0);
		}

		std::string filePath_;
	};

	TEST_F(ContainerTest, CreateInitializesContainer) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		EXPECT_TRUE(container.IsOK());
		EXPECT_TRUE(std::filesystem::exists(filePath_));

		g3dsqlite::SQLiteConnection& connection = container.Connection();
		EXPECT_EQ(QueryInt(connection, "PRAGMA application_id;"), g3dsqlite::Container::ApplicationId);
		EXPECT_EQ(QueryInt(connection, "PRAGMA user_version;"), g3dsqlite::Container::UserVersion);
		EXPECT_EQ(QueryText(connection, "PRAGMA encoding;"), "UTF-8");
		EXPECT_EQ(QueryInt(connection, "PRAGMA foreign_keys;"), 1);

		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN ('gpkg_spatial_ref_sys', 'gpkg_contents', 'gpkg_geometry_columns', 'gpkg_extensions', 'g3d_info');"), 5);
		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM gpkg_spatial_ref_sys;"), 3);
		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = -1 AND organization = 'NONE' AND definition = 'undefined' AND definition_12_063 = 'undefined';"), 1);
		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = 0 AND organization = 'NONE' AND definition = 'undefined' AND definition_12_063 = 'undefined';"), 1);
		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = 4326 AND organization = 'EPSG' AND definition LIKE 'GEOGCS%' AND definition_12_063 LIKE 'GEOGCRS%';"), 1);

		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'g3d_info' AND column_name IS NULL AND extension_name = 'geo3dml_3d' AND scope = 'read-write';"), 1);
		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'gpkg_spatial_ref_sys' AND column_name = 'definition_12_063' AND extension_name = 'gpkg_crs_wkt' AND scope = 'read-write';"), 1);

		EXPECT_EQ(QueryInt(connection, "SELECT COUNT(*) FROM g3d_info;"), 1);
		EXPECT_EQ(QueryText(connection, "SELECT extension_version FROM g3d_info;"), g3dsqlite::Container::ExtensionVersion);
		EXPECT_EQ(QueryText(connection, "SELECT writer_name FROM g3d_info;"), "Geo3DML-CPP");
		std::string createdUtc = QueryText(connection, "SELECT created_utc FROM g3d_info;");
		ASSERT_EQ(createdUtc.size(), 24u);
		EXPECT_EQ(createdUtc[10], 'T');
		EXPECT_EQ(createdUtc[23], 'Z');
	}

	TEST_F(ContainerTest, CreateFailsWhenFileExists) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		container.Close();

		g3dsqlite::Container second;
		EXPECT_FALSE(second.Create(filePath_));
		EXPECT_FALSE(second.IsOK());
		EXPECT_FALSE(second.Error().empty());
	}

	TEST_F(ContainerTest, OpenValidatesCreatedContainer) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		container.Close();

		g3dsqlite::Container reader;
		EXPECT_TRUE(reader.Open(filePath_)) << reader.Error();
		EXPECT_TRUE(reader.IsOK());
		EXPECT_TRUE(reader.Validate());
	}

	TEST_F(ContainerTest, OpenFailsOnPlainSQLiteDatabase) {
		{
			g3dsqlite::SQLiteConnection connection;
			ASSERT_TRUE(connection.Open(filePath_, false));
			ASSERT_TRUE(connection.Execute("CREATE TABLE t (x INTEGER);"));
			connection.Close();
		}
		g3dsqlite::Container container;
		EXPECT_FALSE(container.Open(filePath_));
		EXPECT_FALSE(container.Error().empty());
	}

	TEST_F(ContainerTest, OpenFailsOnWrongUserVersion) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		container.Close();
		ASSERT_TRUE(Tamper("PRAGMA user_version = 10200;"));

		g3dsqlite::Container reader;
		EXPECT_FALSE(reader.Open(filePath_));
	}

	TEST_F(ContainerTest, OpenFailsOnMissingRequiredTable) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		container.Close();
		ASSERT_TRUE(Tamper("DROP TABLE g3d_info;"));

		g3dsqlite::Container reader;
		EXPECT_FALSE(reader.Open(filePath_));
	}

	TEST_F(ContainerTest, OpenFailsOnMissingRequiredSRSRow) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		container.Close();
		ASSERT_TRUE(Tamper("DELETE FROM gpkg_spatial_ref_sys WHERE srs_id = 0;"));

		g3dsqlite::Container reader;
		EXPECT_FALSE(reader.Open(filePath_));
	}

	TEST_F(ContainerTest, OpenFailsOnMissingExtensionRegistration) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		container.Close();
		ASSERT_TRUE(Tamper("DELETE FROM gpkg_extensions WHERE extension_name = 'geo3dml_3d';"));

		g3dsqlite::Container reader;
		EXPECT_FALSE(reader.Open(filePath_));
	}

	TEST_F(ContainerTest, OpenFailsOnUnsupportedExtensionVersion) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		container.Close();
		ASSERT_TRUE(Tamper("UPDATE g3d_info SET extension_version = '9.9';"));

		g3dsqlite::Container reader;
		EXPECT_FALSE(reader.Open(filePath_));
	}

	TEST_F(ContainerTest, ValidateFailsOnForeignKeyViolation) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();
		ASSERT_TRUE(container.Connection().Execute("PRAGMA foreign_keys = OFF;"));
		ASSERT_TRUE(container.Connection().Execute("INSERT INTO gpkg_contents (table_name, data_type, srs_id) VALUES ('bad_table', 'features', 999999);"));

		EXPECT_FALSE(container.Validate());
		EXPECT_FALSE(container.Error().empty());
	}

	TEST_F(ContainerTest, RegisterExtensionAndQuery) {
		g3dsqlite::Container container;
		ASSERT_TRUE(container.Create(filePath_)) << container.Error();

		EXPECT_TRUE(container.RegisterExtension("g3d_model", "", g3dsqlite::Container::ExtensionName, "read-write", g3dsqlite::Container::ExtensionDefinitionURI));
		EXPECT_TRUE(container.IsExtensionRegistered("g3d_model", "", g3dsqlite::Container::ExtensionName));
		EXPECT_FALSE(container.IsExtensionRegistered("g3d_model", "geom", g3dsqlite::Container::ExtensionName));

		EXPECT_TRUE(container.RegisterExtension("fc_demo", "geom", "gpkg_rtree_index", "write-only", g3dsqlite::Container::RTreeExtensionDefinitionURI));
		EXPECT_TRUE(container.IsExtensionRegistered("fc_demo", "geom", "gpkg_rtree_index"));

		EXPECT_FALSE(container.RegisterExtension("g3d_model", "", g3dsqlite::Container::ExtensionName, "read-write", g3dsqlite::Container::ExtensionDefinitionURI));
		EXPECT_FALSE(container.RegisterExtension("g3d_map", "", g3dsqlite::Container::ExtensionName, "read-only", g3dsqlite::Container::ExtensionDefinitionURI));
		EXPECT_FALSE(container.RegisterExtension("", "", g3dsqlite::Container::ExtensionName, "read-write", g3dsqlite::Container::ExtensionDefinitionURI));
	}
}
