#include "MetadataStore.h"

#include <g3dxml/XMLMetadataIO.h>

namespace g3dsqlite {

	namespace {

		const char* const MetadataSchemaSQL = R"SQL(
CREATE TABLE IF NOT EXISTS gpkg_metadata (
  id INTEGER CONSTRAINT m_pk PRIMARY KEY ASC NOT NULL,
  md_scope TEXT NOT NULL DEFAULT 'dataset',
  md_standard_uri TEXT NOT NULL,
  mime_type TEXT NOT NULL DEFAULT 'text/xml',
  metadata TEXT NOT NULL DEFAULT ''
);
CREATE TABLE IF NOT EXISTS gpkg_metadata_reference (
  reference_scope TEXT NOT NULL,
  table_name TEXT,
  column_name TEXT,
  row_id_value INTEGER,
  timestamp DATETIME NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
  md_file_id INTEGER NOT NULL,
  md_parent_id INTEGER,
  CONSTRAINT crmr_mfi_fk FOREIGN KEY (md_file_id) REFERENCES gpkg_metadata(id),
  CONSTRAINT crmr_mpi_fk FOREIGN KEY (md_parent_id) REFERENCES gpkg_metadata(id)
);
)SQL";

	}

	ProjectMetadataColumns ExtractProjectMetadataColumns(const geo3dml::ProjectMetadata& metadata) {
		ProjectMetadataColumns columns;
		columns.projectName = metadata.GetProjectName();
		columns.projectCode = metadata.GetProjectCode();
		columns.startDate = metadata.GetStartDate();
		columns.completeDate = metadata.GetCompleteDate();
		columns.contractor = metadata.GetContractor();
		columns.description = metadata.GetDescription();
		columns.responsibleIndividual = metadata.GetResponsibleIndividualName();
		columns.responsibleOrganisation = metadata.GetResponsibleOrganisationName();
		columns.contactPhone = metadata.GetContactPhone();
		columns.contactAddress = metadata.GetContactAddress();
		columns.contactEmail = metadata.GetContactEmail();
		return columns;
	}

	ModelMetadataColumns ExtractModelMetadataColumns(const geo3dml::ModelMetadata& metadata) {
		ModelMetadataColumns columns;
		bool isDateTime = false;
		columns.dateStamp = metadata.GetDateStamp(isDateTime);
		columns.dateStampIsDateTime = isDateTime ? 1 : 0;
		columns.version = metadata.GetVersion();
		columns.toolName = metadata.GetToolName();
		columns.toolVersion = metadata.GetToolVersion();
		columns.topicCategory = metadata.GetTopicCategory();
		columns.crsId = metadata.GetCoordRefSysID();
		columns.description = metadata.GetDescription();
		columns.responsibleIndividual = metadata.GetResponsibleIndividualName();
		columns.responsibleOrganisation = metadata.GetResponsibleOrganisationName();
		columns.contactPhone = metadata.GetContactPhone();
		columns.contactAddress = metadata.GetContactAddress();
		columns.contactEmail = metadata.GetContactEmail();
		return columns;
	}

	MetadataStore::MetadataStore(Container& container) : container_(container) {
	}

	bool MetadataStore::EnsureSchema() {
		SetStatus(true);
		if (!container_.Connection().Execute(MetadataSchemaSQL)) {
			SetStatus(false, "创建元数据表失败：" + container_.Connection().Error());
			return false;
		}
		const char* metadataTables[] = { "gpkg_metadata", "gpkg_metadata_reference" };
		for (const char* tableName : metadataTables) {
			if (!container_.IsExtensionRegistered(tableName, "", "gpkg_metadata")) {
				if (!container_.RegisterExtension(tableName, "", "gpkg_metadata", "read-write", Container::MetadataExtensionDefinitionURI)) {
					SetStatus(false, "登记gpkg_metadata扩展失败：" + container_.Error());
					return false;
				}
			}
		}
		return true;
	}

	bool MetadataStore::WriteMetadataRow(const std::string& fragment, const std::string& standardURI, std::int64_t& metadataId) {
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO gpkg_metadata (md_scope, md_standard_uri, mime_type, metadata) VALUES ('dataset', ?, 'text/xml', ?);", statement)) {
			SetStatus(false, "预编译gpkg_metadata插入语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, standardURI) || !statement.BindText(2, fragment) || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入gpkg_metadata失败：" + statement.Error());
			return false;
		}
		metadataId = container_.Connection().LastInsertRowId();
		return true;
	}

	bool MetadataStore::WriteProjectMetadata(const geo3dml::ProjectMetadata& metadata, g3dxml::SchemaVersion schemaVersion, std::int64_t& metadataId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		g3dxml::XMLMetadataIO metadataIO;
		std::string fragment;
		if (!metadataIO.WriteProjectMetadataFragment(metadata, schemaVersion, fragment)) {
			SetStatus(false, "生成工程元数据XML片段失败：" + metadataIO.Error());
			return false;
		}
		if (!WriteMetadataRow(fragment, g3dxml::Geo3DMLNamespaceURI(schemaVersion), metadataId)) {
			return false;
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO gpkg_metadata_reference (reference_scope, md_file_id) VALUES ('geopackage', ?);", statement)) {
			SetStatus(false, "预编译工程元数据引用插入语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt64(1, metadataId) || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入工程元数据引用失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool MetadataStore::WriteModelMetadata(const geo3dml::ModelMetadata& metadata, g3dxml::SchemaVersion schemaVersion,
		std::int64_t modelRowId, std::int64_t parentMetadataId, std::int64_t& metadataId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		g3dxml::XMLMetadataIO metadataIO;
		std::string fragment;
		if (!metadataIO.WriteModelMetadataFragment(metadata, schemaVersion, fragment)) {
			SetStatus(false, "生成模型元数据XML片段失败：" + metadataIO.Error());
			return false;
		}
		if (!WriteMetadataRow(fragment, g3dxml::Geo3DMLNamespaceURI(schemaVersion), metadataId)) {
			return false;
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO gpkg_metadata_reference (reference_scope, table_name, row_id_value, md_file_id, md_parent_id) VALUES ('row', 'g3d_model', ?, ?, ?);", statement)) {
			SetStatus(false, "预编译模型元数据引用插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindInt64(1, modelRowId)
			&& statement.BindInt64(2, metadataId)
			&& (parentMetadataId > 0 ? statement.BindInt64(3, parentMetadataId) : statement.BindNull(3));
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入模型元数据引用失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool MetadataStore::ReadMetadataFragment(const std::string& whereClause, std::int64_t rowIdValue, std::string& fragment, bool& found) {
		found = false;
		std::string sql = "SELECT m.metadata FROM gpkg_metadata m JOIN gpkg_metadata_reference r ON m.id = r.md_file_id WHERE " + whereClause + " LIMIT 1;";
		SQLiteStatement statement;
		if (!container_.Connection().Prepare(sql, statement)) {
			SetStatus(false, "预编译元数据查询语句失败：" + container_.Connection().Error());
			return false;
		}
		if (rowIdValue >= 0 && !statement.BindInt64(1, rowIdValue)) {
			SetStatus(false, "绑定元数据查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step == StepResult::Done) {
			return true;
		}
		if (step != StepResult::Row) {
			SetStatus(false, "查询元数据失败：" + statement.Error());
			return false;
		}
		fragment = statement.ColumnText(0);
		found = true;
		return true;
	}

	bool MetadataStore::ReadProjectMetadata(geo3dml::ProjectMetadata& metadata) {
		SetStatus(true);
		std::string fragment;
		bool found = false;
		if (!ReadMetadataFragment("r.reference_scope = 'geopackage'", -1, fragment, found)) {
			return false;
		}
		if (!found) {
			return true;
		}
		g3dxml::XMLMetadataIO metadataIO;
		if (!metadataIO.ReadProjectMetadataFragment(fragment, metadata)) {
			SetStatus(false, "解析工程元数据XML片段失败：" + metadataIO.Error());
			return false;
		}
		return true;
	}

	bool MetadataStore::ReadModelMetadata(std::int64_t modelRowId, geo3dml::ModelMetadata& metadata) {
		SetStatus(true);
		std::string fragment;
		bool found = false;
		if (!ReadMetadataFragment("r.reference_scope = 'row' AND r.table_name = 'g3d_model' AND r.row_id_value = ?", modelRowId, fragment, found)) {
			return false;
		}
		if (!found) {
			return true;
		}
		g3dxml::XMLMetadataIO metadataIO;
		if (!metadataIO.ReadModelMetadataFragment(fragment, metadata)) {
			SetStatus(false, "解析模型元数据XML片段失败：" + metadataIO.Error());
			return false;
		}
		return true;
	}

	bool MetadataStore::IsOK() const {
		return isOK_;
	}

	std::string MetadataStore::Error() const {
		return errorMessage_;
	}

	void MetadataStore::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
