#include <g3dxml/XMLTINReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLTINReader::Element = "GeoTin";
const std::string XMLTINReader::Element_Vertex = "Vertex";
const std::string XMLTINReader::Element_Triangle = "Triangle";
const std::string XMLTINReader::Element_VertexList = "VertexList";
const std::string XMLTINReader::Element_NeighborList = "NeighborList";

XMLTINReader::XMLTINReader(geo3dml::ObjectFactory* factory) {
	g3dFactory_ = factory;
}

XMLTINReader::~XMLTINReader() {

}

geo3dml::TIN* XMLTINReader::ReadTIN(xmlTextReaderPtr reader) {
	geo3dml::TIN* tin = g3dFactory_->NewTIN();
	tin->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Vertex)) {
				if (!ReadVertex(reader, tin)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Triangle)) {
				if (!ReadTriangle(reader, tin)) {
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
		delete tin;
		tin = NULL;
	}
	return tin;
}

bool XMLTINReader::ReadVertex(xmlTextReaderPtr reader, geo3dml::TIN* tin) {
	std::string coordinates;
	if (XMLReaderHelper::TextNode(reader, Element_Vertex, coordinates)) {
		std::vector<double> xyz;
		if (!XMLReaderHelper::ParseDoubleList(coordinates, 3, xyz)) {
			SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid vertex coordinates: " + coordinates));
			return false;
		}
		tin->AppendVertex(xyz[0], xyz[1], xyz[2]);
		return true;
	} else {
		SetStatus(false, coordinates);
		return false;
	}
}

bool XMLTINReader::ReadTriangle(xmlTextReaderPtr reader, geo3dml::TIN* tin) {
	// std::string index = XMLReaderHelper::Attribute(reader, "IndexNo");
	// long triangleIndex = strtol(index.c_str(), NULL, 10);
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Triangle)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_VertexList)) {
				std::string ids;
				if (XMLReaderHelper::TextNode(reader, Element_VertexList, ids)) {
					std::vector<int> vertices;
					if (!XMLReaderHelper::ParseIntegerList(ids, 3, vertices)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid triangle vertex list: " + ids));
						break;
					}
					int vertexCount = tin->GetVertexCount();
					if (vertices[0] < 0 || vertices[0] >= vertexCount
						|| vertices[1] < 0 || vertices[1] >= vertexCount
						|| vertices[2] < 0 || vertices[2] >= vertexCount) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "triangle vertex index out of range: " + ids));
						break;
					}
					tin->AppendTriangle(vertices[0], vertices[1], vertices[2]);
				} else {
					SetStatus(false, ids);
					break;
				}
			}
			// TODO: read neighbours.
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Triangle);
		SetStatus(false, err);
	}
	return IsOK();
}