// UTF-8编码
#pragma once

#include <string>

namespace g3dsqlite {

	/// @brief 将GeoPackage导出为Geo3DML XML文件。
	/// 内嵌纹理图片编码为data URI写入XML，不产出伴随图片文件。
	/// 标准版本取自g3d_info.geo3dml_schema_version。
	/// @param gpkgFilePath 源GeoPackage文件路径。
	/// @param xmlFilePath 输出XML文件路径（工程导出时模型/地图分文件写入同目录）。
	/// @param[out] errorMessage 失败原因。
	bool ExportGeoPackageToXML(const std::string& gpkgFilePath, const std::string& xmlFilePath, std::string& errorMessage);
}
