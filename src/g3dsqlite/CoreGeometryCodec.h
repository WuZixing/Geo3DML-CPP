// UTF-8编码
#pragma once

#include <geo3dml/Box3D.h>
#include <geo3dml/Geometry.h>
#include <geo3dml/ObjectFactory.h>
#include <string>

namespace g3dsqlite {

	/// @brief 核心类型几何的Standard GeoPackage Binary编解码器（GP头+WKB XYZ）。
	/// 覆盖Point、LineString、MultiPoint、MultiLineString与Annotation（按MULTIPOINT Z编码）。
	/// 空几何按GeoPackage 1.4 Requirement 152编码：空标志置位、包络指示为0、空Point以quiet NaN坐标编码。
	/// 编码规范见 doc/geo3dml-3d-extension.md 第7.2节。
	class CoreGeometryCodec {
	public:
		/// @brief 将核心类型几何编码为Standard GeoPackage Binary字节流。
		/// @param geometry 几何对象。须为核心类型（IsCoreGeometry为true）。
		/// @param srsId 坐标参照系标识，写入GP头。
		/// @param[out] blob 编码结果。
		bool Encode(const geo3dml::Geometry* geometry, int srsId, std::string& blob);
		/// @brief 将Standard GeoPackage Binary字节流解码为核心类型几何对象。
		/// @param data 字节流。
		/// @param size 字节数。
		/// @param factory 几何对象工厂。
		/// @return 几何对象。调用者负责释放该对象。解码失败时返回nullptr。
		geo3dml::Geometry* Decode(const void* data, int size, geo3dml::ObjectFactory* factory);

		bool IsOK() const;
		std::string Error() const;

		/// @brief 是否为核心类型几何（Point、LineString、MultiPoint、MultiLineString、Annotation）。
		static bool IsCoreGeometry(const geo3dml::Geometry* geometry);
		/// @brief 核心类型几何对应的gpkg_geometry_columns.geometry_type_name取值。
		/// 非核心类型返回空串。Annotation按MULTIPOINT处理。
		static std::string GeometryTypeName(const geo3dml::Geometry* geometry);
		/// @brief 几何是否为空：Point坐标含NaN，或线/点集合元素数为0。
		static bool IsEmptyGeometry(const geo3dml::Geometry* geometry);
		/// @brief 从GP头读取包络与空标志（供空间索引SQL函数与合规校验使用，不解析WKB载荷）。
		/// @param[out] envelope 包络。空几何或包络指示为0时为无效Box3D；仅XY包络时Z分量为0。
		/// @param[out] isEmpty GP头空标志。
		/// @return GP头合法时返回true，否则返回false。
		static bool ReadEnvelope(const void* data, int size, geo3dml::Box3D& envelope, bool& isEmpty);

	private:
		void SetStatus(bool isOK, const std::string& message = "");

		bool isOK_ = true;
		std::string errorMessage_;
	};
}
