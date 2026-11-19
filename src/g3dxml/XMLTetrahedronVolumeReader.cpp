// UTF-8编码
#include <g3dxml/XMLTetrahedronVolumeReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLTetrahedronVolumeReader::Element = "GeoTetrahedronVolume";
const std::string XMLTetrahedronVolumeReader::Element_Vertex = "Vertex";
const std::string XMLTetrahedronVolumeReader::Element_Tetrahedron = "Tetrahedron";
const std::string XMLTetrahedronVolumeReader::Element_VertexList = "VertexList";

XMLTetrahedronVolumeReader::XMLTetrahedronVolumeReader(geo3dml::ObjectFactory* factory) {
    g3dFactory_ = factory;
}

XMLTetrahedronVolumeReader::~XMLTetrahedronVolumeReader() {

}

geo3dml::TetrahedronVolume* XMLTetrahedronVolumeReader::ReadTetrahedronVolume(xmlTextReaderPtr reader) {
	geo3dml::TetrahedronVolume* tetraVolume = g3dFactory_->NewTetrahedronVolume();
	tetraVolume->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Vertex)) {
				if (!ReadVertex(reader, tetraVolume)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Tetrahedron)) {
				if (!ReadTetrahedron(reader, tetraVolume)) {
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
		delete tetraVolume;
		tetraVolume = nullptr;
	}
	return tetraVolume;
}

bool XMLTetrahedronVolumeReader::ReadVertex(xmlTextReaderPtr reader, geo3dml::TetrahedronVolume* tetraVolume) {
	std::string coordinates;
	if (XMLReaderHelper::TextNode(reader, Element_Vertex, coordinates)) {
		std::vector<double> xyz;
		if (!XMLReaderHelper::ParseDoubleList(coordinates, 3, xyz)) {
			SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid vertex coordinates: " + coordinates));
			return false;
		}
		tetraVolume->AppendVertex(xyz[0], xyz[1], xyz[2]);
		return true;
	} else {
		SetStatus(false, coordinates);
		return false;
	}
}

bool XMLTetrahedronVolumeReader::ReadTetrahedron(xmlTextReaderPtr reader, geo3dml::TetrahedronVolume* tetraVolume) {
	// std::string index = XMLReaderHelper::Attribute(reader, "IndexNo");
	// long idx = strtol(index.c_str(), NULL, 10);
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Tetrahedron)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_VertexList)) {
				std::string ids;
				if (XMLReaderHelper::TextNode(reader, Element_VertexList, ids)) {
					std::vector<int> vertices;
					if (!XMLReaderHelper::ParseIntegerList(ids, 4, vertices)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid tetrahedron vertex list: " + ids));
						break;
					}
					int vertexCount = tetraVolume->GetVertexCount();
					for (int v : vertices) {
						if (v < 0 || v >= vertexCount) {
							SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "tetrahedron vertex index out of range: " + ids));
							return false;
						}
					}
					tetraVolume->AppendTetrahedron(vertices[0], vertices[1], vertices[2], vertices[3]);
				} else {
					SetStatus(false, ids);
					break;
				}
			}
			// TODO: reader neighbours.
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Tetrahedron);
		SetStatus(false, err);
	}
	return IsOK();
}
