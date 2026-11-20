#include <g3dxml/XMLWriter.h>
#include <g3dxml/XMLFeatureClassWriter.h>
#include <g3dxml/XMLLayerWriter.h>
#include "Win32PathHelper.h"
#include "XMLFeatureRelationWriter.h"
#include <limits>
#include <set>

using namespace g3dxml;

namespace {
	std::string SanitizeFileName(const std::string& name) {
		std::string sanitized;
		for (char c : name) {
			if (c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\'
				|| c == '|' || c == '?' || c == '*' || static_cast<unsigned char>(c) < 32) {
				sanitized += '_';
			} else {
				sanitized += c;
			}
		}
		if (sanitized.empty()) {
			sanitized = "unnamed";
		}
		return sanitized;
	}

	std::string MakeUniqueFileName(const std::string& baseName, const std::string& suffix, std::set<std::string>& usedNames) {
		std::string candidate = baseName + suffix;
		int counter = 2;
		while (usedNames.find(candidate) != usedNames.end()) {
			candidate = baseName + "_" + std::to_string(counter) + suffix;
			++counter;
		}
		usedNames.insert(candidate);
		return candidate;
	}
}

XMLWriter::XMLWriter() :
	NS_xi("xmlns:xi=\"http://www.w3.org/2001/XInclude\""),
	NS_xsi("xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\""),
	NS_gml("xmlns:gml=\"http://www.opengis.net/gml/3.2\""),
	NS_swe("xmlns:swe=\"http://www.opengis.net/swe/2.0\""),
	NS_gco("xmlns:gco=\"http://www.isotc211.org/2005/gco\""),
	NS_gmd("xmlns:gmd=\"http://www.isotc211.org/2005/gmd\""),
	NS_xlink("xmlns:xlink=\"http://www.w3.org/1999/xlink\""),
	NS_gmlcov("xmlns:gmlcov=\"http://www.opengis.net/gmlcov/1.0\""),
	NS_ogc("xmlns:ogc=\"http://www.opengis.net/ogc\""),
	NS_se("xmlns:se=\"http://www.opengis.net/se\"") {
}

XMLWriter::~XMLWriter() {

}

bool XMLWriter::Write(geo3dml::Project* project, const std::string& xmlFilePath, SchemaVersion v) {
#if defined(_WIN32)
	char primaryPathSeperator = '\\';
	char secondaryPathSeperator = '/';	// Qt uses '/' as path seperator on windows.
#else
	char primaryPathSeperator = '/';
	char secondaryPathSeperator = '\\';
#endif
	size_t pos = xmlFilePath.find_last_of(primaryPathSeperator);
	if (pos == std::string::npos) {
		pos = xmlFilePath.find_last_of(secondaryPathSeperator);
	}
	if (pos != std::string::npos) {
		projectDirectory_ = xmlFilePath.substr(0, pos + 1);
	} else {
		projectDirectory_ = "";
	}
	std::ofstream xmlFile;
	OpenXMLFileForOutput(xmlFilePath, xmlFile);
	if (!IsOK()) {
		return false;
	}
	return Write(project, xmlFile, v);
}

bool XMLWriter::Write(geo3dml::Model* model, const std::string& xmlFilePath, SchemaVersion v) {
	std::ofstream xmlFile;
	OpenXMLFileForOutput(xmlFilePath, xmlFile);
	if (!IsOK()) {
		return false;
	}
	return Write(model, xmlFile, v);
}

bool XMLWriter::Write(geo3dml::Map* map, const std::string& xmlFilePath, SchemaVersion v) {
	std::ofstream xmlFile;
	OpenXMLFileForOutput(xmlFilePath, xmlFile);
	if (!IsOK()) {
		return false;
	}
	return Write(map, xmlFile, v);
}

