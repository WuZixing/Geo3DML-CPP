#include <g3dxml/XMLAnnotationReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLAnnotationReader::Element = "GeoAnnotation";
const std::string XMLAnnotationReader::Element_Pos = "pos";
const std::string XMLAnnotationReader::Element_Label = "Label";

XMLAnnotationReader::XMLAnnotationReader(geo3dml::ObjectFactory* factory) {
	g3dFactory_ = factory;
}

XMLAnnotationReader::~XMLAnnotationReader() {

}

geo3dml::Annotation* XMLAnnotationReader::ReadAnnotation(xmlTextReaderPtr reader) {
	geo3dml::Annotation* annotation = g3dFactory_->NewAnnotation();
	annotation->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Pos)) {
				if (!ReadPos(reader, annotation)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Label)) {
				if (!ReadLabel(reader, annotation)) {
					break;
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
		delete annotation;
		annotation = NULL;
	}
	return annotation;
}

bool XMLAnnotationReader::ReadPos(xmlTextReaderPtr reader, geo3dml::Annotation* annotation) {
	std::string strSrsDimension = XMLReaderHelper::Attribute(reader, "srsDimension");
	int srsDimension = 3;
	if (!strSrsDimension.empty() && !XMLReaderHelper::ParseInteger(strSrsDimension, srsDimension)) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid srsDimension: " + strSrsDimension));
		return false;
	}
	if (srsDimension != 2 && srsDimension != 3) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "unsupported srsDimension: " + strSrsDimension));
		return false;
	}
	std::string posList;
	if (!XMLReaderHelper::TextNode(reader, Element_Pos, posList)) {
		SetStatus(false, posList);
		return false;
	}
	std::vector<double> xyz;
	if (!XMLReaderHelper::ParseDoubleList(posList, srsDimension, xyz)) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid pos: " + posList));
		return false;
	}
	annotation->AddPoint(xyz[0], xyz[1], srsDimension > 2 ? xyz[2] : 0.0);
	return true;
}

bool XMLAnnotationReader::ReadLabel(xmlTextReaderPtr reader, geo3dml::Annotation* annotation) {
	std::string index = XMLReaderHelper::Attribute(reader, "IndexNo");
	int idx = 0;
	if (!XMLReaderHelper::ParseInteger(index, idx) || idx < 0 || idx >= annotation->GetPointCount()) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "label IndexNo out of range: " + index));
		return false;
	}
	std::string label;
	if (XMLReaderHelper::TextNode(reader, Element_Label, label)) {
		annotation->SetLabelOfPointAt(idx, label);
		return true;
	} else {
		SetStatus(false, label);
		return false;
	}
}