#include <g3dxml/XMLLineStringReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLLineStringReader::Element = "LineString";

XMLLineStringReader::XMLLineStringReader(geo3dml::ObjectFactory* factory) {
	g3dFactory_ = factory;
}

XMLLineStringReader::~XMLLineStringReader() {
	
}

geo3dml::LineString* XMLLineStringReader::ReadLineString(xmlTextReaderPtr reader) {
	geo3dml::LineString* line = g3dFactory_->NewLineString();
	line->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "posList")) {
				std::string strSrsDimension = XMLReaderHelper::Attribute(reader, "srsDimension");
				int srsDimension = 3;
				if (!strSrsDimension.empty() && !XMLReaderHelper::ParseInteger(strSrsDimension, srsDimension)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid srsDimension: " + strSrsDimension));
					break;
				}
				if (srsDimension != 2 && srsDimension != 3) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "unsupported srsDimension: " + strSrsDimension));
					break;
				}
				std::string strCount = XMLReaderHelper::Attribute(reader, "count");
				int count = -1;
				if (!strCount.empty()) {
					if (!XMLReaderHelper::ParseInteger(strCount, count) || count < 1) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid count: " + strCount));
						break;
					}
				}
				std::string posList;
				if (!XMLReaderHelper::TextNode(reader, "posList", posList)) {
					SetStatus(false, posList);
					break;
				}
				std::vector<double> coordinates;
				if (!XMLReaderHelper::ParseDoubleList(posList, -1, coordinates)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid posList: " + posList));
					break;
				}
				if (coordinates.size() % srsDimension != 0) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "posList size does not match srsDimension"));
					break;
				}
				size_t vertexCount = coordinates.size() / srsDimension;
				if (count >= 0 && vertexCount != static_cast<size_t>(count)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "posList size does not match count"));
					break;
				}
				for (size_t v = 0; v < vertexCount; ++v) {
					double x = coordinates[v * srsDimension];
					double y = coordinates[v * srsDimension + 1];
					double z = srsDimension > 2 ? coordinates[v * srsDimension + 2] : 0.0;
					line->AddVertex(x, y, z);
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element);
		SetStatus(false, err);
	}
	if (!IsOK()) {
		delete line;
		line = NULL;
	}
	return line;
}
