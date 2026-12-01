// UTF-8编码
#pragma once

#include "Container.h"

#include <geo3dml/ModelMetadata.h>
#include <geo3dml/ProjectMetadata.h>
#include <g3dxml/XMLIO.h>
#include <cstdint>
#include <string>

namespace g3dsqlite {

	/// @brief g3d_project表的元数据反范式列值（见设计文档5.3）。
	struct ProjectMetadataColumns {
		std::string projectName;
		std::string projectCode;
		std::string startDate;
		std::string completeDate;
		std::string contractor;
		std::string description;
		std::string responsibleIndividual;
		std::string responsibleOrganisation;
		std::string contactPhone;
		std::string contactAddress;
		std::string contactEmail;
	};

	/// @brief g3d_model表的元数据反范式列值（见设计文档5.3）。
	struct ModelMetadataColumns {
		std::string dateStamp;
		int dateStampIsDateTime = 0;
		std::string version;
		std::string toolName;
		std::string toolVersion;
		std::string topicCategory;
		std::string crsId;
		std::string description;
		std::string responsibleIndividual;
		std::string responsibleOrganisation;
		std::string contactPhone;
		std::string contactAddress;
		std::string contactEmail;
	};

	/// @brief 从元数据对象提取反范式列值。每次写入时重新生成，仅供SQL查询与外部工具浏览。
	///@{
	ProjectMetadataColumns ExtractProjectMetadataColumns(const geo3dml::ProjectMetadata& metadata);
	ModelMetadataColumns ExtractModelMetadataColumns(const geo3dml::ModelMetadata& metadata);
	///@}

	/// @brief 元数据存储：gpkg_metadata/gpkg_metadata_reference登记与元数据XML片段读写。
	/// XML片段为权威存储（经g3dxml::XMLMetadataIO生成/解析，元素结构与g3dxml一致）；
	/// 工程元数据reference_scope为geopackage，模型元数据为row（table_name=g3d_model）。
	/// 存储约定见 doc/geo3dml-3d-extension.md 第10章。
	class MetadataStore {
	public:
		explicit MetadataStore(Container& container);

		/// @brief 创建gpkg_metadata与gpkg_metadata_reference表并登记gpkg_metadata扩展。可重复调用。
		bool EnsureSchema();

		/// @brief 写入工程元数据：gpkg_metadata行（md_scope=dataset）与geopackage级引用。
		/// @param metadata 工程元数据对象。
		/// @param schemaVersion Geo3DML标准版本，决定md_standard_uri与片段命名空间。
		/// @param[out] metadataId gpkg_metadata行主键。
		bool WriteProjectMetadata(const geo3dml::ProjectMetadata& metadata, g3dxml::SchemaVersion schemaVersion, std::int64_t& metadataId);
		/// @brief 写入模型元数据：gpkg_metadata行（md_scope=dataset）与row级引用。
		/// @param metadata 模型元数据对象。
		/// @param schemaVersion Geo3DML标准版本。
		/// @param modelRowId g3d_model行主键。
		/// @param parentMetadataId 工程元数据的gpkg_metadata行主键；独立模型包传0（md_parent_id为NULL）。
		/// @param[out] metadataId gpkg_metadata行主键。
		bool WriteModelMetadata(const geo3dml::ModelMetadata& metadata, g3dxml::SchemaVersion schemaVersion,
			std::int64_t modelRowId, std::int64_t parentMetadataId, std::int64_t& metadataId);

		/// @brief 读取工程元数据（geopackage级引用）。无工程元数据时返回true且metadata保持不变。
		bool ReadProjectMetadata(geo3dml::ProjectMetadata& metadata);
		/// @brief 读取指定g3d_model行的模型元数据。无对应元数据时返回true且metadata保持不变。
		bool ReadModelMetadata(std::int64_t modelRowId, geo3dml::ModelMetadata& metadata);

		bool IsOK() const;
		std::string Error() const;

	private:
		bool WriteMetadataRow(const std::string& fragment, const std::string& standardURI, std::int64_t& metadataId);
		bool ReadMetadataFragment(const std::string& whereClause, std::int64_t rowIdValue, std::string& fragment, bool& found);
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
