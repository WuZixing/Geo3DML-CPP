// UTF-8编码
#include <g3dxml/XMLTruncatedRegularGridReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLTruncatedRegularGridReader::Element = "GeoTruncatedRegularGrid";
const std::string XMLTruncatedRegularGridReader::Element_PlaneGrid = "PlaneGrid";
const std::string XMLTruncatedRegularGridReader::Element_Vertex = "Vertex";
const std::string XMLTruncatedRegularGridReader::Element_Face = "Face";
const std::string XMLTruncatedRegularGridReader::Element_Cell = "Cell";

XMLTruncatedRegularGridReader::XMLTruncatedRegularGridReader(geo3dml::ObjectFactory* factory) {
	g3dFactory_ = factory;
}

XMLTruncatedRegularGridReader::~XMLTruncatedRegularGridReader() {

}

geo3dml::TruncatedRegularGrid* XMLTruncatedRegularGridReader::ReadGrid(xmlTextReaderPtr reader) {
	geo3dml::TruncatedRegularGrid* trGrid = g3dFactory_->NewTruncatedRegularGrid();
	trGrid->SetID(XMLReaderHelper::AttributeGMLID(reader));
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_PlaneGrid)) {
				if (!ReadPlaneGrid(reader, trGrid)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Vertex)) {
				if (!ReadVertex(reader, trGrid)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Face)) {
				if (!ReadFace(reader, trGrid)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Cell)) {
				if (!ReadCell(reader, trGrid)) {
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
		delete trGrid;
		trGrid = nullptr;
	}
	return trGrid;
}

bool XMLTruncatedRegularGridReader::ReadPlaneGrid(xmlTextReaderPtr reader, geo3dml::TruncatedRegularGrid* trGrid) {
	std::string v;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_PlaneGrid)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "Origin")) {
				v = XMLReaderHelper::Attribute(reader, "gml:srsDimension");
				if (v.empty()) {
					v = XMLReaderHelper::Attribute(reader, "srsDimension");
				}
				int dim = 3;
				if (!v.empty() && !XMLReaderHelper::ParseInteger(v, dim)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid srsDimension of plane grid origin: " + v));
					break;
				}
				if (dim != 2 && dim != 3) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "unsupported srsDimension of plane grid origin: " + v));
					break;
				}
				if (XMLReaderHelper::TextNode(reader, "Origin", v)) {
					std::vector<double> xyz;
					if (!XMLReaderHelper::ParseDoubleList(v, dim, xyz)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid plane grid origin: " + v));
						break;
					}
					geo3dml::Point3D pt3D(xyz[0], xyz[1], dim > 2 ? xyz[2] : 0.0);
					trGrid->SetPlaneGridOrigin(pt3D);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Azimuth")) {
				if (XMLReaderHelper::TextNode(reader, "Azimuth", v)) {
					double azimuth = 0;
					if (!XMLReaderHelper::ParseDouble(v, azimuth)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid plane grid azimuth: " + v));
						break;
					}
					trGrid->SetPlaneGridAzimuth(azimuth);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Steps")) {
				if (XMLReaderHelper::TextNode(reader, "Steps", v)) {
					std::vector<double> steps;
					if (!XMLReaderHelper::ParseDoubleList(v, 2, steps) || steps[0] <= 0 || steps[1] <= 0) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid plane grid steps: " + v));
						break;
					}
					trGrid->SetPlaneGridCellSize(steps[0], steps[1]);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Dimension")) {
				if (XMLReaderHelper::TextNode(reader, "Dimension", v)) {
					std::vector<int> dims;
					if (!XMLReaderHelper::ParseIntegerList(v, 2, dims) || dims[0] < 1 || dims[1] < 1) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid plane grid dimension: " + v));
						break;
					}
					trGrid->SetPlaneGridCellNumber(dims[0], dims[1]);
				} else {
					SetStatus(false, v);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_PlaneGrid);
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLTruncatedRegularGridReader::ReadVertex(xmlTextReaderPtr reader, geo3dml::TruncatedRegularGrid* trGrid) {
	std::string coordinates;
	if (XMLReaderHelper::TextNode(reader, Element_Vertex, coordinates)) {
		std::vector<double> xyz;
		if (!XMLReaderHelper::ParseDoubleList(coordinates, 3, xyz)) {
			SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid vertex coordinates: " + coordinates));
			return false;
		}
		trGrid->AppendVertex(xyz[0], xyz[1], xyz[2]);
		return true;
	} else {
		SetStatus(false, coordinates);
		return false;
	}
}

bool XMLTruncatedRegularGridReader::ReadFace(xmlTextReaderPtr reader, geo3dml::TruncatedRegularGrid* trGrid) {
	// std::string index = XMLReaderHelper::Attribute(reader, "IndexNo");
	// long idx = strtol(index.c_str(), NULL, 10);
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Face)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "VertexList")) {
				std::string strLen = XMLReaderHelper::Attribute(reader, "Length");
				int len = -1;
				if (!strLen.empty() && (!XMLReaderHelper::ParseInteger(strLen, len) || len < 3)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid Length of face vertex list: " + strLen));
					break;
				}
				std::string ids;
				if (XMLReaderHelper::TextNode(reader, "VertexList", ids)) {
					std::vector<int> pts;
					if (!XMLReaderHelper::ParseIntegerList(ids, len, pts)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid vertex list for a face: " + ids));
						break;
					}
					int vertexCount = trGrid->GetVertexCount();
					for (int v : pts) {
						if (v < 0 || v >= vertexCount) {
							SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "face vertex index out of range: " + ids));
							return false;
						}
					}
					trGrid->AppendFace(std::list<int>(pts.begin(), pts.end()));
				} else {
					SetStatus(false, ids);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Face);
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLTruncatedRegularGridReader::ReadCell(xmlTextReaderPtr reader, geo3dml::TruncatedRegularGrid* trGrid) {
	std::string v = XMLReaderHelper::Attribute(reader, "I");
	int i = 0;
	if (!v.empty() && !XMLReaderHelper::ParseInteger(v, i)) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid cell index I: " + v));
		return false;
	}
	v = XMLReaderHelper::Attribute(reader, "J");
	int j = 0;
	if (!v.empty() && !XMLReaderHelper::ParseInteger(v, j)) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid cell index J: " + v));
		return false;
	}
	v = XMLReaderHelper::Attribute(reader, "K");
	int k = 0;
	if (!v.empty() && !XMLReaderHelper::ParseInteger(v, k)) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid cell index K: " + v));
		return false;
	}
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Cell)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "FaceList")) {
				std::string strLen = XMLReaderHelper::Attribute(reader, "Length");
				int len = -1;
				if (!strLen.empty() && (!XMLReaderHelper::ParseInteger(strLen, len) || len < 4)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid Length of cell face list: " + strLen));
					break;
				}
				if (XMLReaderHelper::TextNode(reader, "FaceList", v)) {
					std::vector<int> faces;
					if (!XMLReaderHelper::ParseIntegerList(v, len, faces)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid face list for a cell: " + v));
						break;
					}
					int faceCount = trGrid->GetFaceCount();
					for (int f : faces) {
						if (f < 0 || f >= faceCount) {
							SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "cell face index out of range: " + v));
							return false;
						}
					}
					trGrid->AppendCell(std::list<int>(faces.begin(), faces.end()), i, j, k);
				} else {
					SetStatus(false, v);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Cell);
		SetStatus(false, err);
	}
	return IsOK();
}

