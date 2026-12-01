// UTF-8编码
#pragma once

#include "Container.h"

#include <string>

namespace g3dsqlite {

	/// @brief 空间索引构建：要素表二维RTree（gpkg_rtree_index扩展，1.4触发器组）、
	/// g3d_shape三维RTree（geo3dml_3d扩展）、ST_*包络SQL函数注册与contents维护触发器。
	/// RTree坐标为float32，包络按坐标量级外扩安全余量max(1e-3, |坐标|*1e-6)，查询命中后须以精确包络复核。
	/// 见 doc/geo3dml-3d-extension.md 第12章。
	class SpatialIndexBuilder {
	public:
		explicit SpatialIndexBuilder(Container& container);

		/// @brief 注册ST_MinX/ST_MaxX/ST_MinY/ST_MaxY/ST_IsEmpty SQL函数（基于GP头包络，含外扩）。
		/// 触发器依赖这些函数，须在写入会话与任何更新数据的会话中注册。
		bool RegisterGeometryFunctions();
		/// @brief 为要素表建立二维RTree、1.4触发器组（insert/update2/update4/update5/update6/update7/delete）、
		/// contents的last_change维护触发器，初始装载索引并登记gpkg_rtree_index扩展。
		bool BuildFeatureTableIndex(const std::string& tableName);
		/// @brief 为g3d_shape建立三维RTree（rtree_g3d_shape_bbox）、维护触发器，初始装载并登记扩展。
		bool BuildShapeIndex();

		bool IsOK() const;
		std::string Error() const;

	private:
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		bool geometryFunctionsRegistered_ = false;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
