#include "FeatureTableManager.h"
#include "CoreGeometryCodec.h"

#include <geo3dml/Feature.h>
#include <geo3dml/FieldValue.h>
#include <algorithm>
#include <cctype>

namespace g3dsqlite {

	namespace {

		const char* const FieldSemanticsSchemaSQL = R"SQL(
CREATE TABLE IF NOT EXISTS gpkg_data_columns (
  table_name TEXT NOT NULL,
  column_name TEXT NOT NULL,
  name TEXT,
  title TEXT,
  description TEXT,
  mime_type TEXT,
  constraint_name TEXT,
  CONSTRAINT pk_gdc PRIMARY KEY (table_name, column_name),
  CONSTRAINT fk_gdc_tn FOREIGN KEY (table_name) REFERENCES gpkg_contents(table_name)
);
CREATE TABLE IF NOT EXISTS gpkg_data_column_constraints (
  constraint_name TEXT NOT NULL,
  constraint_type TEXT NOT NULL,
  value TEXT,
  min NUMERIC,
  minIsInclusive BOOLEAN,
  max NUMERIC,
  maxIsInclusive BOOLEAN,
  description TEXT,
  CONSTRAINT gdcc_ntv UNIQUE (constraint_name, constraint_type, value)
);
CREATE TABLE IF NOT EXISTS g3d_field_meta (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  table_name TEXT NOT NULL,
  column_name TEXT NOT NULL,
  field_name TEXT NOT NULL,
  value_type TEXT NOT NULL
    CHECK (value_type IN ('Text','Integer','Double','Boolean','Category','Object')),
  label TEXT,
  uom TEXT,
  definition TEXT,
  description TEXT,
  no_data_value TEXT,
  UNIQUE(table_name, column_name)
);
)SQL";

		std::string QuoteIdentifier(const std::string& identifier) {
			std::string quoted = "\"";
			for (char c : identifier) {
				if (c == '"') {
					quoted += "\"\"";
				} else {
					quoted += c;
				}
			}
			quoted += "\"";
			return quoted;
		}

