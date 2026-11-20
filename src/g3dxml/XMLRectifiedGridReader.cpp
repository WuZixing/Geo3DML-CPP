// UTF-8编码
#include <g3dxml/XMLRectifiedGridReader.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLRectifiedGridReader::Element = "RectifiedGrid";
const std::string XMLRectifiedGridReader::Element_Low = "low";
const std::string XMLRectifiedGridReader::Element_High = "high";
const std::string XMLRectifiedGridReader::Element_Origin = "Point";
const std::string XMLRectifiedGridReader::Element_OffsetVector = "offsetVector";

        /// @brief 构造函数。
        /// @param factory Geo3DML对象的工厂类对象。该对象的内存由调用者负责管理。
XMLRectifiedGridReader::XMLRectifiedGridReader(geo3dml::ObjectFactory* factory) : XMLIO() {
    g3dFactory_ = factory;
}

XMLRectifiedGridReader::~XMLRectifiedGridReader() {

}

geo3dml::RectifiedGrid* XMLRectifiedGridReader::ReadGrid(xmlTextReaderPtr reader) {
    geo3dml::RectifiedGrid* grid = nullptr;
    std::string id = XMLReaderHelper::AttributeGMLID(reader);
    std::string str = XMLReaderHelper::Attribute(reader, "gml:dimension");
    int dim = 0;
    if (!XMLReaderHelper::ParseInteger(str, dim) || dim != 3) {
        SetStatus(false, std::string("unsupported dimension: ") + str);
        return grid;
    }
    int lowI = 0, lowJ = 0, lowK = 0, highI = -1, highJ = -1, highK = -1;
    geo3dml::Point3D origin;
    geo3dml::Vector3D vectors[3] = {
        geo3dml::Vector3D(1, 0, 0), geo3dml::Vector3D(0, 1, 0), geo3dml::Vector3D(0, 0, 1)
    };
    int vecIndex = -1;
    int status = xmlTextReaderRead(reader);
    while (status == 1) {
        const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
        int nodeType = xmlTextReaderNodeType(reader);
        if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, Element)) {
            break;
        } else if (nodeType == XML_READER_TYPE_ELEMENT) {
            if (geo3dml::IsiEqual(localName, Element_Low)) {
                if (!XMLReaderHelper::TextNode(reader, Element_Low, str)) {
                    SetStatus(false, str);
                    break;
                }
                std::vector<int> low;
                if (!XMLReaderHelper::ParseIntegerList(str, 3, low)) {
                    SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid grid low: " + str));
                    break;
                }
                lowI = low[0];
                lowJ = low[1];
                lowK = low[2];
            } else if (geo3dml::IsiEqual(localName, Element_High)) {
                if (!XMLReaderHelper::TextNode(reader, Element_High, str)) {
                    SetStatus(false, str);
                    break;
                }
                std::vector<int> high;
                if (!XMLReaderHelper::ParseIntegerList(str, 3, high)) {
                    SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid grid high: " + str));
                    break;
                }
                highI = high[0];
                highJ = high[1];
                highK = high[2];
            } else if (geo3dml::IsiEqual(localName, Element_Origin)) {
                if (!XMLReaderHelper::TextNode(reader, Element_Origin, str)) {
                    SetStatus(false, str);
                    break;
                }
                std::vector<double> xyz;
                if (!XMLReaderHelper::ParseDoubleList(str, 3, xyz)) {
                    SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid grid origin: " + str));
                    break;
                }
                origin.x = xyz[0];
                origin.y = xyz[1];
                origin.z = xyz[2];
            } else if (geo3dml::IsiEqual(localName, Element_OffsetVector)) {
                if (!XMLReaderHelper::TextNode(reader, Element_OffsetVector, str)) {
                    SetStatus(false, str);
                    break;
                }
                ++vecIndex;
                if (vecIndex < 3) {
                    std::vector<double> xyz;
                    if (!XMLReaderHelper::ParseDoubleList(str, 3, xyz)) {
                        SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid offset vector: " + str));
                        break;
                    }
                    vectors[vecIndex].X(xyz[0]);
                    vectors[vecIndex].Y(xyz[1]);
                    vectors[vecIndex].Z(xyz[2]);
                }
            }
        }
        status = xmlTextReaderRead(reader);
    }
    if (status != 1) {
        std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + Element);
        SetStatus(false, err);
    }
    if (IsOK()) {
        grid = g3dFactory_->NewRectifiedGrid(origin, vectors[0], vectors[1], vectors[2], highI, highJ, highK, lowI, lowJ, lowK);
        if (grid != nullptr) {
            grid->SetID(id);
        }
    }
    return grid;
}
