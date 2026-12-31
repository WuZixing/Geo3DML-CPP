#include <g3dxml/XMLMetadataIO.h>
#include <g3dxml/XMLReaderHelper.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>
#include <sstream>

using namespace g3dxml;

bool XMLMetadataIO::WriteModelMetadata(const geo3dml::ModelMetadata& metadata, std::ostream& output, SchemaVersion v) {
	output << "<Metadata>" << std::endl;
	WriteModelMetadataBody(metadata, output, v);
	output << "</Metadata>" << std::endl;
	return IsOK();
}

bool XMLMetadataIO::WriteProjectMetadata(const geo3dml::ProjectMetadata& metadata, std::ostream& output, SchemaVersion v) {
	output << "<Metadata>" << std::endl;
	WriteProjectMetadataBody(metadata, output);
	output << "</Metadata>" << std::endl;
	return IsOK();
}

void XMLMetadataIO::WriteModelMetadataBody(const geo3dml::ModelMetadata& metadata, std::ostream& output, SchemaVersion v) {
	WriteContact(&metadata, output);
	bool isDateTime = false;
	const std::string& dateStamp = metadata.GetDateStamp(isDateTime);
	output << "<gmd:dateStamp>" << std::endl;
	if (isDateTime) {
		output << "<gco:DateTime>" << EscapeXMLText(dateStamp) << "</gco:DateTime>" << std::endl;
	} else {
		output << "<gco:Date>" << EscapeXMLText(dateStamp) << "</gco:Date>" << std::endl;
	}
	output << "</gmd:dateStamp>" << std::endl;
	output << "<Description>" << EscapeXMLText(metadata.GetDescription()) << "</Description>" << std::endl
		<< "<Version>" << EscapeXMLText(metadata.GetVersion()) << "</Version>" << std::endl
		<< "<SpatialReferenceSystem>" << std::endl
		<< "<CoordinateReferenceSystem>" << std::endl
		<< "<Identifier>" << EscapeXMLText(metadata.GetCoordRefSysID()) << "</Identifier>" << std::endl
		<< "<Parameter>" << EscapeXMLText(metadata.GetCoordRefSysParam()) << "</Parameter>" << std::endl
		<< "</CoordinateReferenceSystem>" << std::endl
		<< "<VerticalReferenceSystem>" << std::endl
		<< "<Category>" << EscapeXMLText(metadata.GetVerticalRefSysCategory()) << "</Category>" << std::endl
		<< "<ReferenceSystem>" << EscapeXMLText(metadata.GetVerticalRefSysValue()) << "</ReferenceSystem>" << std::endl
		<< "</VerticalReferenceSystem>" << std::endl
		<< "</SpatialReferenceSystem>" << std::endl
		<< "<ToolName>" << EscapeXMLText(metadata.GetToolName()) << "</ToolName>" << std::endl
		<< "<ToolVersion>" << EscapeXMLText(metadata.GetToolVersion()) << "</ToolVersion>" << std::endl;
	if (v != SchemaVersion::Schema_1_0) {
		output << "<TopicCategory>" << EscapeXMLText(metadata.GetTopicCategory()) << "</TopicCategory>" << std::endl;
	}
}

void XMLMetadataIO::WriteProjectMetadataBody(const geo3dml::ProjectMetadata& metadata, std::ostream& output) {
	WriteContact(&metadata, output);
	output << "<gmd:dateStamp />" << std::endl
		<< "<gmd:identificationInfo />" << std::endl;
	if (!metadata.GetDescription().empty()) {
		output << "<Description>" << EscapeXMLText(metadata.GetDescription()) << "</Description>" << std::endl;
	}
	if (!metadata.IsProjectInfoEmpty()) {
		output << "<ProjectInfo>" << std::endl
			<< "<Name>" << EscapeXMLText(metadata.GetProjectName()) << "</Name>" << std::endl
			<< "<Code>" << EscapeXMLText(metadata.GetProjectCode()) << "</Code>" << std::endl
			<< "<StartDate>" << EscapeXMLText(metadata.GetStartDate()) << "</StartDate>" << std::endl
			<< "<CompletedDate>" << EscapeXMLText(metadata.GetCompleteDate()) << "</CompletedDate>" << std::endl
			<< "<Contractor>" << EscapeXMLText(metadata.GetContractor()) << "</Contractor>" << std::endl
			<< "<Duration>" << metadata.GetDuration() << "</Duration>" << std::endl
			<< "</ProjectInfo>" << std::endl;
	}
}

