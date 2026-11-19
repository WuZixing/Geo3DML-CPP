#include <g3dxml/XMLCornerPointGridReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>
#include <climits>
#include <cmath>

using namespace g3dxml;

const std::string XMLCornerPointGridReader::Element = "GeoCornerPointGrid";
const std::string XMLCornerPointGridReader::Element_Dimension = "Dimension";
const std::string XMLCornerPointGridReader::Element_Pillar = "Pillar";
const std::string XMLCornerPointGridReader::Element_Pillar_HeadPos = "HeadPos";
const std::string XMLCornerPointGridReader::Element_Pillar_TailPos = "TailPos";
const std::string XMLCornerPointGridReader::Element_Cells = "Cells";
const std::string XMLCornerPointGridReader::Element_Cell = "Cell";

XMLCornerPointGridReader::XMLCornerPointGridReader(geo3dml::ObjectFactory* factory) {
	g3dFactory_ = factory;
}

XMLCornerPointGridReader::~XMLCornerPointGridReader() {
}

geo3dml::CornerPointGrid* XMLCornerPointGridReader::ReadCornerPointGrid(xmlTextReaderPtr reader) {
	geo3dml::CornerPointGrid* grid = NULL;
	std::string id = XMLReaderHelper::AttributeGMLID(reader);
	int pillarCount = 0;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Dimension)) {
				std::string dims;
				if (XMLReaderHelper::TextNode(reader, Element_Dimension, dims)) {
					if (grid == NULL) {
						std::vector<int> d;
						if (!XMLReaderHelper::ParseIntegerList(dims, 3, d)) {
							SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid grid dimension: " + dims));
							break;
						}
						const int maxDim = 100000;
						const long long maxCellCount = 10000000;
						long long cellCount = static_cast<long long>(d[0]) * d[1] * d[2];
						long long pillarTotal = (static_cast<long long>(d[0]) + 1) * (d[1] + 1);
						if (d[0] < 1 || d[1] < 1 || d[2] < 1 || d[0] > maxDim || d[1] > maxDim || d[2] > maxDim
							|| cellCount > maxCellCount || pillarTotal > INT_MAX) {
							SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "grid dimension out of supported range: " + dims));
							break;
						}
						grid = g3dFactory_->NewCornerPointGrid(d[0], d[1], d[2]);
						grid->SetID(id);
					}
				} else {
					SetStatus(false, dims);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Pillar)) {
				if (!ReadPillar(reader, grid)) {
					break;
				}
				++pillarCount;
			} else if (geo3dml::IsiEqual(localName, Element_Cells)) {
				if (!ReadCells(reader, grid, pillarCount)) {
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
	if (!IsOK() && grid != NULL) {
		delete grid;
		grid = NULL;
	}
	return grid;
}

bool XMLCornerPointGridReader::ReadPillar(xmlTextReaderPtr reader, geo3dml::CornerPointGrid* grid) {
	if (grid == NULL) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid geo3dml::CornerPointGrid object for reading pillar");
		SetStatus(false, err);
		return false;
	}
	bool hPosReady = false, tPosReady = false;
	double headPos[3], tailPos[3];
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Pillar)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Pillar_HeadPos)) {
				std::string coordinates;
				if (XMLReaderHelper::TextNode(reader, Element_Pillar_HeadPos, coordinates)) {
					std::vector<double> xyz;
					if (!XMLReaderHelper::ParseDoubleList(coordinates, 3, xyz)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid pillar head position: " + coordinates));
						break;
					}
					headPos[0] = xyz[0];
					headPos[1] = xyz[1];
					headPos[2] = xyz[2];
					hPosReady = true;
				} else {
					SetStatus(false, coordinates);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Pillar_TailPos)) {
				std::string coordinates;
				if (XMLReaderHelper::TextNode(reader, Element_Pillar_TailPos, coordinates)) {
					std::vector<double> xyz;
					if (!XMLReaderHelper::ParseDoubleList(coordinates, 3, xyz)) {
						SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid pillar tail position: " + coordinates));
						break;
					}
					tailPos[0] = xyz[0];
					tailPos[1] = xyz[1];
					tailPos[2] = xyz[2];
					tPosReady = true;
				} else {
					SetStatus(false, coordinates);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (hPosReady && tPosReady) {
		grid->AddNextPillar(headPos, tailPos);
		return true;
	} else {
		if (status != 1) {
			std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Pillar);
			SetStatus(false, err);
		} else {
			std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing HeadPos or TailPos of pillar");
			SetStatus(false, err);
		}
		return false;
	}
}

