// UTF-8编码
#include <g3dxml/XMLCuboidVolumeReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLCuboidVolumeReader::Element = "GeoCuboidVolume";
const std::string XMLCuboidVolumeReader::Element_Vertex = "Vertex";
const std::string XMLCuboidVolumeReader::Element_Cuboid = "Cuboid";
const std::string XMLCuboidVolumeReader::Element_VertexList = "VertexList";

XMLCuboidVolumeReader::XMLCuboidVolumeReader(geo3dml::ObjectFactory* factory) {
    g3dFactory_ = factory;
}

XMLCuboidVolumeReader::~XMLCuboidVolumeReader() {

}

geo3dml::CuboidVolume* XMLCuboidVolumeReader::ReadCuboidVolume(xmlTextReaderPtr reader) {
	geo3dml::CuboidVolume* cuboidVolume = g3dFactory_->NewCuboidVolume();
	cuboidVolume->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Vertex)) {
				if (!ReadVertex(reader, cuboidVolume)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Cuboid)) {
				if (!ReadCuboid(reader, cuboidVolume)) {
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
		delete cuboidVolume;
		cuboidVolume = nullptr;
	}
	return cuboidVolume;
}

bool XMLCuboidVolumeReader::ReadVertex(xmlTextReaderPtr reader, geo3dml::CuboidVolume* cuboidVolume) {
	std::string coordinates;
	if (XMLReaderHelper::TextNode(reader, Element_Vertex, coordinates)) {
		std::vector<double> xyz;
		if (!XMLReaderHelper::ParseDoubleList(coordinates, 3, xyz)) {
			SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid vertex coordinates: " + coordinates));
			return false;
		}
		cuboidVolume->AppendVertex(xyz[0], xyz[1], xyz[2]);
		return true;
	} else {
		SetStatus(false, coordinates);
		return false;
	}
}

bool XMLCuboidVolumeReader::ReadCuboid(xmlTextReaderPtr reader, geo3dml::CuboidVolume* cuboidVolume) {
	// std::string index = XMLReaderHelper::Attribute(reader, "IndexNo");
	// long idx = strtol(index.c_str(), NULL, 10);
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Cuboid)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_VertexList)) {
				std::string ids;
				if (XMLReaderHelper::TextNode(reader, Element_VertexList, ids)) {
					std::vector<int> vertices;
					if (!XMLReaderHelper::ParseIntegerList(ids, 8, vertices)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid cuboid vertex list: " + ids));
						break;
					}
					int vertexCount = cuboidVolume->GetVertexCount();
					for (int v : vertices) {
						if (v < 0 || v >= vertexCount) {
							SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "cuboid vertex index out of range: " + ids));
							return false;
						}
					}
					cuboidVolume->AppendCuboid(vertices[0], vertices[1], vertices[2], vertices[3], vertices[4], vertices[5], vertices[6], vertices[7]);
				} else {
					SetStatus(false, ids);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Cuboid);
		SetStatus(false, err);
	}
	return IsOK();
}
