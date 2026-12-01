// UTF-8编码
#pragma once

#include <geo3dml/ModelMetadata.h>
#include <geo3dml/ProjectMetadata.h>
#include <g3dxml/XMLIO.h>
#include <ostream>
#include <string>

/// libxml2 读取器类型的前置声明，避免在公共头中暴露 libxml/xmlreader.h。
/// 实现文件需自行包含 libxml/xmlreader.h 以获得完整定义。
typedef struct _xmlTextReader xmlTextReader;
typedef xmlTextReader* xmlTextReaderPtr;

namespace g3dxml {

	/// @brief Geo3DML元数据的XML读写。
	/// 元素结构与XMLWriter/XMLModelReader/XMLProjectReader的元数据读写保持一致，
	/// 供完整XML文档读写与GeoPackage元数据XML片段（gpkg_metadata）读写复用。
	class XMLMetadataIO : public XMLIO {
	public:
		/// @name 元数据元素读写。写出完整的Metadata元素（不带命名空间声明）；
		/// 读取时要求reader位于Metadata起始元素，返回时reader位于Metadata结束元素。
		///@{
		bool WriteModelMetadata(const geo3dml::ModelMetadata& metadata, std::ostream& output, SchemaVersion v);
		bool WriteProjectMetadata(const geo3dml::ProjectMetadata& metadata, std::ostream& output, SchemaVersion v);
		bool ReadModelMetadata(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata);
		bool ReadProjectMetadata(xmlTextReaderPtr reader, geo3dml::ProjectMetadata& metadata);
		///@}

		/// @name 独立XML片段读写。片段为带命名空间声明的Metadata元素，可脱离完整XML文档解析。
		///@{
		bool WriteModelMetadataFragment(const geo3dml::ModelMetadata& metadata, SchemaVersion v, std::string& fragment);
		bool WriteProjectMetadataFragment(const geo3dml::ProjectMetadata& metadata, SchemaVersion v, std::string& fragment);
		bool ReadModelMetadataFragment(const std::string& fragment, geo3dml::ModelMetadata& metadata);
		bool ReadProjectMetadataFragment(const std::string& fragment, geo3dml::ProjectMetadata& metadata);
		///@}

	private:
		void WriteModelMetadataBody(const geo3dml::ModelMetadata& metadata, std::ostream& output, SchemaVersion v);
		void WriteProjectMetadataBody(const geo3dml::ProjectMetadata& metadata, std::ostream& output);
		void WriteContact(const geo3dml::AbstractMetadata* metadata, std::ostream& output);
		bool ReadContact(xmlTextReaderPtr reader, geo3dml::AbstractMetadata& metadata);
		std::string ReadCharacterString(xmlTextReaderPtr reader, const std::string& parentNode);
		bool ReadDateStamp(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata);
		bool ReadSpatialReferenceSystem(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata);
		bool ReadCoordinateReferenceSystem(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata);
		bool ReadVerticalReferenceSystem(xmlTextReaderPtr reader, geo3dml::ModelMetadata& metadata);
		bool ReadProjectInfo(xmlTextReaderPtr reader, geo3dml::ProjectMetadata& metadata);
		bool ReadFragment(const std::string& fragment, bool isModel, geo3dml::AbstractMetadata& metadata);
	};
}