bool XMLCornerPointGridReader::ReadCells(xmlTextReaderPtr reader, geo3dml::CornerPointGrid* grid, int pillarCount) {
	if (grid == NULL) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid geo3dml::CornerPointGrid object for reading cells");
		SetStatus(false, err);
		return false;
	}
	int dimI = 0, dimJ = 0, dimK = 0;
	grid->GetDimensions(dimI, dimJ, dimK);
	long long requiredPillarCount = (static_cast<long long>(dimI) + 1) * (dimJ + 1);
	if (pillarCount < requiredPillarCount) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "not enough pillars for cells");
		SetStatus(false, err);
		return false;
	}
	std::string attrZValue = XMLReaderHelper::Attribute(reader, "ZValue");
	if (attrZValue.empty()) {
		attrZValue = "elevation";
	} else if (!geo3dml::IsiEqual(attrZValue, "elevation") && !geo3dml::IsiEqual(attrZValue, "length")) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "unknown ZValue type: " + attrZValue);
		SetStatus(false, err);
		return false;
	}
	long long totalCellCount = static_cast<long long>(dimI) * dimJ * dimK;
	long long readCellCount = 0;
	int i = 0, j = 0, k = 0;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element_Cells)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_Cell)) {
				if (readCellCount >= totalCellCount) {
					std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "too many cells for the declared dimension");
					SetStatus(false, err);
					break;
				}
				// read the cell: (i, j, k).
				if (!ReadCell(reader, grid, i, j, k, attrZValue)) {
					break;
				}
				++readCellCount;
				++i;
				if (i >= dimI) {
					++j;
					i = 0;
				}
				if (j >= dimJ) {
					++k;
					j = 0;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element_Cells);
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLCornerPointGridReader::ReadCell(xmlTextReaderPtr reader, geo3dml::CornerPointGrid* grid, int i, int j, int k, const std::string& zValueTag) {
	std::string attrValid = XMLReaderHelper::Attribute(reader, "Valid");
	if (attrValid.empty()) {
		// Try to find the deprecated attribute "cellv".
		attrValid = XMLReaderHelper::Attribute(reader, "cellv");
	}
	bool beValid = true;
	if (!attrValid.empty()) {
		int validFlag = 0;
		if (!XMLReaderHelper::ParseInteger(attrValid, validFlag)) {
			SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid cell Valid attribute: " + attrValid));
			return false;
		}
		beValid = validFlag != 0;
	}

	// z values from XML data.
	std::string coordinates;
	if (!XMLReaderHelper::TextNode(reader, Element_Cell, coordinates)) {
		SetStatus(false, coordinates);
		return false;
	}
	std::vector<double> zValues;
	if (!XMLReaderHelper::ParseDoubleList(coordinates, 8, zValues)) {
		SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid cell z values: " + coordinates));
		return false;
	}
	double bottomFrontLeftZ = zValues[0];
	double bottomFrontRightZ = zValues[1];
	double bottomBackLeftZ = zValues[2];
	double bottomBackRightZ = zValues[3];
	double topFrontLeftZ = zValues[4];
	double topFrontRightZ = zValues[5];
	double topBackLeftZ = zValues[6];
	double topBackRightZ = zValues[7];

	// four pillars around the cell.
	double headOfBottomLeftPillar[3], tailOfBottomLeftPillar[3];
	grid->GetPillarAt(i, j, headOfBottomLeftPillar, tailOfBottomLeftPillar);
	double headOfBottomRightPillar[3], tailOfBottomRightPillar[3];
	grid->GetPillarAt(i + 1, j, headOfBottomRightPillar, tailOfBottomRightPillar);
	double headOfTopLeftPillar[3], tailOfTopLeftPillar[3];
	grid->GetPillarAt(i, j + 1, headOfTopLeftPillar, tailOfTopLeftPillar);
	double headOfTopRightPillar[3], tailOfTopRightPillar[3];
	grid->GetPillarAt(i + 1, j + 1, headOfTopRightPillar, tailOfTopRightPillar);

	// compute coordinates.
	double bottomFrontLeftPos[3], bottomFrontRightPos[3], bottomBackLeftPos[3], bottomBackRightPos[3];
	double topFrontLeftPos[3], topFrontRightPos[3], topBackLeftPos[3], topBackRightPos[3];
	if (geo3dml::IsiEqual(zValueTag, "elevation")) {
		ComputeZByElevation(headOfBottomLeftPillar, tailOfBottomLeftPillar, bottomFrontLeftZ, bottomFrontLeftPos);
		ComputeZByElevation(headOfBottomLeftPillar, tailOfBottomLeftPillar, topFrontLeftZ, topFrontLeftPos);
		ComputeZByElevation(headOfBottomRightPillar, tailOfBottomRightPillar, bottomFrontRightZ, bottomFrontRightPos);
		ComputeZByElevation(headOfBottomRightPillar, tailOfBottomRightPillar, topFrontRightZ, topFrontRightPos);
		ComputeZByElevation(headOfTopLeftPillar, tailOfTopLeftPillar, bottomBackLeftZ, bottomBackLeftPos);
		ComputeZByElevation(headOfTopLeftPillar, tailOfTopLeftPillar, topBackLeftZ, topBackLeftPos);
		ComputeZByElevation(headOfTopRightPillar, tailOfTopRightPillar, bottomBackRightZ, bottomBackRightPos);
		ComputeZByElevation(headOfTopRightPillar, tailOfTopRightPillar, topBackRightZ, topBackRightPos);
	} else if (geo3dml::IsiEqual(zValueTag, "length")) {
		ComputeZByLength(headOfBottomLeftPillar, tailOfBottomLeftPillar, bottomFrontLeftZ, bottomFrontLeftPos);
		ComputeZByLength(headOfBottomLeftPillar, tailOfBottomLeftPillar, topFrontLeftZ, topFrontLeftPos);
		ComputeZByLength(headOfBottomRightPillar, tailOfBottomRightPillar, bottomFrontRightZ, bottomFrontRightPos);
		ComputeZByLength(headOfBottomRightPillar, tailOfBottomRightPillar, topFrontRightZ, topFrontRightPos);
		ComputeZByLength(headOfTopLeftPillar, tailOfTopLeftPillar, bottomBackLeftZ, bottomBackLeftPos);
		ComputeZByLength(headOfTopLeftPillar, tailOfTopLeftPillar, topBackLeftZ, topBackLeftPos);
		ComputeZByLength(headOfTopRightPillar, tailOfTopRightPillar, bottomBackRightZ, bottomBackRightPos);
		ComputeZByLength(headOfTopRightPillar, tailOfTopRightPillar, topBackRightZ, topBackRightPos);
	}

	grid->AddNextCell(i, j, k, bottomFrontLeftPos, bottomFrontRightPos, bottomBackLeftPos, bottomBackRightPos, topFrontLeftPos, topFrontRightPos, topBackLeftPos, topBackRightPos, beValid);
	return true;
}

