// UTF-8编码
#pragma once

#include <geo3dml/ObjectFactory.h>
#include <geo3dml/Style.h>
#include <g3dxml/XMLIO.h>
#include <string>

namespace g3dxml {

	/// @brief Geo3DML样式的独立XML片段读写。
	/// 片段为带命名空间声明的Style元素（含Geo3DStyle子元素），可脱离完整XML文档解析。
	/// 元素结构与XMLLayerWriter/XMLStyleReader的样式读写保持一致，供GeoPackage样式存储复用。
	class XMLStyleIO : public XMLIO {
	public:
		bool WriteStyleFragment(geo3dml::Style* style, SchemaVersion v, std::string& fragment);
		/// @brief 解析样式片段。
		/// @return 样式对象。调用者负责释放。解析失败返回nullptr。
		geo3dml::Style* ReadStyleFragment(const std::string& fragment, geo3dml::ObjectFactory* factory);
	};
}
