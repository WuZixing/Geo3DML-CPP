// UTF-8编码
#pragma once

#include <geo3dml/Model.h>
#include <geo3dml/Project.h>
#include <g3dxml/XMLIO.h>
#include <string>

namespace g3dsqlite {

	/// @brief GeoPackage写入选项。
	struct WriteOptions {
		bool compressBlobs = true;		///< 几何与属性值BLOB启用zlib压缩。
		int chunkThresholdMB = 32;		///< 属性值BLOB分块阈值（MB）。
		bool buildSpatialIndex = true;	///< 建立RTree索引（要素二维与几何三维）。
		bool embedTextures = true;		///< 内嵌纹理图片并改写URI为gpkg-texture scheme。
		bool previewGeometry = false;	///< 为TIN/MultiTIN写降级预览几何（MULTIPOLYGON Z）到要素表geom列。
		std::string sourceDirectory;	///< 纹理相对路径解析基准目录（源XML文件目录）。
		g3dxml::SchemaVersion schemaVersion = g3dxml::Schema_2_x;	///< 源数据Geo3DML标准版本（元数据与样式序列化用）。
	};

	/// @brief GeoPackage写入器。一个文件对应一个工程或一个独立模型。
	/// 全流程单事务，失败回滚并删除半成品文件。
	/// 流程见 doc/geopackage/geopackage-storage-design.md 第13.1节。
	class Writer {
	public:
		Writer();
		~Writer();

		bool WriteProject(const geo3dml::Project& project, const std::string& filePath, const WriteOptions& options = {});
		bool WriteModel(const geo3dml::Model& model, const std::string& filePath, const WriteOptions& options = {});

		bool IsOK() const;
		std::string Error() const;

	private:
		struct Impl;
		Impl* impl_;
	};
}
