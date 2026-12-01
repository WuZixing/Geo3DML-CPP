// UTF-8编码
#pragma once

#include "Container.h"

#include <geo3dml/Box3D.h>
#include <geo3dml/FeatureRelation.h>
#include <geo3dml/Layer.h>
#include <geo3dml/Map.h>
#include <geo3dml/Model.h>
#include <geo3dml/Project.h>
#include <g3dxml/XMLIO.h>
#include <cstdint>
#include <string>
#include <vector>

namespace g3dsqlite {

	/// @brief 工程行记录。
	struct ProjectRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string name;
	};

	/// @brief 模型行记录。
	struct ModelRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string projectG3dId;
		int ordinal = 0;
		std::string name;
		std::string modelType;
		std::string crsId;
		int srsId = 0;
	};

	/// @brief 要素类注册行记录。
	struct FeatureClassRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string modelG3dId;
		int ordinal = 0;
		std::string name;
		std::string tableName;
		geo3dml::Box3D bounds;
	};

	/// @brief 地图行记录。
	struct MapRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string projectG3dId;
		int ordinal = 0;
		std::string name;
		std::string description;
	};

	/// @brief 图层行记录。
	struct LayerRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string mapG3dId;
		int ordinal = 0;
		std::string name;
		std::string featureClassG3dId;
	};

	/// @brief 要素关系行记录（含目标要素ID列表）。
	struct FeatureRelationRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string modelG3dId;
		int ordinal = 0;
		std::string relationType;
		std::string name;
		std::string sourceFeatureG3dId;
		std::string sourceRole;
		std::string targetRole;
		std::vector<std::string> targetFeatureG3dIds;
	};

	/// @brief 工程-模型-地图-图层层级与要素关系存储。
	/// 层级引用用g3d_id；元数据经MetadataStore写入（XML片段权威+反范式列）；
	/// 要素关系的源/目标要素ID做跨表存在性校验。见设计文档第6、10章。
	class HierarchyStore {
	public:
		explicit HierarchyStore(Container& container);

		/// @brief 创建层级与关系表并登记geo3dml_3d扩展。可重复调用。
		bool EnsureSchema();

		/// @brief 写入工程行（至多一行）、反范式列与工程元数据。
		bool WriteProject(const geo3dml::Project& project, g3dxml::SchemaVersion schemaVersion,
			std::int64_t& projectRowId, std::int64_t& projectMetadataId);
		/// @brief 写入模型行、反范式列与模型元数据。
		/// @param projectG3dId 所属工程g3d_id；独立模型包传空串。
		/// @param srsId 模型CRS经CRSRegistry注册得到的srs_id。
		/// @param parentMetadataId 工程元数据行主键；独立模型包传0。
		bool WriteModel(const geo3dml::Model& model, const std::string& projectG3dId, int ordinal, int srsId,
			g3dxml::SchemaVersion schemaVersion, std::int64_t parentMetadataId, std::int64_t& modelRowId);
		/// @brief 登记要素类（table_name暂为空，物理表创建后经SetFeatureClassTableName回填）。
		bool RegisterFeatureClass(const geo3dml::FeatureClass& featureClass, const std::string& modelG3dId,
			int ordinal, std::int64_t& featureClassRowId);
		bool SetFeatureClassTableName(std::int64_t featureClassRowId, const std::string& tableName);
		bool UpdateFeatureClassBounds(const std::string& featureClassG3dId, const geo3dml::Box3D& bounds);
		bool WriteMap(const geo3dml::Map& map, const std::string& projectG3dId, int ordinal, std::int64_t& mapRowId);
		bool WriteLayer(const geo3dml::Layer& layer, const std::string& mapG3dId, int ordinal, std::int64_t& layerRowId);
		/// @brief 写入要素关系与目标列表。源/目标要素ID须已存在于某要素表。
		bool WriteFeatureRelation(const geo3dml::FeatureRelation& relation, const std::string& modelG3dId,
			int ordinal, std::int64_t& relationRowId);

		/// @brief 读取工程行。无工程时返回true且record.rowId为0。
		bool ReadProject(ProjectRecord& record);
		bool ListModels(std::vector<ModelRecord>& records);
		bool ListFeatureClasses(const std::string& modelG3dId, std::vector<FeatureClassRecord>& records);
		bool ListMaps(std::vector<MapRecord>& records);
		bool ListLayers(const std::string& mapG3dId, std::vector<LayerRecord>& records);
		bool ListFeatureRelations(const std::string& modelG3dId, std::vector<FeatureRelationRecord>& records);

		bool IsOK() const;
		std::string Error() const;

	private:
		bool FeatureIdExists(const std::string& featureId);
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
