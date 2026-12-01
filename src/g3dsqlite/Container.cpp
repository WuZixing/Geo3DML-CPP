#include "Container.h"

#include <filesystem>

namespace g3dsqlite {

	const std::string Container::ExtensionName = "geo3dml_3d";
	const std::string Container::ExtensionVersion = "1.0";
	const std::string Container::ExtensionDefinitionURI = "https://github.com/WuZixing/Geo3DML-CPP";
	const std::string Container::MetadataExtensionDefinitionURI = "http://www.geopackage.org/spec140/#extension_metadata";
	const std::string Container::SchemaExtensionDefinitionURI = "http://www.geopackage.org/spec140/#extension_schema";
	const std::string Container::CRSWKTExtensionDefinitionURI = "http://www.geopackage.org/spec140/#extension_crs_wkt";
	const std::string Container::RTreeExtensionDefinitionURI = "http://www.geopackage.org/spec140/#extension_rtree";
	const std::string Container::RelatedTablesExtensionDefinitionURI = "http://www.geopackage.org/spec140/#extension_related_tables";

	namespace {

		const char* const CoreSchemaSQL = R"SQL(
CREATE TABLE gpkg_spatial_ref_sys (
  srs_name TEXT NOT NULL,
  srs_id INTEGER NOT NULL PRIMARY KEY,
  organization TEXT NOT NULL,
  organization_coordsys_id INTEGER NOT NULL,
  definition TEXT NOT NULL,
  description TEXT,
  definition_12_063 TEXT NOT NULL DEFAULT 'undefined'
);
CREATE TABLE gpkg_contents (
  table_name TEXT NOT NULL PRIMARY KEY,
  data_type TEXT NOT NULL,
  identifier TEXT UNIQUE,
  description TEXT DEFAULT '',
  last_change DATETIME NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
  min_x DOUBLE,
  min_y DOUBLE,
  max_x DOUBLE,
  max_y DOUBLE,
  srs_id INTEGER,
  CONSTRAINT fk_gc_r_srs_id FOREIGN KEY (srs_id) REFERENCES gpkg_spatial_ref_sys(srs_id)
);
CREATE TABLE gpkg_geometry_columns (
  table_name TEXT NOT NULL,
  column_name TEXT NOT NULL,
  geometry_type_name TEXT NOT NULL,
  srs_id INTEGER NOT NULL,
  z TINYINT NOT NULL,
  m TINYINT NOT NULL,
  CONSTRAINT pk_geom_cols PRIMARY KEY (table_name, column_name),
  CONSTRAINT uk_gc_table_name UNIQUE (table_name),
  CONSTRAINT fk_gc_tn FOREIGN KEY (table_name) REFERENCES gpkg_contents(table_name),
  CONSTRAINT fk_gc_srs FOREIGN KEY (srs_id) REFERENCES gpkg_spatial_ref_sys(srs_id)
);
CREATE TABLE gpkg_extensions (
  table_name TEXT,
  column_name TEXT,
  extension_name TEXT NOT NULL,
  definition TEXT NOT NULL,
  scope TEXT NOT NULL,
  CONSTRAINT ge_tce UNIQUE (table_name, column_name, extension_name)
);
)SQL";

		const char* const WGS84WKT1 = "GEOGCS[\"WGS 84\",DATUM[\"WGS_1984\",SPHEROID[\"WGS 84\",6378137,298.257223563,AUTHORITY[\"EPSG\",\"7030\"]],AUTHORITY[\"EPSG\",\"6326\"]],PRIMEM[\"Greenwich\",0,AUTHORITY[\"EPSG\",\"8901\"]],UNIT[\"degree\",0.0174532925199433,AUTHORITY[\"EPSG\",\"9122\"]],AUTHORITY[\"EPSG\",\"4326\"]]";
		const char* const WGS84WKT2 = "GEOGCRS[\"WGS 84\",DATUM[\"World Geodetic System 1984\",ELLIPSOID[\"WGS 84\",6378137,298.257223563,LENGTHUNIT[\"metre\",1]]],PRIMEM[\"Greenwich\",0,ANGLEUNIT[\"degree\",0.0174532925199433]],CS[ellipsoidal,2],AXIS[\"geodetic latitude (Lat)\",north,ORDER[1],ANGLEUNIT[\"degree\",0.0174532925199433]],AXIS[\"geodetic longitude (Lon)\",east,ORDER[2],ANGLEUNIT[\"degree\",0.0174532925199433]],ID[\"EPSG\",4326]]";