		std::string ToLowerASCII(const std::string& text) {
			std::string lowered = text;
			std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
				return static_cast<char>((c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c);
			});
			return lowered;
		}

		bool BindTextOrNull(SQLiteStatement& statement, int index, const std::string& value) {
			return value.empty() ? statement.BindNull(index) : statement.BindText(index, value);
		}

		std::string ColumnTextOrEmpty(const SQLiteStatement& statement, int index) {
			return statement.IsColumnNull(index) ? std::string() : statement.ColumnText(index);
		}

		bool FieldValueToSQL(const geo3dml::FieldValue& value, SQLiteStatement& statement, int index, std::string& error) {
			if (value.IsBool()) {
				return statement.BindInt(index, value.GetBool() ? 1 : 0);
			}
			if (value.IsInt()) {
				return statement.BindInt(index, value.GetInt());
			}
			if (value.IsDouble()) {
				return statement.BindDouble(index, value.GetDouble());
			}
			if (value.IsString()) {
				return statement.BindText(index, value.GetString());
			}
			error = "字段" + value.FieldName() + "的值类型无法序列化";
			return false;
		}

	}

	FeatureTableManager::FeatureTableManager(Container& container) : container_(container) {
	}

	bool FeatureTableManager::EnsureSchema() {
		SetStatus(true);
		if (!container_.Connection().Execute(FieldSemanticsSchemaSQL)) {
			SetStatus(false, "创建字段语义表失败：" + container_.Connection().Error());
			return false;
		}
		const char* schemaTables[] = { "gpkg_data_columns", "gpkg_data_column_constraints" };
		for (const char* tableName : schemaTables) {
			if (!container_.IsExtensionRegistered(tableName, "", "gpkg_schema")) {
				if (!container_.RegisterExtension(tableName, "", "gpkg_schema", "read-write", Container::SchemaExtensionDefinitionURI)) {
					SetStatus(false, "登记gpkg_schema扩展失败：" + container_.Error());
					return false;
				}
			}
		}
		if (!container_.IsExtensionRegistered("g3d_field_meta", "", Container::ExtensionName)) {
			if (!container_.RegisterExtension("g3d_field_meta", "", Container::ExtensionName, "read-write", Container::ExtensionDefinitionURI)) {
				SetStatus(false, "登记g3d_field_meta扩展失败：" + container_.Error());
				return false;
			}
		}
		return true;
	}

	std::string FeatureTableManager::SanitizeFeatureClassTableName(const std::string& featureClassName, std::int64_t featureClassRowId) {
		std::string sanitized;
		for (unsigned char c : featureClassName) {
			if (std::isalnum(c) || c == '_') {
				sanitized.push_back(static_cast<char>(c));
			} else {
				sanitized.push_back('_');
			}
		}
		if (!sanitized.empty() && std::isdigit(static_cast<unsigned char>(sanitized[0]))) {
			sanitized = "t" + sanitized;
		}
		std::string suffix = "_" + std::to_string(featureClassRowId);
		const size_t maxLength = 64;
		size_t reserved = 3 + suffix.size();
		if (reserved < maxLength && sanitized.size() > maxLength - reserved) {
			sanitized.resize(maxLength - reserved);
		}
		std::string tableName = "fc_" + sanitized + suffix;
		if (tableName.size() > maxLength) {
			tableName.resize(maxLength);
		}
		return tableName;
	}

	std::string FeatureTableManager::FieldColumnName(const std::string& fieldName) {
		return "f_" + fieldName;
	}

	std::string FeatureTableManager::DetermineGeometryTypeName(const geo3dml::FeatureClass& featureClass) {
		std::string typeName;
		int featureCount = featureClass.GetFeatureCount();
		for (int i = 0; i < featureCount; ++i) {
			const geo3dml::Geometry* geometry = featureClass.GetFeatureAt(i)->GetGeometry();
			if (geometry == nullptr) {
				continue;
			}
			if (!CoreGeometryCodec::IsCoreGeometry(geometry)) {
				return "GEOMETRY";
			}
			std::string currentType = CoreGeometryCodec::GeometryTypeName(geometry);
			if (typeName.empty()) {
				typeName = currentType;
			} else if (typeName != currentType) {
				return "GEOMETRY";
			}
		}
		return typeName.empty() ? "GEOMETRY" : typeName;
	}

	bool FeatureTableManager::CreateFeatureTable(const geo3dml::FeatureClass& featureClass, const std::string& tableName, int srsId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		if (tableName.empty()) {
			SetStatus(false, "物理要素表名为空");
			return false;
		}
		if (featureClass.GetID().empty()) {
			SetStatus(false, "要素类缺少ID，无法登记gpkg_contents.identifier");
			return false;
		}
		int fieldCount = featureClass.GetFieldCount();
		std::vector<std::string> columnNames;
		std::vector<std::string> columnTypes;
		for (int i = 0; i < fieldCount; ++i) {
			const geo3dml::Field& field = featureClass.GetFieldAt(i);
			std::string columnType;
			switch (field.DataType()) {
			case geo3dml::Field::Text:
			case geo3dml::Field::Category:
			case geo3dml::Field::Object:
				columnType = "TEXT";
				break;
			case geo3dml::Field::Integer:
			case geo3dml::Field::Boolean:
				columnType = "INTEGER";
				break;
			case geo3dml::Field::Double:
				columnType = "REAL";
				break;
			default:
				SetStatus(false, "字段" + field.Name() + "的类型Unknown无法映射为SQLite列类型");
				return false;
			}
			std::string columnName = FieldColumnName(field.Name());
			std::string lowered = ToLowerASCII(columnName);
			if (std::find(columnNames.begin(), columnNames.end(), lowered) != columnNames.end()) {
				SetStatus(false, "字段名在SQLite标识符比较下重名（ASCII不区分大小写）：" + field.Name());
				return false;
			}
			columnNames.push_back(lowered);
			columnTypes.push_back(columnType);
		}
		std::string ddl = "CREATE TABLE " + QuoteIdentifier(tableName) + " (\n"
			"fid INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,\n"
			"g3d_id TEXT NOT NULL UNIQUE,\n"
			"g3d_name TEXT,\n"
			"geom BLOB";
		for (int i = 0; i < fieldCount; ++i) {
			ddl += ",\n" + QuoteIdentifier(FieldColumnName(featureClass.GetFieldAt(i).Name())) + " " + columnTypes[i];
		}
		ddl += "\n);";
		if (!container_.Connection().Execute(ddl)) {
			SetStatus(false, "创建要素表" + tableName + "失败：" + container_.Connection().Error());
			return false;
		}
		geo3dml::Box3D bounds = featureClass.GetMinimumBoundingRectangle();
		SQLiteStatement contentsStatement;
		if (!container_.Connection().Prepare("INSERT INTO gpkg_contents (table_name, data_type, identifier, description, min_x, min_y, max_x, max_y, srs_id) VALUES (?, 'features', ?, ?, ?, ?, ?, ?, ?);", contentsStatement)) {
			SetStatus(false, "预编译gpkg_contents插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = contentsStatement.BindText(1, tableName)
			&& contentsStatement.BindText(2, featureClass.GetID())
			&& BindTextOrNull(contentsStatement, 3, featureClass.GetName());
		if (bounds.IsEmpty()) {
			bound = bound && contentsStatement.BindNull(4) && contentsStatement.BindNull(5)
				&& contentsStatement.BindNull(6) && contentsStatement.BindNull(7);
		} else {
			bound = bound && contentsStatement.BindDouble(4, bounds.min.x) && contentsStatement.BindDouble(5, bounds.min.y)
				&& contentsStatement.BindDouble(6, bounds.max.x) && contentsStatement.BindDouble(7, bounds.max.y);
		}
		bound = bound && contentsStatement.BindInt(8, srsId);
		if (!bound || contentsStatement.Step() != StepResult::Done) {
			SetStatus(false, "登记gpkg_contents失败：" + contentsStatement.Error());
			return false;
		}
		SQLiteStatement geometryStatement;
		if (!container_.Connection().Prepare("INSERT INTO gpkg_geometry_columns (table_name, column_name, geometry_type_name, srs_id, z, m) VALUES (?, 'geom', ?, ?, 2, 0);", geometryStatement)) {
			SetStatus(false, "预编译gpkg_geometry_columns插入语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!geometryStatement.BindText(1, tableName)
			|| !geometryStatement.BindText(2, DetermineGeometryTypeName(featureClass))
			|| !geometryStatement.BindInt(3, srsId)
			|| geometryStatement.Step() != StepResult::Done) {
			SetStatus(false, "登记gpkg_geometry_columns失败：" + geometryStatement.Error());
			return false;
		}
		for (int i = 0; i < fieldCount; ++i) {
			if (!RegisterFieldSemantics(tableName, featureClass.GetFieldAt(i), FieldColumnName(featureClass.GetFieldAt(i).Name()))) {
				return false;
			}
		}
		return true;
	}

	bool FeatureTableManager::RegisterFieldSemantics(const std::string& tableName, const geo3dml::Field& field, const std::string& columnName) {
		SQLiteStatement dataColumnStatement;
		if (!container_.Connection().Prepare("INSERT INTO gpkg_data_columns (table_name, column_name, name, title, description, mime_type, constraint_name) VALUES (?, ?, ?, ?, ?, NULL, NULL);", dataColumnStatement)) {
			SetStatus(false, "预编译gpkg_data_columns插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = dataColumnStatement.BindText(1, tableName)
			&& dataColumnStatement.BindText(2, columnName)
			&& dataColumnStatement.BindText(3, field.Name())
			&& BindTextOrNull(dataColumnStatement, 4, field.Label())
			&& BindTextOrNull(dataColumnStatement, 5, field.Description());
		if (!bound || dataColumnStatement.Step() != StepResult::Done) {
			SetStatus(false, "登记gpkg_data_columns失败：" + dataColumnStatement.Error());
			return false;
		}
		SQLiteStatement fieldMetaStatement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_field_meta (table_name, column_name, field_name, value_type, label, uom, definition, description, no_data_value) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);", fieldMetaStatement)) {
			SetStatus(false, "预编译g3d_field_meta插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bound = fieldMetaStatement.BindText(1, tableName)
			&& fieldMetaStatement.BindText(2, columnName)
			&& fieldMetaStatement.BindText(3, field.Name())
			&& fieldMetaStatement.BindText(4, geo3dml::Field::ValueTypeToName(field.DataType()))
			&& BindTextOrNull(fieldMetaStatement, 5, field.Label())
			&& BindTextOrNull(fieldMetaStatement, 6, field.Uom())
			&& BindTextOrNull(fieldMetaStatement, 7, field.Definition())
			&& BindTextOrNull(fieldMetaStatement, 8, field.Description())
			&& BindTextOrNull(fieldMetaStatement, 9, field.NoDataValue());
		if (!bound || fieldMetaStatement.Step() != StepResult::Done) {
			SetStatus(false, "登记g3d_field_meta失败：" + fieldMetaStatement.Error());
			return false;
		}
		return true;
	}

	bool FeatureTableManager::CheckFeatureIdUnique(const std::string& featureId) {
		SQLiteStatement tablesStatement;
		if (!container_.Connection().Prepare("SELECT table_name FROM gpkg_contents WHERE data_type = 'features';", tablesStatement)) {
			SetStatus(false, "预编译要素表清单查询失败：" + container_.Connection().Error());
			return false;
		}
		std::vector<std::string> tableNames;
		StepResult step = tablesStatement.Step();
		while (step == StepResult::Row) {
			tableNames.push_back(tablesStatement.ColumnText(0));
			step = tablesStatement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询要素表清单失败：" + tablesStatement.Error());
			return false;
		}
		for (const std::string& tableName : tableNames) {
			SQLiteStatement statement;
			if (!container_.Connection().Prepare("SELECT COUNT(*) FROM " + QuoteIdentifier(tableName) + " WHERE g3d_id = ?;", statement)) {
				SetStatus(false, "预编译要素ID唯一性查询失败：" + container_.Connection().Error());
				return false;
			}
			if (!statement.BindText(1, featureId) || statement.Step() != StepResult::Row) {
				SetStatus(false, "查询要素ID唯一性失败：" + statement.Error());
				return false;
			}
			if (statement.ColumnInt(0) > 0) {
				SetStatus(false, "要素ID跨要素表冲突：" + featureId + "（已存在于" + tableName + "）");
				return false;
			}
		}
		return true;
	}

	bool FeatureTableManager::InsertFeature(const std::string& tableName, const geo3dml::FeatureClass& featureClass,
		const geo3dml::Feature& feature, const void* geometryBlob, int geometryBlobSize, std::int64_t& fid) {
		SetStatus(true);
		if (feature.GetID().empty()) {
			SetStatus(false, "要素缺少ID");
			return false;
		}
		if (!CheckFeatureIdUnique(feature.GetID())) {
			return false;
		}
		int fieldCount = featureClass.GetFieldCount();
		std::vector<std::string> declaredNames;
		std::string sql = "INSERT INTO " + QuoteIdentifier(tableName) + " (g3d_id, g3d_name, geom";
		for (int i = 0; i < fieldCount; ++i) {
			std::string fieldName = featureClass.GetFieldAt(i).Name();
			declaredNames.push_back(fieldName);
			sql += ", " + QuoteIdentifier(FieldColumnName(fieldName));
		}
		sql += ") VALUES (?, ?, ?";
		for (int i = 0; i < fieldCount; ++i) {
			sql += ", ?";
		}
		sql += ");";
		SQLiteStatement statement;
		if (!container_.Connection().Prepare(sql, statement)) {
			SetStatus(false, "预编译要素插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, feature.GetID())
			&& BindTextOrNull(statement, 2, feature.GetName())
			&& (geometryBlob != nullptr && geometryBlobSize > 0 ? statement.BindBlob(3, geometryBlob, geometryBlobSize) : statement.BindNull(3));
		for (int i = 0; i < fieldCount && bound; ++i) {
			const geo3dml::FieldValue* value = feature.GetField(declaredNames[i]);
			if (value == nullptr) {
				bound = statement.BindNull(4 + i);
			} else {
				std::string error;
				bound = FieldValueToSQL(*value, statement, 4 + i, error);
				if (!bound) {
					SetStatus(false, error.empty() ? statement.Error() : error);
					return false;
				}
			}
		}
		if (!bound) {
			SetStatus(false, "绑定要素插入参数失败：" + statement.Error());
			return false;
		}
		std::vector<std::string> valueNames = feature.GetFieldNames();
		for (const std::string& valueName : valueNames) {
			if (std::find(declaredNames.begin(), declaredNames.end(), valueName) == declaredNames.end()) {
				SetStatus(false, "要素字段未在要素类Schema中定义：" + valueName);
				return false;
			}
		}
		if (statement.Step() != StepResult::Done) {
			SetStatus(false, "写入要素失败：" + statement.Error());
			return false;
		}
		fid = container_.Connection().LastInsertRowId();
		return true;
	}

	bool FeatureTableManager::UpdateBounds(const std::string& tableName, const geo3dml::Box3D& bounds) {
		SetStatus(true);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("UPDATE gpkg_contents SET min_x = ?, min_y = ?, max_x = ?, max_y = ?, last_change = strftime('%Y-%m-%dT%H:%M:%fZ','now') WHERE table_name = ?;", statement)) {
			SetStatus(false, "预编译包络更新语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound;
		if (bounds.IsEmpty()) {
			bound = statement.BindNull(1) && statement.BindNull(2) && statement.BindNull(3) && statement.BindNull(4);
		} else {
			bound = statement.BindDouble(1, bounds.min.x) && statement.BindDouble(2, bounds.min.y)
				&& statement.BindDouble(3, bounds.max.x) && statement.BindDouble(4, bounds.max.y);
		}
		if (!bound || !statement.BindText(5, tableName) || statement.Step() != StepResult::Done) {
			SetStatus(false, "更新gpkg_contents包络失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool FeatureTableManager::ReadFieldDefinitions(const std::string& tableName, std::vector<geo3dml::Field>& fields) {
		SetStatus(true);
		fields.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT field_name, value_type, label, uom, definition, description, no_data_value FROM g3d_field_meta WHERE table_name = ? ORDER BY id;", statement)) {
			SetStatus(false, "预编译字段定义查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, tableName)) {
			SetStatus(false, "绑定字段定义查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			geo3dml::Field field;
			field.Name(statement.ColumnText(0));
			field.DataType(geo3dml::Field::NameToValueType(statement.ColumnText(1)));
			field.Label(ColumnTextOrEmpty(statement, 2));
			field.Uom(ColumnTextOrEmpty(statement, 3));
			field.Definition(ColumnTextOrEmpty(statement, 4));
			field.Description(ColumnTextOrEmpty(statement, 5));
			field.NoDataValue(ColumnTextOrEmpty(statement, 6));
			fields.push_back(field);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "读取字段定义失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool FeatureTableManager::IsOK() const {
		return isOK_;
	}

	std::string FeatureTableManager::Error() const {
		return errorMessage_;
	}

	void FeatureTableManager::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
