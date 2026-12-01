// UTF-8编码
#pragma once

#include <geo3dml/Geometry.h>
#include <geo3dml/ShapeProperty.h>

namespace g3dsqlite {

	/// @brief 几何对象各采样目标的元素数（属性场value_count一致性校验依据，见设计文档9.4）。
	struct GeometryElementCount {
		int vertexCount = 0;
		int edgeCount = 0;
		int faceCount = 0;
		int voxelCount = 0;

		int OfTarget(geo3dml::ShapeProperty::SamplingTarget target) const;
	};

	/// @brief 计算几何对象的顶点/边/面片/体元数。边数由几何拓扑推算（三角形边去重等）。
	/// @return 几何类型受支持时返回true，否则返回false。
	bool CountGeometryElements(const geo3dml::Geometry* geometry, GeometryElementCount& count);
}
