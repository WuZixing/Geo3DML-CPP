// UTF-8编码
#pragma once

namespace g3dsqlite {

	/// @brief 内置坐标参照系WKT对照库的数据结构。
	/// 数据由generate_builtin_crs.py自PROJ数据库生成（BuiltinCRSData.cpp），构建期固化，运行期不依赖GDAL/PROJ。
	namespace builtin_crs {

		/// @brief 一条EPSG坐标参照系的WKT1/WKT2对照记录。
		struct CRSEntry {
			int epsgCode;
			const char* name;
			const char* wkt1;
			const char* wkt2;
		};

		/// @brief CRS名称别名到EPSG代码的映射（含中文常用名）。
		struct CRSAlias {
			const char* alias;
			int epsgCode;
		};

		extern const CRSEntry HorizontalCRS[];
		extern const int HorizontalCRSCount;
		extern const CRSEntry VerticalCRS[];
		extern const int VerticalCRSCount;
		extern const CRSAlias Aliases[];
		extern const int AliasCount;
	}
}
