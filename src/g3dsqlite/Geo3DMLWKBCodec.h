// UTF-8编码
#pragma once

#include <geo3dml/Geometry.h>
#include <geo3dml/ObjectFactory.h>
#include <string>

namespace g3dsqlite {

	/// @brief Geo3DML标准WKB扩展格式（标准§8.4.2、表18，类型代码9101-9125）编解码器。
	/// 覆盖TIN、MultiTIN（标准WKB GeometryCollection容器级约定）、CornerPointGrid、CuboidVolume、
	/// TetrahedronVolume、TriangularPrismVolume、TruncatedRegularGrid。
	/// RectifiedGrid无WKB载荷（仅params），核心类型几何见CoreGeometryCodec。
	/// 编码约定见 doc/geo3dml-3d-extension.md 第7.3节。
	class Geo3DMLWKBCodec {
	public:
		/// @brief 合成路径：自SDK几何对象按标准结构生成WKB。
		/// IndexNo取顺序值，NeighborList填-1；CornerPointGrid将完整角点坐标按elevation投影到Pillar。
		bool Encode(const geo3dml::Geometry* geometry, std::string& blob);
		/// @brief 解码标准WKB为SDK几何对象。解码为有损视图：显式IndexNo经映射转为位置索引，NeighborList丢弃。
		/// @return 几何对象。调用者负责释放。解码失败返回nullptr。
		geo3dml::Geometry* Decode(const void* data, int size, geo3dml::ObjectFactory* factory);

		bool IsOK() const;
		std::string Error() const;

		/// @brief 是否为须以标准WKB扩展格式存储的几何类型（TIN、MultiTIN与六类体几何，不含RectifiedGrid）。
		static bool IsWKBExtendedGeometry(const geo3dml::Geometry* geometry);

	private:
		void SetStatus(bool isOK, const std::string& message = "");

		bool isOK_ = true;
		std::string errorMessage_;
	};
}