bool XMLWriter::Write(geo3dml::Model* model, std::ostream& output, SchemaVersion v) {
	WriteXMLDeclaration(output);
	output << "<geo3dml:Geo3DModel " << NSGeo3DML(v) << " " << NSDefault(v) << std::endl
		<< NS_gml << std::endl
		<< NS_swe << std::endl
		<< NS_gco << std::endl
		<< NS_gmd << std::endl
		<< NS_xsi << std::endl
		<< NS_xlink << std::endl
		<< NS_gmlcov << std::endl
		<< SchemaLocation(v) << std::endl
		<< "ID=\"" << EscapeXMLAttribute(model->GetID()) << "\">" << std::endl;
	output << "<Name>" << EscapeXMLText(model->GetName()) << "</Name>" << std::endl;
	output << "<Type>" << geo3dml::Model::ModelTypeToName(model->GetType()) << "</Type>" << std::endl;
	const geo3dml::ModelMetadata& meta = model->GetMetadata();
	output << "<Metadata>" << std::endl;
	WriteContactOfMetadata(&meta, output);
	bool isDateTime = false;
	const std::string& dateStamp = meta.GetDateStamp(isDateTime);
	output << "<gmd:dateStamp>" << std::endl;
	if (isDateTime) {
		output << "<gco:DateTime>" << EscapeXMLText(dateStamp) << "</gco:DateTime>" << std::endl;
	} else {
		output << "<gco:Date>" << EscapeXMLText(dateStamp) << "</gco:Date>" << std::endl;
	}
	output << "</gmd:dateStamp>" << std::endl;
	output << "<Description>" << EscapeXMLText(meta.GetDescription()) << "</Description>" << std::endl
		<< "<Version>" << EscapeXMLText(meta.GetVersion()) << "</Version>" << std::endl
		<< "<SpatialReferenceSystem>" << std::endl
		<< "<CoordinateReferenceSystem>" << std::endl
		<< "<Identifier>" << EscapeXMLText(meta.GetCoordRefSysID()) << "</Identifier>" << std::endl
		<< "<Parameter>" << EscapeXMLText(meta.GetCoordRefSysParam()) << "</Parameter>" << std::endl
		<< "</CoordinateReferenceSystem>" << std::endl
		<< "<VerticalReferenceSystem>" << std::endl
		<< "<Category>" << EscapeXMLText(meta.GetVerticalRefSysCategory()) << "</Category>" << std::endl
		<< "<ReferenceSystem>" << EscapeXMLText(meta.GetVerticalRefSysValue()) << "</ReferenceSystem>" << std::endl
		<< "</VerticalReferenceSystem>" << std::endl
		<< "</SpatialReferenceSystem>" << std::endl
		<< "<ToolName>" << EscapeXMLText(meta.GetToolName()) << "</ToolName>" << std::endl
		<< "<ToolVersion>" << EscapeXMLText(meta.GetToolVersion()) << "</ToolVersion>" << std::endl;
	if (v != SchemaVersion::Schema_1_0) {
		output << "<TopicCategory>" << EscapeXMLText(meta.GetTopicCategory()) << "</TopicCategory>" << std::endl;
	}
	output << "</Metadata>" << std::endl;
	int featureClassNumber = model->GetFeatureClassCount();
	if (featureClassNumber > 0) {
		output << "<FeatureClasses>" << std::endl;
		for (int i = 0; i < featureClassNumber; ++i) {
			XMLFeatureClassWriter fcWriter;
			if (!fcWriter.Write(model->GetFeatureClassAt(i), output, v)) {
				SetStatus(false, fcWriter.Error());
				break;
			}
		}
		output << "</FeatureClasses>" << std::endl;
	}
	int relationNumber = model->GetFeatureRelationCount();
	if (relationNumber > 0) {
		output << "<FeatureRelationship>" << std::endl;
		XMLFeatureRelationWriter frWriter;
		for (int i = 0; i < relationNumber; ++i) {
			if (!frWriter.Write(model->GetFeatureRelation(i), output)) {
				SetStatus(false, frWriter.Error());
				break;
			}
		}
		output << "</FeatureRelationship>" << std::endl;
	}
	output << "</geo3dml:Geo3DModel>" << std::endl;
	return IsOK();
}

bool XMLWriter::Write(geo3dml::Project* project, std::ostream& output, SchemaVersion v) {
	WriteXMLDeclaration(output);
	output << "<geo3dml:Geo3DProject " << NSGeo3DML(v) << " " << NSDefault(v) << std::endl
		<< NS_xi << std::endl
		<< NS_xsi << std::endl
		<< SchemaLocation(v) << ">" << std::endl;
	output << "<Name>" << EscapeXMLText(project->GetName()) << "</Name>" << std::endl;
	const geo3dml::ProjectMetadata& meta = project->GetMetadata();
	if (v == SchemaVersion::Schema_1_0) {
		output << "<Description>" << EscapeXMLText(meta.GetDescription()) << "</Description>" << std::endl;
	} else {
		if (!meta.IsEmpty()) {
			output << "<Metadata>" << std::endl
				<< "<Description>" << EscapeXMLText(meta.GetDescription()) << "</Description>" << std::endl;
			if (!meta.IsProjectInfoEmpty()) {
				output << "<ProjectInfo>" << std::endl
					<< "<Name>" << EscapeXMLText(meta.GetProjectName()) << "</Name>" << std::endl
					<< "<Code>" << EscapeXMLText(meta.GetProjectCode()) << "</Code>" << std::endl
					<< "<StartDate>" << EscapeXMLText(meta.GetStartDate()) << "</StartDate>" << std::endl
					<< "<CompletedDate>" << EscapeXMLText(meta.GetCompleteDate()) << "</CompletedDate>" << std::endl
					<< "<Contractor>" << EscapeXMLText(meta.GetContractor()) << "</Contractor>" << std::endl
					<< "</ProjectInfo>" << std::endl;
			}
			WriteContactOfMetadata(&meta, output);
			output << "</Metadata>" << std::endl;
		}
	}
	std::set<std::string> usedFileNames;
	int modelNumber = project->GetModelCount();
	if (modelNumber > 0) {
		output << "<Models>" << std::endl;
		for (int m = 0; m < modelNumber; ++m) {
			geo3dml::Model* model = project->GetModelAt(m);
			std::string modelFileName = MakeUniqueFileName(SanitizeFileName(model->GetName()), "_model.xml", usedFileNames);
			std::ofstream modelFile;
			OpenXMLFileForOutput(projectDirectory_ + modelFileName, modelFile);
			if (IsOK()) {
				Write(model, modelFile, v);
			}
			output << "<Model>" << "<xi:include href=\"" << EscapeXMLAttribute(modelFileName) << "\" />" << "</Model>" << std::endl;
			if (!IsOK()) {
				break;
			}
		}
		output << "</Models>" << std::endl;
	}
	if (IsOK()) {
		int mapNumber = project->GetMapCount();
		if (mapNumber > 0) {
			output << "<Maps>" << std::endl;
			for (int m = 0; m < mapNumber; ++m) {
				geo3dml::Map* map = project->GetMapAt(m);
				std::string mapFileName = MakeUniqueFileName(SanitizeFileName(map->GetName()), "_map.xml", usedFileNames);
				std::ofstream mapFile;
				OpenXMLFileForOutput(projectDirectory_ + mapFileName, mapFile);
				if (IsOK()) {
					Write(map, mapFile, v);
				}
				output << "<Map>" << "<xi:include href=\"" << EscapeXMLAttribute(mapFileName) << "\" />" << "</Map>" << std::endl;
				if (!IsOK()) {
					break;
				}
			}
			output << "</Maps>" << std::endl;
		}
	}
	
	output << "</geo3dml:Geo3DProject>" << std::endl;
	return IsOK();
}