void XMLCornerPointGridReader::ComputeZByElevation(const double headPosOfPillar[3], const double tailPosOfPillar[3], const double& z, double pos[3]) {
	// t = (pt.z - pt0.z) / (pt1.z - pt0.z);
	// pt.x = pt0.x + t * (pt1.x - pt0.x)
	// pt.y = pt0.y + t * (pt1.y - pt0.y)
	pos[2] = z;
	double t = 0;
	double deltaZ = tailPosOfPillar[2] - headPosOfPillar[2];
	if (!geo3dml::IsZero(deltaZ)) {
		t = (pos[2] - headPosOfPillar[2]) / deltaZ;
	}	
	pos[0] = headPosOfPillar[0] + t * (tailPosOfPillar[0] - headPosOfPillar[0]);
	pos[1] = headPosOfPillar[1] + t * (tailPosOfPillar[1] - headPosOfPillar[1]);
}

void XMLCornerPointGridReader::ComputeZByLength(const double headPosOfPillar[3], const double tailPosOfPillar[3], const double& len, double pos[3]) {
	// t = len / (pt1.z - pt0.z);
	// pt.x = pt0.x + t * (pt1.x - pt0.x)
	// pt.y = pt0.y + t * (pt1.y - pt0.y)
	// pt.z = pt0.z + t * (pt1.z - pt0.z)
	double t = 0;
	double length = pow(tailPosOfPillar[0] - headPosOfPillar[0], 2) + pow(tailPosOfPillar[1] - headPosOfPillar[1], 2) + pow(tailPosOfPillar[2] - headPosOfPillar[2], 2);
	length = pow(length, 0.5);
	if (!geo3dml::IsZero(length)) {
		t = len / length;
	}
	pos[0] = headPosOfPillar[0] + t * (tailPosOfPillar[0] - headPosOfPillar[0]);
	pos[1] = headPosOfPillar[1] + t * (tailPosOfPillar[1] - headPosOfPillar[1]);
	pos[2] = headPosOfPillar[2] + t * (tailPosOfPillar[2] - headPosOfPillar[2]);
}
