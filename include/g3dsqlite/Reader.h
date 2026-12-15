// UTF-8编码
#pragma once

#include <geo3dml/ObjectFactory.h>
#include <string>

namespace g3dsqlite {

	/// @brief GeoPackage读取器。读取工程或独立模型（与g3dxml::XMLReader.LoadXMLFile语义一致）。
	/// 属性场值数组懒加载：首次访问值时解码。返回对象在Reader存续期间有效（懒加载依赖其数据库连接）。
	/// 内嵌纹理URI默认为内部scheme（gpkg-texture:<g3d_id>），原始图片数据经GetTextureData供给；
	/// LoadFile可选在构建Actor前将内嵌纹理编码为data URI赋给Texture，供上层应用统一处理。
	/// 流程见 doc/geopackage/geopackage-storage-design.md 第13.2节。
	class Reader {
	public:
		/// @param factory 几何对象工厂。传nullptr时使用DefaultObjectFactory。
		explicit Reader(geo3dml::ObjectFactory* factory = nullptr);
		~Reader();

		/// @brief 读取工程或模型。
		/// @param materializeEmbeddedTextures 为true时，在构建Actor前将内嵌纹理BLOB编码为data URI并改写gpkg-texture URI，
		///        供上层应用统一处理从XML与GeoPackage读入的纹理data URI；为false时保留内部URI，由调用者经GetTextureData自行处理。
		/// @return 工程对象（含工程时）或模型对象（独立模型包）。调用者负责释放。失败返回nullptr。
		geo3dml::Object* LoadFile(const std::string& filePath, bool materializeEmbeddedTextures = false);

		/// @brief 读取内嵌纹理图片数据（供解析gpkg-texture URI）。
		bool GetTextureData(const std::string& textureG3dId, std::string& data, std::string& contentType);

		bool IsOK() const;
		std::string Error() const;

	private:
		struct Impl;
		Impl* impl_;
	};
}
