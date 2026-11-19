#include <g3dxml/XMLMultiPointReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLMultiPointReader::Element = "MultiPoint";

XMLMultiPointReader::XMLMultiPointReader(geo3dml::ObjectFactory* factory) {
	g3dFactory_ = factory;
}

XMLMultiPointReader::~XMLMultiPointReader() {

}

geo3dml::MultiPoint* XMLMultiPointReader::ReadMultiPoint(xmlTextReaderPtr reader) {
	geo3dml::MultiPoint* pts = g3dFactory_->NewMultiPoint();
	pts->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "pos")) {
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
				std::string posList;
				if (!XMLReaderHelper::TextNode(reader, "pos", posList)) {
					SetStatus(false, posList);
					break;
				}
				std::vector<double> xyz;
				if (!XMLReaderHelper::ParseDoubleList(posList, srsDimension, xyz)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid pos: " + posList));
					break;
				}
				pts->AddPoint(xyz[0], xyz[1], srsDimension > 2 ? xyz[2] : 0.0);
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element);
		SetStatus(false, err);
	}
	if (!IsOK()) {
		delete pts;
		pts = NULL;
	}
	return pts;
}