void XMLMetadataIO::WriteContact(const geo3dml::AbstractMetadata* metadata, std::ostream& output) {
	output << "<gmd:contact>" << std::endl;
	if (!metadata->IsContactEmpty()) {
		output << "<gmd:CI_ResponsibleParty>" << std::endl
			<< "<gmd:individualName>" << std::endl
			<< "<gco:CharacterString>" << EscapeXMLText(metadata->GetResponsibleIndividualName()) << "</gco:CharacterString>" << std::endl
			<< "</gmd:individualName>" << std::endl
			<< "<gmd:organisationName>" << std::endl
			<< "<gco:CharacterString>" << EscapeXMLText(metadata->GetResponsibleOrganisationName()) << "</gco:CharacterString>" << std::endl
			<< "</gmd:organisationName>" << std::endl
			<< "<gmd:contactInfo>" << std::endl
			<< "<gmd:CI_Contact>" << std::endl
			<< "<gmd:phone>" << std::endl
			<< "<gmd:CI_Telephone>" << std::endl
			<< "<gmd:voice>" << std::endl
			<< "<gco:CharacterString>" << EscapeXMLText(metadata->GetContactPhone()) << "</gco:CharacterString>" << std::endl
			<< "</gmd:voice>" << std::endl
			<< "</gmd:CI_Telephone>" << std::endl
			<< "</gmd:phone>" << std::endl
			<< "<gmd:address>" << std::endl
			<< "<gmd:CI_Address>" << std::endl
			<< "<gmd:deliveryPoint>" << std::endl
			<< "<gco:CharacterString>" << EscapeXMLText(metadata->GetContactAddress()) << "</gco:CharacterString>" << std::endl
			<< "</gmd:deliveryPoint>" << std::endl
			<< "<gmd:electronicMailAddress>" << std::endl
			<< "<gco:CharacterString>" << EscapeXMLText(metadata->GetContactEmail()) << "</gco:CharacterString>" << std::endl
			<< "</gmd:electronicMailAddress>" << std::endl
			<< "</gmd:CI_Address>" << std::endl
			<< "</gmd:address>" << std::endl
			<< "</gmd:CI_Contact>" << std::endl
			<< "</gmd:contactInfo>" << std::endl
			<< "</gmd:CI_ResponsibleParty>" << std::endl;
	}
	output << "</gmd:contact>" << std::endl;
}

bool XMLMetadataIO::ReadModelMetadata(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata) {
	std::string v;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "Metadata")) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "dateStamp")) {
				if (!ReadDateStamp(reader, metadata)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Description")) {
				if (XMLReaderHelper::TextNode(reader, "Description", v)) {
					metadata.SetDescription(v);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Version")) {
				if (XMLReaderHelper::TextNode(reader, "Version", v)) {
					metadata.SetVersion(v);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "ToolName")) {
				if (XMLReaderHelper::TextNode(reader, "ToolName", v)) {
					metadata.SetToolName(v);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "ToolVersion")) {
				if (XMLReaderHelper::TextNode(reader, "ToolVersion", v)) {
					metadata.SetToolVersion(v);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "TopicCategory")) {
				if (XMLReaderHelper::TextNode(reader, "TopicCategory", v)) {
					metadata.SetTopicCategory(v);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "CI_ResponsibleParty")) {
				if (!ReadContact(reader, metadata)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "SpatialReferenceSystem")) {
				if (!ReadSpatialReferenceSystem(reader, metadata)) {
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of Metadata");
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLMetadataIO::ReadProjectMetadata(xmlTextReaderPtr reader, geo3dml::ProjectMetadata& metadata) {
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "Metadata")) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "Description")) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, "Description", v)) {
					SetStatus(false, v);
					break;
				}
				metadata.SetDescription(v);
			} else if (geo3dml::IsiEqual(localName, "ProjectInfo")) {
				if (!ReadProjectInfo(reader, metadata)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "CI_ResponsibleParty")) {
				if (!ReadContact(reader, metadata)) {
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of Metadata");
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLMetadataIO::ReadContact(xmlTextReaderPtr reader, geo3dml::AbstractMetadata& metadata) {
	std::string v;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "CI_ResponsibleParty")) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "individualName")) {
				v = ReadCharacterString(reader, "individualName");
				if (IsOK()) {
					metadata.SetResponsibleIndividualName(v);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "organisationName")) {
				v = ReadCharacterString(reader, "organisationName");
				if (IsOK()) {
					metadata.SetResponsibleOrganisationName(v);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "CI_Telephone")) {
				v = ReadCharacterString(reader, "CI_Telephone");
				if (IsOK()) {
					metadata.SetContactPhone(v);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "deliveryPoint")) {
				v = ReadCharacterString(reader, "deliveryPoint");
				if (IsOK()) {
					metadata.SetContactAddress(v);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "electronicMailAddress")) {
				v = ReadCharacterString(reader, "electronicMailAddress");
				if (IsOK()) {
					metadata.SetContactEmail(v);
				} else {
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of CI_ResponsibleParty");
		SetStatus(false, err);
	}
	return IsOK();
}

