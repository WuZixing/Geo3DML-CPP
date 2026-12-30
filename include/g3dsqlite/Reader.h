// UTF-8编码
#pragma once

#include <geo3dml/ObjectFactory.h>
#include <string>

namespace g3dsqlite {

	/// @brief GeoPackage读取器。读取工程或独立模型（与g3dxml::XMLReader.LoadXMLFile语义一致）。
	/// 属性场值数组懒加载：首次访问值时解码。返回对象在Reader存续期间有效（懒加载依赖其数据库连接）。
    /// 所以，为了保证懒加载属性场的可用性，Reader必须在其返回的Geo3DML对象使用期间存续。
	/// 纹理数据将以data URI赋给Texture，供上层应用统一处理。
	/// 流程见 doc/geopackage/geopackage-storage-design.md 第13.2节。
	class Reader {
	public:
        /// @brief 检查某GeoPackage文件是否是存储了Geo3DML数据的文件。
        /// @param filePath 待检查的文件。
        /// @return 返回true表示是存储Geo3DML数据的文件，返回false表示不是或无法读取。
        static bool IsGeo3dmlExtendedGeoPackage(const std::string& filePath);

		/// @param factory 几何对象工厂。传nullptr时使用DefaultObjectFactory。
		explicit Reader(geo3dml::ObjectFactory* factory = nullptr);
		~Reader();

		/// @brief 读取工程或模型。
		/// @return 工程对象（含工程时）或模型对象（独立模型包）。调用者负责释放。失败返回nullptr。
		geo3dml::Object* LoadFile(const std::string& filePath);


		bool IsOK() const;
		std::string Error() const;

	private:
		struct Impl;
		Impl* impl_;
	};
}
