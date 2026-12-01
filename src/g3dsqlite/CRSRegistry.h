// UTF-8编码
#pragma once

#include "Container.h"

#include <geo3dml/ModelMetadata.h>
#include <map>
#include <string>

namespace g3dsqlite {

	/// @brief 坐标参照系的WKT1/WKT2定义对。
	struct CRSWKT {
		std::string wkt1;	///< WKT1定义（gpkg_spatial_ref_sys.definition）。
		std::string wkt2;	///< WKT2定义（gpkg_spatial_ref_sys.definition_12_063）。
	};

	/// @brief 坐标参照系注册：Geo3DML CRS解析、srs_id分配、gpkg_spatial_ref_sys与g3d_crs_source写入。
	/// 映射规则见 doc/geopackage/geopackage-storage-design.md 第4章：
	/// EPSG引用（含Identifier为权威名、Parameter为代码的情形）与名称匹配取内置WKT库；
	/// 其余非空标识按局部工程坐标系分配自定义srs_id（从1000000起）；
	/// 无法识别且无WKT来源时报错，可用SetExplicitWKT注入WKT。
	/// 可识别的垂直参照系构造复合CRS；原始CRS字符串无损保留于g3d_crs_source，按srs_id去重，冲突时报错。
	class CRSRegistry {
	public:
		explicit CRSRegistry(Container& container);

		/// @brief 创建g3d_crs_source表并登记geo3dml_3d扩展。可重复调用。
		bool EnsureSchema();
		/// @brief 注入显式WKT。键为原始CRS标识字符串或"EPSG:<代码>"，优先于内置WKT库与局部CRS推导。
		void SetExplicitWKT(const std::string& crsIdentifier, const CRSWKT& wkt);
		/// @brief 注册模型元数据中的坐标参照系（含垂直参照系处理）。
		/// @param metadata 模型元数据。
		/// @param[out] srsId 注册得到的srs_id。
		bool RegisterModelCRS(const geo3dml::ModelMetadata& metadata, int& srsId);

		bool IsOK() const;
		std::string Error() const;

		/// @brief 解析EPSG引用字符串。支持"EPSG:<代码>"、"urn:ogc:def:crs:EPSG:<版本>:<代码>"、
		/// "http(s)://www.opengis.net/def/crs/EPSG/<版本>/<代码>"，不区分大小写。
		static bool ParseEPSGCode(const std::string& text, int& epsgCode);
		/// @brief 查询内置水平CRS WKT库。
		static bool FindHorizontalCRS(int epsgCode, std::string& name, CRSWKT& wkt);
		/// @brief 查询内置垂直CRS WKT库。
		static bool FindVerticalCRS(int epsgCode, std::string& name, CRSWKT& wkt);

	private:
		struct ResolvedCRS {
			int srsId = 0;
			std::string organization;
			int organizationCoordsysId = 0;
			std::string name;
			CRSWKT wkt;
		};

		bool ResolveHorizontalCRS(const std::string& crsId, const std::string& crsParam, ResolvedCRS& resolved);
		bool ResolveVerticalCRS(const std::string& verticalValue, std::string& name, CRSWKT& wkt);
		bool AllocateLocalSrsId(int& srsId);
		bool WriteCRSRow(const ResolvedCRS& resolved, const CRSWKT& effectiveWKT, const std::string& srsName, bool isCompound);
		bool CheckSourceConflict(int srsId, const geo3dml::ModelMetadata& metadata, bool& exists);
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		std::map<std::string, CRSWKT> explicitWKT_;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