std::string XMLMetadataIO::ReadCharacterString(xmlTextReaderPtr reader, const std::string& parentNode) {
	std::string v;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, parentNode)) {
			break;
		} else if (geo3dml::IsiEqual(localName, "CharacterString")) {
			if (!XMLReaderHelper::TextNode(reader, "CharacterString", v)) {
				SetStatus(false, v);
				break;
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + parentNode);
		SetStatus(false, err);
	}
	return v;
}

bool XMLMetadataIO::ReadDateStamp(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata) {
	std::string v;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "dateStamp")) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "Date")) {
				if (XMLReaderHelper::TextNode(reader, "Date", v)) {
					metadata.SetDateStamp(v, false);
				} else {
					SetStatus(false, v);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "DateTime")) {
				if (XMLReaderHelper::TextNode(reader, "DateTime", v)) {
					metadata.SetDateStamp(v, true);
				} else {
					SetStatus(false, v);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of dateStamp");
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLMetadataIO::ReadSpatialReferenceSystem(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata) {
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "SpatialReferenceSystem")) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "CoordinateReferenceSystem")) {
				if (!ReadCoordinateReferenceSystem(reader, metadata)) {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "VerticalReferenceSystem")) {
				if (!ReadVerticalReferenceSystem(reader, metadata)) {
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of SpatialReferenceSystem");
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLMetadataIO::ReadCoordinateReferenceSystem(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata) {
	std::string v;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "CoordinateReferenceSystem")) {
			break;
		} else if (geo3dml::IsiEqual(localName, "Identifier")) {
			if (XMLReaderHelper::TextNode(reader, "Identifier", v)) {
				metadata.SetCoordRefSysID(v);
			} else {
				SetStatus(false, v);
				break;
			}
		} else if (geo3dml::IsiEqual(localName, "Parameter")) {
			if (XMLReaderHelper::TextNode(reader, "Parameter", v)) {
				metadata.SetCoordRefSysParam(v);
			} else {
				SetStatus(false, v);
				break;
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of CoordinateReferenceSystem");
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLMetadataIO::ReadVerticalReferenceSystem(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata) {
	std::string v;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "VerticalReferenceSystem")) {
			break;
		} else if (geo3dml::IsiEqual(localName, "Category")) {
			if (XMLReaderHelper::TextNode(reader, "Category", v)) {
				metadata.SetVerticalRefSysCategory(v);
			} else {
				SetStatus(false, v);
				break;
			}
		} else if (geo3dml::IsiEqual(localName, "ReferenceSystem")) {
			if (XMLReaderHelper::TextNode(reader, "ReferenceSystem", v)) {
				metadata.SetVerticalRefSysValue(v);
			} else {
				SetStatus(false, v);
				break;
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of VerticalReferenceSystem");
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLMetadataIO::ReadProjectInfo(xmlTextReaderPtr reader, geo3dml::ProjectMetadata& metadata) {
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, "ProjectInfo")) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "Name")) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, "Name", v)) {
					SetStatus(false, v);
					break;
				}
				metadata.SetProjectName(v);
			} else if (geo3dml::IsiEqual(localName, "Code")) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, "Code", v)) {
					SetStatus(false, v);
					break;
				}
				metadata.SetProjectCode(v);
			} else if (geo3dml::IsiEqual(localName, "StartDate")) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, "StartDate", v)) {
					SetStatus(false, v);
					break;
				}
				metadata.SetStartDate(v);
			} else if (geo3dml::IsiEqual(localName, "CompletedDate")) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, "CompletedDate", v)) {
					SetStatus(false, v);
					break;
				}
				metadata.SetCompleteDate(v);
			} else if (geo3dml::IsiEqual(localName, "Duration")) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, "Duration", v)) {
					SetStatus(false, v);
					break;
				}
                double duration = 0.0;
				if (!v.empty() && !XMLReaderHelper::ParseDouble(v, duration)) {
					SetStatus(false, XMLReaderHelper::FormatErrorMessageWithPosition(reader, "invalid duration: " + v));
					break;
				}
				metadata.SetDuration(duration);
			} else if (geo3dml::IsiEqual(localName, "Contractor")) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, "Contractor", v)) {
					SetStatus(false, v);
					break;
				}
				metadata.SetContractor(v);
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of ProjectInfo");
		SetStatus(false, err);
	}
	return IsOK();
}

