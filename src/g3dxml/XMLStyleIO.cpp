#include <g3dxml/XMLStyleIO.h>
#include <g3dxml/XMLLayerWriter.h>
#include <g3dxml/XMLStyleReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>
#include <sstream>

using namespace g3dxml;

bool XMLStyleIO::WriteStyleFragment(geo3dml::Style* style, SchemaVersion v, std::string& fragment) {
	SetStatus(true);
	if (style == nullptr) {
		SetStatus(false, "样式对象为空");
		return false;
	}
	std::ostringstream output;
	std::string attributes = " xmlns=\"" + Geo3DMLNamespaceURI(v) + "\""
		+ " xmlns:gml=\"http://www.opengis.net/gml/3.2\""
		+ " xmlns:se=\"http://www.opengis.net/se\""
		+ " xmlns:ogc=\"http://www.opengis.net/ogc\"";
	XMLLayerWriter layerWriter;
	layerWriter.WriteStyle(style, output, v, attributes);
	if (!layerWriter.IsOK()) {
		SetStatus(false, layerWriter.Error());
		return false;
	}
	fragment = output.str();
	return true;
}

geo3dml::Style* XMLStyleIO::ReadStyleFragment(const std::string& fragment, geo3dml::ObjectFactory* factory) {
	SetStatus(true);
	if (factory == nullptr) {
		SetStatus(false, "对象工厂为空");
		return nullptr;
	}
	xmlTextReaderPtr reader = xmlReaderForMemory(fragment.c_str(), static_cast<int>(fragment.size()), nullptr, "UTF-8", XML_PARSE_NONET | XML_PARSE_HUGE);
	if (reader == nullptr) {
		SetStatus(false, "无法创建样式XML片段解析器");
		return nullptr;
	}
	geo3dml::Style* style = nullptr;
	bool found = false;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		if (xmlTextReaderNodeType(reader) == XML_READER_TYPE_ELEMENT
			&& geo3dml::IsiEqual((const char*)xmlTextReaderConstLocalName(reader), XMLStyleReader::Element)) {
			found = true;
			XMLStyleReader styleReader(factory);
			style = styleReader.ReadStyle(reader);
			if (style == nullptr) {
				SetStatus(false, styleReader.Error());
			}
			break;
		}
		status = xmlTextReaderRead(reader);
	}
	if (!found) {
		SetStatus(false, "样式XML片段缺少Geo3DStyle元素");
	}
	xmlTextReaderClose(reader);
	xmlFreeTextReader(reader);
	if (!IsOK() && style != nullptr) {
		delete style;
		style = nullptr;
	}
	return style;
}
