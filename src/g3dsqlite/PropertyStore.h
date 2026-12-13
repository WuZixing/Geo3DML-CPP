// UTF-8编码
#pragma once

#include "Container.h"

#include <geo3dml/Field.h>
#include <geo3dml/Geometry.h>
#include <geo3dml/ObjectFactory.h>
#include <geo3dml/ShapeProperty.h>
#include <cstdint>
#include <string>
#include <vector>

namespace g3dsqlite {

	/// @brief 属性值BLOB写入选项（容器级包装）。
	struct PropertyWriteOptions {
		bool compressBlobs = true;	///< 对值数组字节流启用zlib压缩。
		int chunkThresholdMB = 32;	///< 编码后（如启用压缩则为压缩后）BLOB超过该阈值时分块存储。
	};

	/// @brief g3d_property行记录。
	struct PropertyRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string name;
		std::string targetShapeG3dId;
		std::string samplingTarget;
		std::string versionNo;
		std::string versionTimestamp;
	};

	/// @brief 属性场存储（g3d_property/g3d_property_field/g3d_property_values/g3d_property_values_chunk）。
	/// 值采用列式存储：每字段一行，经property_field_id与字段定义行1─1关联；大值数组分块存储。
	/// 一致性约束（value_count与几何元素数一致等）由写入端校验，见设计文档9.4。
	class PropertyStore {
	public:
		explicit PropertyStore(Container& container);

		/// @brief 创建属性场表并登记geo3dml_3d扩展。可重复调用。
		bool EnsureSchema();

		/// @brief 写入属性场（字段定义与列式值数组）。
		/// @param property 属性场对象。TargetShape须与targetGeometry的ID一致（为空时取几何ID）。
		/// @param targetGeometry 目标几何对象，用于value_count一致性校验。
		bool WriteProperty(const geo3dml::ShapeProperty* property, const geo3dml::Geometry* targetGeometry,
			const PropertyWriteOptions& options, std::int64_t& propertyRowId);

		/// @brief 读取属性场对象（值数组即时解码）。调用者负责释放返回对象。
		geo3dml::ShapeProperty* ReadProperty(std::int64_t propertyRowId, geo3dml::ObjectFactory* factory);

		/// @brief 枚举目标几何的属性场行（按id序）。
		bool ListPropertiesByShape(const std::string& shapeG3dId, std::vector<PropertyRecord>& records);
		/// @brief 读取属性场行记录。
		bool ReadPropertyRecord(std::int64_t propertyRowId, PropertyRecord& record);
		/// @brief 读取属性场字段定义（按field_index序）。供懒加载使用。
		bool ReadPropertyFields(std::int64_t propertyRowId, std::vector<geo3dml::Field>& fields);
		/// @brief 解码值数组并填充到已含字段定义的属性场对象。供懒加载使用。
		bool DecodePropertyValues(std::int64_t propertyRowId, geo3dml::ShapeProperty* property);

		bool IsOK() const;
		std::string Error() const;

	private:
		bool EncodeFieldValues(const geo3dml::ShapeProperty* property, int fieldIndex, const geo3dml::Field& field,
			int valueCount, std::string& encoding, std::string& blob);
		bool DecodeFieldValues(const std::string& encoding, const void* data, int size, const geo3dml::Field& field,
			int fieldIndex, int valueCount, geo3dml::ShapeProperty* property);
		bool WriteValueChunks(std::int64_t valuesRowId, const std::string& blob);
		bool ReadValueChunks(std::int64_t valuesRowId, std::string& blob);
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
