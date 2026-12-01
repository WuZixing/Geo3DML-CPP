// UTF-8编码
#pragma once

#include <g3dxml/XMLReaderHelper.h>
#include <g3dxml/XMLIO.h>

namespace g3dxml {

	class XMLModelReader : public XMLIO {
	public:
		/// Name of the model element.
		static const std::string Element;
		static bool IsModelElementName(const std::string& name);

	public:
		/// Constructor.
		/// @param factory the factory of Geo3DML objects. The factory object should be deallocated by the caller.
		XMLModelReader(geo3dml::ObjectFactory* factory);
		virtual ~XMLModelReader();

		geo3dml::Model* ReadModel(xmlTextReaderPtr reader);
		geo3dml::Model* LoadFromFile(const std::string& file);

	private:
		bool ReadMetadata(xmlTextReaderPtr reader, geo3dml::Model* model);
		bool ReadFeatureRelation(xmlTextReaderPtr reader, geo3dml::Model* model);
		bool ReadFeatureRelationContent(xmlTextReaderPtr reader, const std::string& relationElemTag, geo3dml::FeatureRelation* featureRelation);
		bool ReadSourceFeatureInRelation(xmlTextReaderPtr reader, geo3dml::FeatureRelation* featureRelation);
		bool ReadTargetFeaturesInRelation(xmlTextReaderPtr reader, geo3dml::FeatureRelation* featureRelation);

	private:
		static const std::string OldElement;
		static const std::string Element_Name;
		static const std::string Element_Type;
		static const std::string Element_FeatureRelation;
		static const std::string Element_Metadata;

	private:
		geo3dml::ObjectFactory* g3dFactory_;
	};
}