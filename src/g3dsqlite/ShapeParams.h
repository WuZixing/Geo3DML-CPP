// UTF-8编码
#pragma once

#include <geo3dml/RectifiedGrid.h>
#include <string>
#include <vector>

namespace g3dsqlite {

	/// @brief g3d_shape.params的JSON生成与解析（见扩展规范7.4）。
	namespace shape_params {

		/// @brief Annotation标注文本：{"labels":["标注1",...]}，与点序一一对应。
		std::string AnnotationLabels(const std::vector<std::string>& labels);
		bool ParseAnnotationLabels(const std::string& json, std::vector<std::string>& labels);

		/// @brief RectifiedGrid参数：{"origin":[...],"axisI":[...],"axisJ":[...],"axisK":[...],"low":[...],"high":[...]}。
		std::string RectifiedGridParams(const geo3dml::RectifiedGrid& grid);
		bool ParseRectifiedGridParams(const std::string& json, double origin[3], double axisI[3], double axisJ[3], double axisK[3], int low[3], int high[3]);
	}
}
