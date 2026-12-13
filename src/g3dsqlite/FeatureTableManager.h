// UTF-8编码
#pragma once

#include "Container.h"

#include <geo3dml/Box3D.h>
#include <geo3dml/FeatureClass.h>
#include <cstdint>
#include <string>
#include <vector>

namespace g3dsqlite {

	/// @brief 要素表管理：物理要素表DDL生成、Field映射与f_前缀命名、字段语义登记、contents/geometry_columns登记。
	/// 命名与登记约定见 doc/geo3dml-3d-extension.md 第5.1、6.6、6.7节。
	class FeatureTableManager {
	public:
		explicit FeatureTableManager(Container& container);

		/// @brief 创建gpkg_data_columns、gpkg_data_column_constraints、g3d_field_meta表并登记扩展。可重复调用。
		bool EnsureSchema();

		/// @brief 为要素类创建物理要素表并登记gpkg_contents（features）、gpkg_geometry_columns（z=2、m=0）、
		/// 字段语义（gpkg_data_columns与g3d_field_meta）。
		/// @param featureClass 要素类。其ID用作gpkg_contents.identifier，名称用作description，二维外包盒用作contents包络。
		/// @param tableName 物理表名（由SanitizeFeatureClassTableName生成）。
		/// @param srsId 模型坐标参照系标识。
		bool CreateFeatureTable(const geo3dml::FeatureClass& featureClass, const std::string& tableName, int srsId);

		/// @brief 写入一行要素。属性列按声明字段逐一绑定：未提供值为NULL，NoData哨兵按原值存储。
		/// 要素ID须跨全部要素表唯一，冲突时报错。
		/// @param tableName 物理表名。
		/// @param featureClass 要素类（提供字段声明）。
		/// @param feature 要素对象。
		/// @param geometryBlob 核心类型几何的Standard GeoPackage Binary；扩展类型几何传nullptr（实体存g3d_shape）。
		/// @param geometryBlobSize 字节数。
		/// @param[out] fid 新行的整型主键。
		bool InsertFeature(const std::string& tableName, const geo3dml::FeatureClass& featureClass,
			const geo3dml::Feature& feature, const void* geometryBlob, int geometryBlobSize, std::int64_t& fid);

		/// @brief 刷新gpkg_contents的二维包络与last_change。空外包盒时包络列置NULL。
		bool UpdateBounds(const std::string& tableName, const geo3dml::Box3D& bounds);

		/// @brief 读回字段定义（g3d_field_meta连接gpkg_data_columns，按登记顺序）。
		bool ReadFieldDefinitions(const std::string& tableName, std::vector<geo3dml::Field>& fields);

		bool IsOK() const;
		std::string Error() const;

		/// @brief 生成物理要素表名：fc_<净化后的要素类名>_<要素类注册行主键>。
		/// 净化规则：仅保留[A-Za-z0-9_]，其余字符替换为_；总长截断至64字符。
		static std::string SanitizeFeatureClassTableName(const std::string& featureClassName, std::int64_t featureClassRowId);
		/// @brief 属性列名：f_<Field.Name>，Field.Name原样保留。
		static std::string FieldColumnName(const std::string& fieldName);
		/// @brief 按要素类几何构成确定gpkg_geometry_columns.geometry_type_name：
		/// 全部为同一核心类型取该类型名；混合或含扩展类型或无几何取GEOMETRY。
		static std::string DetermineGeometryTypeName(const geo3dml::FeatureClass& featureClass);

	private:
		bool CheckFeatureIdUnique(const std::string& featureId);
		bool RegisterFieldSemantics(const std::string& tableName, const geo3dml::Field& field, const std::string& columnName);
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
