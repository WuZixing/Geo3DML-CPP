#include "XMLExport.h"
#include "Container.h"

#include <g3dsqlite/Reader.h>
#include <g3dxml/XMLIO.h>
#include <g3dxml/XMLWriter.h>
#include <geo3dml/Model.h>
#include <geo3dml/Project.h>
#include <memory>

namespace g3dsqlite {

	namespace {

		g3dxml::SchemaVersion DetectSchemaVersion(const std::string& gpkgFilePath) {
			Container container;
			if (!container.Open(gpkgFilePath, true)) {
				return g3dxml::Schema_2_x;
			}
			SQLiteStatement statement;
			if (!container.Connection().Prepare("SELECT geo3dml_schema_version FROM g3d_info LIMIT 1;", statement)
				|| statement.Step() != StepResult::Row || statement.IsColumnNull(0)) {
				return g3dxml::Schema_2_x;
			}
			g3dxml::SchemaVersion version = g3dxml::StringToSchemaVersion(statement.ColumnText(0));
			return version == g3dxml::Schema_Unknown ? g3dxml::Schema_2_x : version;
		}

	}

	bool ExportGeoPackageToXML(const std::string& gpkgFilePath, const std::string& xmlFilePath, std::string& errorMessage) {
		Reader reader;
		std::unique_ptr<geo3dml::Object> object(reader.LoadFile(gpkgFilePath, true));
		if (object == nullptr) {
			errorMessage = "读取GeoPackage失败：" + reader.Error();
			return false;
		}
		g3dxml::SchemaVersion schemaVersion = DetectSchemaVersion(gpkgFilePath);
		geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(object.get());
		geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object.get());
		g3dxml::XMLWriter xmlWriter;
		bool written = false;
		if (project != nullptr) {
			written = xmlWriter.Write(project, xmlFilePath, schemaVersion);
		} else if (model != nullptr) {
			written = xmlWriter.Write(model, xmlFilePath, schemaVersion);
		} else {
			errorMessage = "GeoPackage中无工程或模型对象";
			return false;
		}
		if (!written) {
			errorMessage = "写出XML失败：" + xmlWriter.Error();
			return false;
		}
		return true;
	}
}