bool XMLWriter::Write(geo3dml::Map* map, std::ostream& output, SchemaVersion v) {
	WriteXMLDeclaration(output);
	output << "<geo3dml:Geo3DMap " << NSGeo3DML(v) << " " << NSDefault(v) << std::endl
		<< NS_gml << std::endl
		<< NS_xlink << std::endl
		<< NS_ogc << std::endl
		<< NS_se << std::endl
		<< NS_xsi << std::endl
		<< SchemaLocation(v) << std::endl
		<< "ID=\"" << EscapeXMLAttribute(map->GetID()) << "\">" << std::endl;
	output << "<Name>" << EscapeXMLText(map->GetName()) << "</Name>" << std::endl
		<< "<Description>" << EscapeXMLText(map->GetDescription()) << "</Description>" << std::endl;
	int layerNumber = map->GetLayerCount();
	if (layerNumber > 0) {
		output << "<Layers>" << std::endl;
		for (int i = 0; i < layerNumber; ++i) {
			geo3dml::Layer* layer = map->GetLayerAt(i);
			XMLLayerWriter layerWriter;
			if (!layerWriter.Write(layer, output, v)) {
				SetStatus(false, layerWriter.Error());
				break;
			}
		}
		output << "</Layers>" << std::endl;
	}
	output << "</geo3dml:Geo3DMap>" << std::endl;
	return IsOK();
}

void XMLWriter::WriteContactOfMetadata(const geo3dml::AbstractMetadata* metadata, std::ostream& output) {
	if (metadata->IsContactEmpty()) {
		return;
	}
	output << "<gmd:contact>" << std::endl
		<< "<gmd:CI_ResponsibleParty>" << std::endl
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
		<< "</gmd:CI_ResponsibleParty>" << std::endl
		<< "</gmd:contact>" << std::endl;
}

void XMLWriter::WriteXMLDeclaration(std::ostream& output) {
	output << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>" << std::endl;
}

std::string XMLWriter::RawNameSpaceBase(SchemaVersion v) const {
	switch (v) {
	case Schema_1_0:
		return "http://www.cgs.gov.cn/geo3dml";
	case Schema_2_x:
		return "http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x";
	default:
		return "http://www.iheg.cgs.gov.cn/Standard/geo3dml";
	}
}

std::string XMLWriter::NSGeo3DML(SchemaVersion v) const {
	return std::string("xmlns:geo3dml=\"") + RawNameSpaceBase(v) + "\"";
}

std::string XMLWriter::NSDefault(SchemaVersion v) const {
	return std::string("xmlns=\"") + RawNameSpaceBase(v) + "\"";
}

std::string XMLWriter::SchemaLocation(SchemaVersion v) const {
	std::string prefix = std::string("xsi:schemaLocation=\"") + RawNameSpaceBase(v);
	return prefix + " Geo3DML.xsd\"";
}

void XMLWriter::OpenXMLFileForOutput(const std::string& xmlFilePath, std::ofstream& xmlFile) {
#if defined(_WIN32)
	wchar_t* wPath = Win32UTF8ToWChar(xmlFilePath.c_str());
	if (wPath != NULL) {
		xmlFile.open(wPath);
		std::free(wPath);
	} else {
		xmlFile.open(xmlFilePath);
	}
#else
	xmlFile.open(xmlFilePath);
#endif
	if (!xmlFile.is_open()) {
		SetStatus(false, "failed to open file for output: " + xmlFilePath);
		return;
	}
	xmlFile.imbue(std::locale::classic());
	xmlFile.unsetf(std::ios_base::floatfield);
	xmlFile.precision(std::numeric_limits<double>::max_digits10);
}