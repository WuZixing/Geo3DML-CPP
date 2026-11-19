// UTF-8编码
#include <g3dxml/XMLTriangularPrismVolumeReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLTriangularPrismVolumeReader::Element = "GeoTriangularPrismVolume";
const std::string XMLTriangularPrismVolumeReader::Element_Vertex = "Vertex";
const std::string XMLTriangularPrismVolumeReader::Element_Prism = "Prism";
const std::string XMLTriangularPrismVolumeReader::Element_TopTriangle = "TopTriangle";
const std::string XMLTriangularPrismVolumeReader::Element_BottomTriangle = "BottomTriangle";
const std::string XMLTriangularPrismVolumeReader::Element_NeighborList = "NeighborList";


XMLTriangularPrismVolumeReader::XMLTriangularPrismVolumeReader(geo3dml::ObjectFactory* factory) {
    g3dFactory_ = factory;
}

XMLTriangularPrismVolumeReader::~XMLTriangularPrismVolumeReader() {

}

geo3dml::TriangularPrismVolume* XMLTriangularPrismVolumeReader::ReadVolume(xmlTextReaderPtr reader) {
    geo3dml::TriangularPrismVolume* gtp = g3dFactory_->NewTriangularPrismVolume();
    gtp->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Vertex)) {
				if (!ReadVertex(reader, gtp)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Prism)) {
				if (!ReadPrism(reader, gtp)) {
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
		delete gtp;
		gtp = nullptr;
	}
    return gtp;
}

bool XMLTriangularPrismVolumeReader::ReadVertex(xmlTextReaderPtr reader, geo3dml::TriangularPrismVolume* gtp) {
	std::string coordinates;
	if (XMLReaderHelper::TextNode(reader, Element_Vertex, coordinates)) {
		std::vector<double> xyz;
		if (!XMLReaderHelper::ParseDoubleList(coordinates, 3, xyz)) {
			SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid vertex coordinates: " + coordinates));
			return false;
		}
		gtp->AppendVertex(xyz[0], xyz[1], xyz[2]);
		return true;
	} else {
		SetStatus(false, coordinates);
		return false;
	}
}

bool XMLTriangularPrismVolumeReader::ReadPrism(xmlTextReaderPtr reader, geo3dml::TriangularPrismVolume* gtp) {
	// std::string index = XMLReaderHelper::Attribute(reader, "IndexNo");
	// long prismIndex = strtol(index.c_str(), nullptr, 10);
	int status = xmlTextReaderRead(reader);
	int topVertex1 = -1, topVertex2 = -1, topVertex3 = -1;
	int bottomVertex1 = -1, bottomVertex2 = -1, bottomVertex3 = -1;
	int neighbor1 = -1, neighbor2 = -1, neighbor3 = -1;
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Prism)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_TopTriangle)) {
				std::string ids;
				if (XMLReaderHelper::TextNode(reader, Element_TopTriangle, ids)) {
					std::vector<int> vertices;
					if (!XMLReaderHelper::ParseIntegerList(ids, 3, vertices)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid top triangle vertex list: " + ids));
						break;
					}
					topVertex1 = vertices[0];
					topVertex2 = vertices[1];
					topVertex3 = vertices[2];
				} else {
					SetStatus(false, ids);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_BottomTriangle)) {
				std::string ids;
				if (XMLReaderHelper::TextNode(reader, Element_BottomTriangle, ids)) {
					std::vector<int> vertices;
					if (!XMLReaderHelper::ParseIntegerList(ids, 3, vertices)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid bottom triangle vertex list: " + ids));
						break;
					}
					bottomVertex1 = vertices[0];
					bottomVertex2 = vertices[1];
					bottomVertex3 = vertices[2];
				} else {
					SetStatus(false, ids);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_NeighborList)) {
				std::string ids;
				if (XMLReaderHelper::TextNode(reader, Element_NeighborList, ids)) {
					std::vector<int> neighbors;
					if (!XMLReaderHelper::ParseIntegerList(ids, 3, neighbors)
						|| neighbors[0] < -1 || neighbors[1] < -1 || neighbors[2] < -1) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid neighbor list: " + ids));
						break;
					}
					neighbor1 = neighbors[0];
					neighbor2 = neighbors[1];
					neighbor3 = neighbors[2];
				} else {
					SetStatus(false, ids);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Prism);
		SetStatus(false, err);
	} else {
		int vertexCount = gtp->GetVertexCount();
		if (topVertex1 >= 0 && topVertex2 >= 0 && topVertex3 >= 0 && bottomVertex1 >= 0 && bottomVertex2 >= 0 && bottomVertex3 >= 0) {
			if (topVertex1 >= vertexCount || topVertex2 >= vertexCount || topVertex3 >= vertexCount
				|| bottomVertex1 >= vertexCount || bottomVertex2 >= vertexCount || bottomVertex3 >= vertexCount) {
				std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "prism vertex index out of range");
				SetStatus(false, err);
			} else {
				gtp->AppendPrism(topVertex1, topVertex2, topVertex3, bottomVertex1, bottomVertex2, bottomVertex3);
			}
		} else {
			std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing element of TopTriangle or BottomTriangle for element Prism");
			SetStatus(false, err);
		}
	}
	return IsOK();
}