bool XMLMetadataIO::WriteModelMetadataFragment(const geo3dml::ModelMetadata& metadata, SchemaVersion v, std::string& fragment) {
	std::ostringstream output;
	output << "<Metadata xmlns=\"" << Geo3DMLNamespaceURI(v)
		<< "\" xmlns:gmd=\"http://www.isotc211.org/2005/gmd\""
		<< " xmlns:gco=\"http://www.isotc211.org/2005/gco\">" << std::endl;
	WriteModelMetadataBody(metadata, output, v);
	output << "</Metadata>" << std::endl;
	fragment = output.str();
	return IsOK();
}

bool XMLMetadataIO::WriteProjectMetadataFragment(const geo3dml::ProjectMetadata& metadata, SchemaVersion v, std::string& fragment) {
	std::ostringstream output;
	output << "<Metadata xmlns=\"" << Geo3DMLNamespaceURI(v)
		<< "\" xmlns:gmd=\"http://www.isotc211.org/2005/gmd\""
		<< " xmlns:gco=\"http://www.isotc211.org/2005/gco\">" << std::endl;
	WriteProjectMetadataBody(metadata, output);
	output << "</Metadata>" << std::endl;
	fragment = output.str();
	return IsOK();
}

bool XMLMetadataIO::ReadModelMetadataFragment(const std::string& fragment, geo3dml::ModelMetadata& metadata) {
	return ReadFragment(fragment, true, metadata);
}

bool XMLMetadataIO::ReadProjectMetadataFragment(const std::string& fragment, geo3dml::ProjectMetadata& metadata) {
	return ReadFragment(fragment, false, metadata);
}

bool XMLMetadataIO::ReadFragment(const std::string& fragment, bool isModel, geo3dml::AbstractMetadata& metadata) {
	xmlTextReaderPtr reader = xmlReaderForMemory(fragment.c_str(), static_cast<int>(fragment.size()), nullptr, "UTF-8", XML_PARSE_NONET);
	if (reader == nullptr) {
		SetStatus(false, "无法创建元数据XML片段解析器");
		return false;
	}
	bool found = false;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		if (xmlTextReaderNodeType(reader) == XML_READER_TYPE_ELEMENT
			&& geo3dml::IsiEqual((const char*)xmlTextReaderConstLocalName(reader), "Metadata")) {
			found = true;
			break;
		}
		status = xmlTextReaderRead(reader);
	}
	if (found) {
		if (isModel) {
			geo3dml::ModelMetadata* modelMetadata = dynamic_cast<geo3dml::ModelMetadata*>(&metadata);
			if (modelMetadata != nullptr) {
				ReadModelMetadata(reader, *modelMetadata);
			} else {
				SetStatus(false, "元数据对象类型与模型元数据片段不匹配");
			}
		} else {
			geo3dml::ProjectMetadata* projectMetadata = dynamic_cast<geo3dml::ProjectMetadata*>(&metadata);
			if (projectMetadata != nullptr) {
				ReadProjectMetadata(reader, *projectMetadata);
			} else {
				SetStatus(false, "元数据对象类型与工程元数据片段不匹配");
			}
		}
	} else {
		SetStatus(false, "元数据XML片段缺少Metadata元素");
	}
	xmlTextReaderClose(reader);
	xmlFreeTextReader(reader);
	return IsOK();
}