		const char* const ExtensionInfoSchemaSQL = R"SQL(
CREATE TABLE g3d_info (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  extension_version TEXT NOT NULL,
  geo3dml_schema_version TEXT,
  writer_name TEXT,
  writer_version TEXT,
  created_utc TEXT
);
)SQL";

	}

	Container::Container() : isOK_(true) {
	}

	Container::~Container() {
		Close();
	}

	bool Container::Create(const std::string& filePath) {
		Close();
		if (std::filesystem::exists(filePath)) {
			SetStatus(false, "目标文件已存在：" + filePath);
			return false;
		}
		if (!connection_.Open(filePath, false)) {
			SetStatus(false, "无法创建数据库文件：" + connection_.Error());
			return false;
		}
		bool success = connection_.Execute("PRAGMA application_id = 1196444487;")
			&& connection_.Execute("PRAGMA user_version = 10400;")
			&& connection_.Execute("PRAGMA encoding = 'UTF-8';");
		if (success) {
			SQLiteTransaction transaction(connection_);
			success = transaction.IsActive()
				&& CreateCoreSchema()
				&& SeedSpatialReferenceSystems()
				&& CreateExtensionInfo()
				&& RegisterBuiltinExtensions()
				&& transaction.Commit();
		}
		if (!success) {
			std::string message = isOK_ ? connection_.Error() : errorMessage_;
			connection_.Close();
			std::filesystem::remove(filePath);
			SetStatus(false, message.empty() ? "创建容器失败" : message);
			return false;
		}
		SetStatus(true);
		return true;
	}

	bool Container::Open(const std::string& filePath, bool readOnly) {
		Close();
		if (!connection_.Open(filePath, readOnly)) {
			SetStatus(false, "无法打开数据库文件：" + connection_.Error());
			return false;
		}
		if (!Validate()) {
			connection_.Close();
			return false;
		}
		SetStatus(true);
		return true;
	}

	bool Container::Validate() {
		if (!connection_.IsOpen()) {
			SetStatus(false, "数据库连接未打开");
			return false;
		}
		int applicationId = 0;
		if (!QueryInt("PRAGMA application_id;", applicationId)) {
			SetStatus(false, "无法读取application_id：" + errorMessage_);
			return false;
		}
		if (applicationId != ApplicationId) {
			SetStatus(false, "application_id不是GeoPackage标识（0x47504B47）");
			return false;
		}
		int userVersion = 0;
		if (!QueryInt("PRAGMA user_version;", userVersion)) {
			SetStatus(false, "无法读取user_version：" + errorMessage_);
			return false;
		}
		if (userVersion != UserVersion) {
			SetStatus(false, "不支持的GeoPackage版本：" + std::to_string(userVersion));
			return false;
		}
		if (!CheckRequiredTables() || !CheckRequiredSpatialReferenceSystems()
			|| !CheckExtensionInfo() || !CheckIntegrity()) {
			return false;
		}
		SetStatus(true);
		return true;
	}

	void Container::Close() {
		connection_.Close();
	}

	bool Container::IsOK() const {
		return isOK_;
	}

	std::string Container::Error() const {
		return errorMessage_;
	}

	SQLiteConnection& Container::Connection() {
		return connection_;
	}

	bool Container::RegisterExtension(const std::string& tableName, const std::string& columnName,
		const std::string& extensionName, const std::string& scope, const std::string& definition) {
		if (tableName.empty() || extensionName.empty() || definition.empty()) {
			SetStatus(false, "扩展登记的表名、扩展名与definition不得为空");
			return false;
		}
		if (scope != "read-write" && scope != "write-only") {
			SetStatus(false, "非法的扩展scope：" + scope);
			return false;
		}
		if (IsExtensionRegistered(tableName, columnName, extensionName)) {
			SetStatus(false, "扩展已登记：" + extensionName + "（" + tableName + "）");
			return false;
		}
		SQLiteStatement statement;
		if (!connection_.Prepare("INSERT INTO gpkg_extensions (table_name, column_name, extension_name, definition, scope) VALUES (?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译扩展登记语句失败：" + connection_.Error());
			return false;
		}
		bool bound = statement.BindText(1, tableName)
			&& (columnName.empty() ? statement.BindNull(2) : statement.BindText(2, columnName))
			&& statement.BindText(3, extensionName)
			&& statement.BindText(4, definition)
			&& statement.BindText(5, scope);
		if (!bound) {
			SetStatus(false, "绑定扩展登记参数失败：" + statement.Error());
			return false;
		}
		if (statement.Step() != StepResult::Done) {
			SetStatus(false, "登记扩展失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool Container::IsExtensionRegistered(const std::string& tableName, const std::string& columnName,
		const std::string& extensionName) {
		std::string sql = "SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = ? AND extension_name = ? AND ";
		sql += columnName.empty() ? "column_name IS NULL;" : "column_name = ?;";
		SQLiteStatement statement;
		if (!connection_.Prepare(sql, statement)) {
			SetStatus(false, "预编译扩展查询语句失败：" + connection_.Error());
			return false;
		}
		bool bound = statement.BindText(1, tableName) && statement.BindText(2, extensionName);
		if (!columnName.empty()) {
			bound = bound && statement.BindText(3, columnName);
		}
		if (!bound || statement.Step() != StepResult::Row) {
			SetStatus(false, "查询扩展登记失败：" + statement.Error());
			return false;
		}
		return statement.ColumnInt(0) > 0;
	}

	bool Container::CreateCoreSchema() {
		if (!connection_.Execute(CoreSchemaSQL)) {
			SetStatus(false, "创建核心表失败：" + connection_.Error());
			return false;
		}
		return true;
	}

	bool Container::SeedSpatialReferenceSystems() {
		std::string sql = R"SQL(
INSERT INTO gpkg_spatial_ref_sys (srs_name, srs_id, organization, organization_coordsys_id, definition, description, definition_12_063)
VALUES ('Undefined cartesian SRS', -1, 'NONE', -1, 'undefined', 'undefined cartesian coordinate reference system', 'undefined');
INSERT INTO gpkg_spatial_ref_sys (srs_name, srs_id, organization, organization_coordsys_id, definition, description, definition_12_063)
VALUES ('Undefined geographic SRS', 0, 'NONE', 0, 'undefined', 'undefined geographic coordinate reference system', 'undefined');
)SQL";
		sql += "INSERT INTO gpkg_spatial_ref_sys (srs_name, srs_id, organization, organization_coordsys_id, definition, description, definition_12_063) VALUES ('WGS 84 geodetic', 4326, 'EPSG', 4326, '";
		sql += WGS84WKT1;
		sql += "', 'longitude/latitude coordinates in decimal degrees on the WGS 84 spheroid', '";
		sql += WGS84WKT2;
		sql += "');";
		if (!connection_.Execute(sql)) {
			SetStatus(false, "预置坐标参照系失败：" + connection_.Error());
			return false;
		}
		return true;
	}

	bool Container::CreateExtensionInfo() {
		if (!connection_.Execute(ExtensionInfoSchemaSQL)) {
			SetStatus(false, "创建g3d_info表失败：" + connection_.Error());
			return false;
		}
		std::string sql = "INSERT INTO g3d_info (extension_version, writer_name, writer_version, created_utc) VALUES ('";
		sql += ExtensionVersion;
		sql += "', 'Geo3DML-CPP', '";
#ifdef G3DSQLITE_WRITER_VERSION
		sql += G3DSQLITE_WRITER_VERSION;
#else
		sql += "unknown";
#endif
		sql += "', strftime('%Y-%m-%dT%H:%M:%fZ','now'));";
		if (!connection_.Execute(sql)) {
			SetStatus(false, "写入g3d_info失败：" + connection_.Error());
			return false;
		}
		return true;
	}

	bool Container::RegisterBuiltinExtensions() {
		return RegisterExtension("g3d_info", "", ExtensionName, "read-write", ExtensionDefinitionURI)
			&& RegisterExtension("gpkg_spatial_ref_sys", "definition_12_063", "gpkg_crs_wkt", "read-write", CRSWKTExtensionDefinitionURI);
	}

	bool Container::CheckRequiredTables() {
		const char* const requiredTables[] = {
			"gpkg_spatial_ref_sys", "gpkg_contents", "gpkg_geometry_columns", "gpkg_extensions", "g3d_info"
		};
		for (const char* tableName : requiredTables) {
			if (!TableExists(tableName)) {
				SetStatus(false, std::string("缺少必备表：") + tableName);
				return false;
			}
		}
		return true;
	}

	bool Container::CheckRequiredSpatialReferenceSystems() {
		int count = 0;
		if (!QueryInt("SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = -1 AND organization = 'NONE' AND organization_coordsys_id = -1 AND definition = 'undefined';", count) || count != 1) {
			SetStatus(false, "缺少或非法的undefined Cartesian坐标参照系行（srs_id=-1）");
			return false;
		}
		if (!QueryInt("SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = 0 AND organization = 'NONE' AND organization_coordsys_id = 0 AND definition = 'undefined';", count) || count != 1) {
			SetStatus(false, "缺少或非法的undefined geographic坐标参照系行（srs_id=0）");
			return false;
		}
		if (!QueryInt("SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = 4326 AND upper(organization) = 'EPSG' AND organization_coordsys_id = 4326;", count) || count != 1) {
			SetStatus(false, "缺少或非法的WGS84坐标参照系行（srs_id=4326）");
			return false;
		}
		return true;
	}

	bool Container::CheckExtensionInfo() {
		int count = 0;
		if (!QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'g3d_info' AND column_name IS NULL AND extension_name = 'geo3dml_3d';", count) || count != 1) {
			SetStatus(false, "gpkg_extensions缺少geo3dml_3d扩展登记");
			return false;
		}
		if (!QueryInt("SELECT COUNT(*) FROM g3d_info;", count) || count != 1) {
			SetStatus(false, "g3d_info须有且仅有一行");
			return false;
		}
		std::string version;
		if (!QueryText("SELECT extension_version FROM g3d_info LIMIT 1;", version)) {
			SetStatus(false, "无法读取扩展版本：" + errorMessage_);
			return false;
		}
		if (version != ExtensionVersion) {
			SetStatus(false, "不支持的geo3dml_3d扩展版本：" + version);
			return false;
		}
		return true;
	}

	bool Container::CheckIntegrity() {
		SQLiteStatement statement;
		if (!connection_.Prepare("PRAGMA foreign_key_check;", statement)) {
			SetStatus(false, "无法执行foreign_key_check：" + connection_.Error());
			return false;
		}
		if (statement.Step() != StepResult::Done) {
			SetStatus(false, "外键完整性校验失败（foreign_key_check）");
			return false;
		}
		std::string integrity;
		if (!QueryText("PRAGMA integrity_check;", integrity)) {
			SetStatus(false, "无法执行integrity_check：" + errorMessage_);
			return false;
		}
		if (integrity != "ok") {
			SetStatus(false, "数据库完整性校验失败：" + integrity);
			return false;
		}
		return true;
	}

	bool Container::TableExists(const std::string& tableName) {
		SQLiteStatement statement;
		if (!connection_.Prepare("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = ?;", statement)) {
			return false;
		}
		if (!statement.BindText(1, tableName) || statement.Step() != StepResult::Row) {
			return false;
		}
		return statement.ColumnInt(0) > 0;
	}

	bool Container::QueryInt(const std::string& sql, int& value) {
		SQLiteStatement statement;
		if (!connection_.Prepare(sql, statement)) {
			errorMessage_ = connection_.Error();
			return false;
		}
		if (statement.Step() != StepResult::Row) {
			errorMessage_ = statement.Error();
			return false;
		}
		value = statement.ColumnInt(0);
		return true;
	}

	bool Container::QueryText(const std::string& sql, std::string& value) {
		SQLiteStatement statement;
		if (!connection_.Prepare(sql, statement)) {
			errorMessage_ = connection_.Error();
			return false;
		}
		if (statement.Step() != StepResult::Row) {
			errorMessage_ = statement.Error();
			return false;
		}
		value = statement.ColumnText(0);
		return true;
	}

	void Container::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
