#include "XMLExport.h"
#include "Container.h"
#include "StyleStore.h"

#include <g3dsqlite/Reader.h>
#include <g3dxml/XMLIO.h>
#include <g3dxml/XMLWriter.h>
#include <geo3dml/LineSymbolizer.h>
#include <geo3dml/Map.h>
#include <geo3dml/PointSymbolizer.h>
#include <geo3dml/Project.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <filesystem>
#include <map>
#include <memory>

namespace g3dsqlite {

	namespace {

		const char* const TextureURIPrefix = "gpkg-texture:";

		void RestoreTextureURI(geo3dml::Texture& texture, const std::map<std::string, std::string>& textureFiles) {
			const std::string& uri = texture.GetImageURI();
			if (uri.compare(0, 13, TextureURIPrefix) != 0) {
				return;
			}
			auto it = textureFiles.find(uri.substr(13));
			if (it != textureFiles.end()) {
				texture.SetImageURI(it->second);
			}
		}

		void RestoreMaterialTextures(geo3dml::PBRMaterial& material, const std::map<std::string, std::string>& textureFiles) {
			geo3dml::Texture base = material.GetBaseTexture();
			RestoreTextureURI(base, textureFiles);
			material.SetBaseTexture(base);
			geo3dml::Texture normal = material.GetNormalTexture();
			RestoreTextureURI(normal, textureFiles);
			material.SetNormalTexture(normal);
			geo3dml::Texture occlusion = material.GetOcclusionTexture();
			RestoreTextureURI(occlusion, textureFiles);
			material.SetOcclusionTexture(occlusion);
		}

		void RestoreSymbolizerTextures(geo3dml::Symbolizer* symbolizer, const std::map<std::string, std::string>& textureFiles) {
			if (symbolizer == nullptr) {
				return;
			}
			if (geo3dml::PointSymbolizer* pointSym = dynamic_cast<geo3dml::PointSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial material = pointSym->GetMaterial();
				RestoreMaterialTextures(material, textureFiles);
				pointSym->SetMaterial(material);
			} else if (geo3dml::LineSymbolizer* lineSym = dynamic_cast<geo3dml::LineSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial material = lineSym->GetMaterial();
				RestoreMaterialTextures(material, textureFiles);
				lineSym->SetMaterial(material);
			} else if (geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial front = surfaceSym->GetFrontMaterial();
				RestoreMaterialTextures(front, textureFiles);
				surfaceSym->SetFrontMaterial(front);
				if (surfaceSym->IsBackRenderEnabled()) {
					geo3dml::PBRMaterial back = surfaceSym->GetBackMaterial();
					RestoreMaterialTextures(back, textureFiles);
					surfaceSym->SetBackMaterial(back);
				}
				if (surfaceSym->IsVertexRenderEnabled()) {
					RestoreSymbolizerTextures(surfaceSym->GetVertexSymbolizer(), textureFiles);
				}
				if (surfaceSym->IsFrameRenderEnabled()) {
					RestoreSymbolizerTextures(surfaceSym->GetFrameSymbolizer(), textureFiles);
				}
			}
		}

		void RestoreProjectTextures(geo3dml::Project* project, const std::map<std::string, std::string>& textureFiles) {
			int mapCount = project->GetMapCount();
			for (int m = 0; m < mapCount; ++m) {
				geo3dml::Map* map = project->GetMapAt(m);
				int layerCount = map->GetLayerCount();
				for (int l = 0; l < layerCount; ++l) {
					geo3dml::Layer* layer = map->GetLayerAt(l);
					int styleCount = layer->GetStyleCount();
					for (int s = 0; s < styleCount; ++s) {
						geo3dml::Style* style = layer->GetStyleAt(s);
						int ruleCount = style->GetRuleCount();
						for (int r = 0; r < ruleCount; ++r) {
							RestoreSymbolizerTextures(style->GetRuleAt(r)->GetSymbolizer(), textureFiles);
						}
					}
				}
			}
		}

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
		std::unique_ptr<geo3dml::Object> object(reader.LoadFile(gpkgFilePath));
		if (object == nullptr) {
			errorMessage = "读取GeoPackage失败：" + reader.Error();
			return false;
		}
		g3dxml::SchemaVersion schemaVersion = DetectSchemaVersion(gpkgFilePath);
		std::filesystem::path xmlPath(xmlFilePath);
		std::string outputDirectory = xmlPath.parent_path().string();
		if (outputDirectory.empty()) {
			outputDirectory = ".";
		}
		std::map<std::string, std::string> textureFiles;
		{
			Container container;
			if (!container.Open(gpkgFilePath, true)) {
				errorMessage = "打开GeoPackage失败：" + container.Error();
				return false;
			}
			StyleStore styles(container);
			std::vector<TextureExportInfo> exports;
			if (!styles.ExportTextures(outputDirectory, exports)) {
				errorMessage = "导出纹理失败：" + styles.Error();
				return false;
			}
			for (const TextureExportInfo& info : exports) {
				textureFiles[info.g3dId] = info.fileName;
			}
		}
		geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(object.get());
		geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object.get());
		g3dxml::XMLWriter xmlWriter;
		bool written = false;
		if (project != nullptr) {
			RestoreProjectTextures(project, textureFiles);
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
