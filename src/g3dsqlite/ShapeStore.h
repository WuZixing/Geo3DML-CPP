// UTF-8编码
#pragma once

#include "Container.h"

#include <geo3dml/Box3D.h>
#include <geo3dml/Geometry.h>
#include <cstdint>
#include <string>

namespace g3dsqlite {

	/// @brief 几何BLOB写入选项（容器级包装）。
	struct ShapeWriteOptions {
		bool compressBlobs = true;	///< 对WKB字节流启用zlib压缩。
		int chunkThresholdMB = 32;	///< 编码后（如启用压缩则为压缩后）BLOB超过该阈值时分块存储。
	};

	/// @brief g3d_shape行记录（几何注册信息）。
	struct ShapeRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string featureTable;
		std::int64_t featureFid = 0;
		std::string kind;
		int srsId = 0;
		std::string params;
		bool compressed = false;
		bool chunked = false;
		geo3dml::Box3D bounds;
	};

	/// @brief 几何注册表（g3d_shape/g3d_shape_chunk）读写。
	/// 所有几何对象（含核心类型）均登记一行；核心类型行shape为NULL，扩展类型行存Geo3DML标准WKB字节流。
	/// 压缩与分块为容器级包装，见 doc/geo3dml-3d-extension.md 第6.8、7.5节。
	class ShapeStore {
	public:
		explicit ShapeStore(Container& container);

		/// @brief 创建g3d_shape与g3d_shape_chunk表并登记geo3dml_3d扩展。可重复调用。
		bool EnsureSchema();

		/// @brief 合成路径：自SDK几何对象注册并写入几何。
		/// 核心类型与RectifiedGrid不产生WKB载荷；Annotation与RectifiedGrid生成params。
		/// @param geometry 几何对象。须有非空ID（g3d_id）。
		bool WriteShape(const geo3dml::Geometry* geometry, const std::string& featureTable, std::int64_t featureFid,
			int srsId, const ShapeWriteOptions& options, std::int64_t& shapeRowId);

		/// @brief 字节拷贝路径：原样存储WKB字节流（自base64Binary模式XML导入或自其它GeoPackage复制）。
		/// @param g3dId 几何对象的gml:id原始字符串。
		bool WriteShapeBytes(const std::string& g3dId, const std::string& kind, const void* wkbBytes, int size, const std::string& params,
			const geo3dml::Box3D& bounds, const std::string& featureTable, std::int64_t featureFid,
			int srsId, const ShapeWriteOptions& options, std::int64_t& shapeRowId);

		/// @brief 读取几何WKB字节流（分块拼接、按compressed解压）。核心类型行返回空字节流。
		bool ReadShapeBytes(std::int64_t shapeRowId, std::string& wkbBytes);
		/// @brief 按要素表与fid查询几何注册行。不存在时返回true且record.rowId为0。
		bool FindShapeByFeature(const std::string& featureTable, std::int64_t featureFid, ShapeRecord& record);
		/// @brief 按行主键读取几何注册行。
		bool ReadShapeRecord(std::int64_t shapeRowId, ShapeRecord& record);

		bool IsOK() const;
		std::string Error() const;

	private:
		bool InsertShapeRow(const std::string& g3dId, const std::string& kind, const std::string& params,
			const geo3dml::Box3D& bounds, const std::string& featureTable, std::int64_t featureFid, int srsId,
			const std::string& payload, const ShapeWriteOptions& options, std::int64_t& shapeRowId);
		bool ReadRecordColumns(const SQLiteStatement& statement, ShapeRecord& record);
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
