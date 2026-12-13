#include "HierarchyStore.h"
#include "MetadataStore.h"

#include <geo3dml/FeatureClass.h>

namespace g3dsqlite {

	namespace {

		const char* const HierarchySchemaSQL = R"SQL(
CREATE TABLE IF NOT EXISTS g3d_project (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  project_name TEXT,
  project_code TEXT,
  start_date TEXT,
  complete_date TEXT,
  contractor TEXT,
  description TEXT,
  responsible_individual TEXT,
  responsible_organisation TEXT,
  contact_phone TEXT,
  contact_address TEXT,
  contact_email TEXT
);
CREATE TABLE IF NOT EXISTS g3d_model (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  project_g3d_id TEXT REFERENCES g3d_project(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  model_type TEXT NOT NULL DEFAULT 'Other'
    CHECK (model_type IN ('Other','Drill','Section','3DModel','Isogram')),
  version TEXT,
  tool_name TEXT,
  tool_version TEXT,
  topic_category TEXT,
  date_stamp TEXT,
  date_stamp_is_datetime INTEGER NOT NULL DEFAULT 0,
  crs_id TEXT,
  srs_id INTEGER REFERENCES gpkg_spatial_ref_sys(srs_id),
  description TEXT,
  responsible_individual TEXT,
  responsible_organisation TEXT,
  contact_phone TEXT,
  contact_address TEXT,
  contact_email TEXT
);
CREATE TABLE IF NOT EXISTS g3d_feature_class (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  model_g3d_id TEXT NOT NULL REFERENCES g3d_model(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  table_name TEXT NOT NULL UNIQUE,
  min_x DOUBLE, min_y DOUBLE, min_z DOUBLE,
  max_x DOUBLE, max_y DOUBLE, max_z DOUBLE
);
CREATE TABLE IF NOT EXISTS g3d_map (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  project_g3d_id TEXT REFERENCES g3d_project(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  description TEXT
);
CREATE TABLE IF NOT EXISTS g3d_layer (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  map_g3d_id TEXT NOT NULL REFERENCES g3d_map(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  feature_class_g3d_id TEXT REFERENCES g3d_feature_class(g3d_id)
);
CREATE TABLE IF NOT EXISTS g3d_feature_relation (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  model_g3d_id TEXT NOT NULL REFERENCES g3d_model(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  relation_type TEXT NOT NULL CHECK (relation_type IN
    ('GeoFeatureRelation','GeologicalHistory','ContactRelation','IntrusiveRelation',
     'GeologicalStructure','AggregationRelation','BoundaryRelation')),
  name TEXT,
  source_feature_g3d_id TEXT NOT NULL,
  source_role TEXT,
  target_role TEXT
);
CREATE TABLE IF NOT EXISTS g3d_relation_target (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  relation_id INTEGER NOT NULL REFERENCES g3d_feature_relation(id) ON DELETE CASCADE,
  ordinal INTEGER NOT NULL,
  target_feature_g3d_id TEXT NOT NULL,
  UNIQUE(relation_id, ordinal)
);
)SQL";

		bool BindTextOrNull(SQLiteStatement& statement, int index, const std::string& value) {
			return value.empty() ? statement.BindNull(index) : statement.BindText(index, value);
		}

		std::string ColumnTextOrEmpty(const SQLiteStatement& statement, int index) {
			return statement.IsColumnNull(index) ? std::string() : statement.ColumnText(index);
		}

		bool BindBounds(SQLiteStatement& statement, int startIndex, const geo3dml::Box3D& bounds) {
			if (bounds.IsEmpty()) {
				return statement.BindNull(startIndex) && statement.BindNull(startIndex + 1) && statement.BindNull(startIndex + 2)
					&& statement.BindNull(startIndex + 3) && statement.BindNull(startIndex + 4) && statement.BindNull(startIndex + 5);
			}
			return statement.BindDouble(startIndex, bounds.min.x) && statement.BindDouble(startIndex + 1, bounds.min.y) && statement.BindDouble(startIndex + 2, bounds.min.z)
				&& statement.BindDouble(startIndex + 3, bounds.max.x) && statement.BindDouble(startIndex + 4, bounds.max.y) && statement.BindDouble(startIndex + 5, bounds.max.z);
		}

		geo3dml::Box3D ReadBounds(const SQLiteStatement& statement, int startIndex) {
			if (statement.IsColumnNull(startIndex) || statement.IsColumnNull(startIndex + 3)) {
				return geo3dml::Box3D();
			}
			return geo3dml::Box3D(
				geo3dml::Point3D(statement.ColumnDouble(startIndex), statement.ColumnDouble(startIndex + 1), statement.ColumnDouble(startIndex + 2)),
				geo3dml::Point3D(statement.ColumnDouble(startIndex + 3), statement.ColumnDouble(startIndex + 4), statement.ColumnDouble(startIndex + 5)));
		}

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

	}

	HierarchyStore::HierarchyStore(Container& container) : container_(container) {
	}

	bool HierarchyStore::EnsureSchema() {
		SetStatus(true);
		if (!container_.Connection().Execute(HierarchySchemaSQL)) {
			SetStatus(false, "创建层级与关系表失败：" + container_.Connection().Error());
			return false;
		}
		const char* hierarchyTables[] = {
			"g3d_project", "g3d_model", "g3d_feature_class", "g3d_map", "g3d_layer", "g3d_feature_relation", "g3d_relation_target"
		};
		for (const char* tableName : hierarchyTables) {
			if (!container_.IsExtensionRegistered(tableName, "", Container::ExtensionName)) {
				if (!container_.RegisterExtension(tableName, "", Container::ExtensionName, "read-write", Container::ExtensionDefinitionURI)) {
					SetStatus(false, "登记层级表扩展失败：" + container_.Error());
					return false;
				}
			}
		}
		if (!container_.Connection().Execute("INSERT OR IGNORE INTO gpkg_contents (table_name, data_type, identifier, description) VALUES ('g3d_model', 'attributes', 'g3d_model', 'Geo3DML模型');")) {
			SetStatus(false, "登记g3d_model到gpkg_contents失败：" + container_.Connection().Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::WriteProject(const geo3dml::Project& project, g3dxml::SchemaVersion schemaVersion,
		std::int64_t& projectRowId, std::int64_t& projectMetadataId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		SQLiteStatement countStatement;
		if (!container_.Connection().Prepare("SELECT COUNT(*) FROM g3d_project;", countStatement) || countStatement.Step() != StepResult::Row) {
			SetStatus(false, "查询工程行数失败：" + container_.Connection().Error());
			return false;
		}
		if (countStatement.ColumnInt(0) > 0) {
			SetStatus(false, "一个GeoPackage至多一个工程");
			return false;
		}
		ProjectMetadataColumns columns = ExtractProjectMetadataColumns(project.GetMetadata());
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_project (g3d_id, name, project_name, project_code, start_date, complete_date, contractor, description, responsible_individual, responsible_organisation, contact_phone, contact_address, contact_email) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_project插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, project.GetID())
			&& BindTextOrNull(statement, 2, project.GetName())
			&& BindTextOrNull(statement, 3, columns.projectName)
			&& BindTextOrNull(statement, 4, columns.projectCode)
			&& BindTextOrNull(statement, 5, columns.startDate)
			&& BindTextOrNull(statement, 6, columns.completeDate)
			&& BindTextOrNull(statement, 7, columns.contractor)
			&& BindTextOrNull(statement, 8, columns.description)
			&& BindTextOrNull(statement, 9, columns.responsibleIndividual)
			&& BindTextOrNull(statement, 10, columns.responsibleOrganisation)
			&& BindTextOrNull(statement, 11, columns.contactPhone)
			&& BindTextOrNull(statement, 12, columns.contactAddress)
			&& BindTextOrNull(statement, 13, columns.contactEmail);
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入g3d_project失败：" + statement.Error());
			return false;
		}
		projectRowId = container_.Connection().LastInsertRowId();
		MetadataStore metadataStore(container_);
		if (!metadataStore.WriteProjectMetadata(project.GetMetadata(), schemaVersion, projectMetadataId)) {
			SetStatus(false, "写入工程元数据失败：" + metadataStore.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::WriteModel(const geo3dml::Model& model, const std::string& projectG3dId, int ordinal, int srsId,
		g3dxml::SchemaVersion schemaVersion, std::int64_t parentMetadataId, std::int64_t& modelRowId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		ModelMetadataColumns columns = ExtractModelMetadataColumns(model.GetMetadata());
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_model (g3d_id, project_g3d_id, ordinal, name, model_type, version, tool_name, tool_version, topic_category, date_stamp, date_stamp_is_datetime, crs_id, srs_id, description, responsible_individual, responsible_organisation, contact_phone, contact_address, contact_email) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_model插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, model.GetID())
			&& BindTextOrNull(statement, 2, projectG3dId)
			&& statement.BindInt(3, ordinal)
			&& BindTextOrNull(statement, 4, model.GetName())
			&& statement.BindText(5, geo3dml::Model::ModelTypeToName(model.GetType()))
			&& BindTextOrNull(statement, 6, columns.version)
			&& BindTextOrNull(statement, 7, columns.toolName)
			&& BindTextOrNull(statement, 8, columns.toolVersion)
			&& BindTextOrNull(statement, 9, columns.topicCategory)
			&& BindTextOrNull(statement, 10, columns.dateStamp)
			&& statement.BindInt(11, columns.dateStampIsDateTime)
			&& BindTextOrNull(statement, 12, columns.crsId)
			&& statement.BindInt(13, srsId)
			&& BindTextOrNull(statement, 14, columns.description)
			&& BindTextOrNull(statement, 15, columns.responsibleIndividual)
			&& BindTextOrNull(statement, 16, columns.responsibleOrganisation)
			&& BindTextOrNull(statement, 17, columns.contactPhone)
			&& BindTextOrNull(statement, 18, columns.contactAddress)
			&& BindTextOrNull(statement, 19, columns.contactEmail);
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入g3d_model失败：" + statement.Error());
			return false;
		}
		modelRowId = container_.Connection().LastInsertRowId();
		MetadataStore metadataStore(container_);
		std::int64_t modelMetadataId = 0;
		if (!metadataStore.WriteModelMetadata(model.GetMetadata(), schemaVersion, modelRowId, parentMetadataId, modelMetadataId)) {
			SetStatus(false, "写入模型元数据失败：" + metadataStore.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::RegisterFeatureClass(const geo3dml::FeatureClass& featureClass, const std::string& modelG3dId,
		int ordinal, std::int64_t& featureClassRowId) {
		SetStatus(true);
		if (featureClass.GetID().empty()) {
			SetStatus(false, "要素类缺少ID");
			return false;
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_feature_class (g3d_id, model_g3d_id, ordinal, name, table_name, min_x, min_y, min_z, max_x, max_y, max_z) VALUES (?, ?, ?, ?, '', ?, ?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_feature_class插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, featureClass.GetID())
			&& statement.BindText(2, modelG3dId)
			&& statement.BindInt(3, ordinal)
			&& BindTextOrNull(statement, 4, featureClass.GetName())
			&& BindBounds(statement, 5, featureClass.GetMinimumBoundingRectangle());
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "登记要素类失败：" + statement.Error());
			return false;
		}
		featureClassRowId = container_.Connection().LastInsertRowId();
		return true;
	}

	bool HierarchyStore::SetFeatureClassTableName(std::int64_t featureClassRowId, const std::string& tableName) {
		SetStatus(true);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("UPDATE g3d_feature_class SET table_name = ? WHERE id = ?;", statement)) {
			SetStatus(false, "预编译要素类表名更新语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, tableName) || !statement.BindInt64(2, featureClassRowId) || statement.Step() != StepResult::Done) {
			SetStatus(false, "更新要素类表名失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::UpdateFeatureClassBounds(const std::string& featureClassG3dId, const geo3dml::Box3D& bounds) {
		SetStatus(true);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("UPDATE g3d_feature_class SET min_x = ?, min_y = ?, min_z = ?, max_x = ?, max_y = ?, max_z = ? WHERE g3d_id = ?;", statement)) {
			SetStatus(false, "预编译要素类包络更新语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!BindBounds(statement, 1, bounds) || !statement.BindText(7, featureClassG3dId) || statement.Step() != StepResult::Done) {
			SetStatus(false, "更新要素类包络失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::WriteMap(const geo3dml::Map& map, const std::string& projectG3dId, int ordinal, std::int64_t& mapRowId) {
		SetStatus(true);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_map (g3d_id, project_g3d_id, ordinal, name, description) VALUES (?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_map插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, map.GetID())
			&& BindTextOrNull(statement, 2, projectG3dId)
			&& statement.BindInt(3, ordinal)
			&& BindTextOrNull(statement, 4, map.GetName())
			&& BindTextOrNull(statement, 5, map.GetDescription());
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入g3d_map失败：" + statement.Error());
			return false;
		}
		mapRowId = container_.Connection().LastInsertRowId();
		return true;
	}

	bool HierarchyStore::WriteLayer(const geo3dml::Layer& layer, const std::string& mapG3dId, int ordinal, std::int64_t& layerRowId) {
		SetStatus(true);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_layer (g3d_id, map_g3d_id, ordinal, name, feature_class_g3d_id) VALUES (?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_layer插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, layer.GetID())
			&& statement.BindText(2, mapG3dId)
			&& statement.BindInt(3, ordinal)
			&& BindTextOrNull(statement, 4, layer.GetName())
			&& BindTextOrNull(statement, 5, layer.GetBindingFeatureClassID());
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入g3d_layer失败：" + statement.Error());
			return false;
		}
		layerRowId = container_.Connection().LastInsertRowId();
		return true;
	}

	bool HierarchyStore::FeatureIdExists(const std::string& featureId) {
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
				SetStatus(false, "预编译要素存在性查询失败：" + container_.Connection().Error());
				return false;
			}
			if (!statement.BindText(1, featureId) || statement.Step() != StepResult::Row) {
				SetStatus(false, "查询要素存在性失败：" + statement.Error());
				return false;
			}
			if (statement.ColumnInt(0) > 0) {
				return true;
			}
		}
		return false;
	}

	bool HierarchyStore::WriteFeatureRelation(const geo3dml::FeatureRelation& relation, const std::string& modelG3dId,
		int ordinal, std::int64_t& relationRowId) {
		SetStatus(true);
		if (!FeatureIdExists(relation.GetSourceFeatureId())) {
			SetStatus(false, "要素关系的源要素不存在：" + relation.GetSourceFeatureId());
			return false;
		}
		int targetCount = relation.GetTargetFeatureCount();
		for (int i = 0; i < targetCount; ++i) {
			if (!FeatureIdExists(relation.GetTargetFeatureId(i))) {
				SetStatus(false, "要素关系的目标要素不存在：" + relation.GetTargetFeatureId(i));
				return false;
			}
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_feature_relation (g3d_id, model_g3d_id, ordinal, relation_type, name, source_feature_g3d_id, source_role, target_role) VALUES (?, ?, ?, ?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_feature_relation插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, relation.GetID())
			&& statement.BindText(2, modelG3dId)
			&& statement.BindInt(3, ordinal)
			&& statement.BindText(4, geo3dml::FeatureRelation::FeatureRelationTypeToName(relation.GetRelationType()))
			&& BindTextOrNull(statement, 5, relation.GetName())
			&& statement.BindText(6, relation.GetSourceFeatureId())
			&& BindTextOrNull(statement, 7, relation.GetSourceRole())
			&& BindTextOrNull(statement, 8, relation.GetTargetRole());
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入要素关系失败：" + statement.Error());
			return false;
		}
		relationRowId = container_.Connection().LastInsertRowId();
		SQLiteStatement targetStatement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_relation_target (relation_id, ordinal, target_feature_g3d_id) VALUES (?, ?, ?);", targetStatement)) {
			SetStatus(false, "预编译关系目标插入语句失败：" + container_.Connection().Error());
			return false;
		}
		for (int i = 0; i < targetCount; ++i) {
			if (!targetStatement.Reset() || !targetStatement.BindInt64(1, relationRowId) || !targetStatement.BindInt(2, i)
				|| !targetStatement.BindText(3, relation.GetTargetFeatureId(i)) || targetStatement.Step() != StepResult::Done) {
				SetStatus(false, "写入关系目标失败：" + targetStatement.Error());
				return false;
			}
		}
		return true;
	}

	bool HierarchyStore::ReadProject(ProjectRecord& record) {
		SetStatus(true);
		record = ProjectRecord();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, name FROM g3d_project LIMIT 1;", statement)) {
			SetStatus(false, "预编译工程查询失败：" + container_.Connection().Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step == StepResult::Done) {
			return true;
		}
		if (step != StepResult::Row) {
			SetStatus(false, "查询工程失败：" + statement.Error());
			return false;
		}
		record.rowId = statement.ColumnInt64(0);
		record.g3dId = statement.ColumnText(1);
		record.name = ColumnTextOrEmpty(statement, 2);
		return true;
	}

	bool HierarchyStore::ListModels(std::vector<ModelRecord>& records) {
		SetStatus(true);
		records.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, project_g3d_id, ordinal, name, model_type, crs_id, srs_id FROM g3d_model ORDER BY ordinal;", statement)) {
			SetStatus(false, "预编译模型清单查询失败：" + container_.Connection().Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			ModelRecord record;
			record.rowId = statement.ColumnInt64(0);
			record.g3dId = statement.ColumnText(1);
			record.projectG3dId = ColumnTextOrEmpty(statement, 2);
			record.ordinal = statement.ColumnInt(3);
			record.name = ColumnTextOrEmpty(statement, 4);
			record.modelType = statement.ColumnText(5);
			record.crsId = ColumnTextOrEmpty(statement, 6);
			record.srsId = statement.IsColumnNull(7) ? 0 : statement.ColumnInt(7);
			records.push_back(record);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询模型清单失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::ListFeatureClasses(const std::string& modelG3dId, std::vector<FeatureClassRecord>& records) {
		SetStatus(true);
		records.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, model_g3d_id, ordinal, name, table_name, min_x, min_y, min_z, max_x, max_y, max_z FROM g3d_feature_class WHERE model_g3d_id = ? ORDER BY ordinal;", statement)) {
			SetStatus(false, "预编译要素类清单查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, modelG3dId)) {
			SetStatus(false, "绑定要素类清单查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			FeatureClassRecord record;
			record.rowId = statement.ColumnInt64(0);
			record.g3dId = statement.ColumnText(1);
			record.modelG3dId = statement.ColumnText(2);
			record.ordinal = statement.ColumnInt(3);
			record.name = ColumnTextOrEmpty(statement, 4);
			record.tableName = statement.ColumnText(5);
			record.bounds = ReadBounds(statement, 6);
			records.push_back(record);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询要素类清单失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::ListMaps(std::vector<MapRecord>& records) {
		SetStatus(true);
		records.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, project_g3d_id, ordinal, name, description FROM g3d_map ORDER BY ordinal;", statement)) {
			SetStatus(false, "预编译地图清单查询失败：" + container_.Connection().Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			MapRecord record;
			record.rowId = statement.ColumnInt64(0);
			record.g3dId = statement.ColumnText(1);
			record.projectG3dId = ColumnTextOrEmpty(statement, 2);
			record.ordinal = statement.ColumnInt(3);
			record.name = ColumnTextOrEmpty(statement, 4);
			record.description = ColumnTextOrEmpty(statement, 5);
			records.push_back(record);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询地图清单失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::ListLayers(const std::string& mapG3dId, std::vector<LayerRecord>& records) {
		SetStatus(true);
		records.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, map_g3d_id, ordinal, name, feature_class_g3d_id FROM g3d_layer WHERE map_g3d_id = ? ORDER BY ordinal;", statement)) {
			SetStatus(false, "预编译图层清单查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, mapG3dId)) {
			SetStatus(false, "绑定图层清单查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			LayerRecord record;
			record.rowId = statement.ColumnInt64(0);
			record.g3dId = statement.ColumnText(1);
			record.mapG3dId = statement.ColumnText(2);
			record.ordinal = statement.ColumnInt(3);
			record.name = ColumnTextOrEmpty(statement, 4);
			record.featureClassG3dId = ColumnTextOrEmpty(statement, 5);
			records.push_back(record);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询图层清单失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool HierarchyStore::ListFeatureRelations(const std::string& modelG3dId, std::vector<FeatureRelationRecord>& records) {
		SetStatus(true);
		records.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, model_g3d_id, ordinal, relation_type, name, source_feature_g3d_id, source_role, target_role FROM g3d_feature_relation WHERE model_g3d_id = ? ORDER BY ordinal;", statement)) {
			SetStatus(false, "预编译要素关系清单查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, modelG3dId)) {
			SetStatus(false, "绑定要素关系清单查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			FeatureRelationRecord record;
			record.rowId = statement.ColumnInt64(0);
			record.g3dId = statement.ColumnText(1);
			record.modelG3dId = statement.ColumnText(2);
			record.ordinal = statement.ColumnInt(3);
			record.relationType = statement.ColumnText(4);
			record.name = ColumnTextOrEmpty(statement, 5);
			record.sourceFeatureG3dId = statement.ColumnText(6);
			record.sourceRole = ColumnTextOrEmpty(statement, 7);
			record.targetRole = ColumnTextOrEmpty(statement, 8);
			records.push_back(record);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询要素关系清单失败：" + statement.Error());
			return false;
		}
		for (FeatureRelationRecord& record : records) {
			SQLiteStatement targetStatement;
			if (!container_.Connection().Prepare("SELECT target_feature_g3d_id FROM g3d_relation_target WHERE relation_id = ? ORDER BY ordinal;", targetStatement)) {
				SetStatus(false, "预编译关系目标查询失败：" + container_.Connection().Error());
				return false;
			}
			if (!targetStatement.BindInt64(1, record.rowId)) {
				SetStatus(false, "绑定关系目标查询参数失败：" + targetStatement.Error());
				return false;
			}
			StepResult targetStep = targetStatement.Step();
			while (targetStep == StepResult::Row) {
				record.targetFeatureG3dIds.push_back(targetStatement.ColumnText(0));
				targetStep = targetStatement.Step();
			}
			if (targetStep != StepResult::Done) {
				SetStatus(false, "查询关系目标失败：" + targetStatement.Error());
				return false;
			}
		}
		return true;
	}

	bool HierarchyStore::IsOK() const {
		return isOK_;
	}

	std::string HierarchyStore::Error() const {
		return errorMessage_;
	}

	void HierarchyStore::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
