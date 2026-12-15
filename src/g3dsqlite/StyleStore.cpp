#include "StyleStore.h"
#include "FeatureTableManager.h"

#include <geo3dml/FeatureTypeStyle.h>
#include <geo3dml/GeoDiscreteCoverageSymbolizer.h>
#include <geo3dml/LineSymbolizer.h>
#include <geo3dml/PBRMaterial.h>
#include <geo3dml/PointSymbolizer.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/Texture.h>
#include <geo3dml/ImageDataURI.h>
#include <g3dxml/XMLStyleIO.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>

namespace g3dsqlite {

	namespace {

		const char* const StyleSchemaSQL = R"SQL(
CREATE TABLE IF NOT EXISTS g3d_style (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  style_xml BLOB NOT NULL
);
CREATE TABLE IF NOT EXISTS g3d_layer_style (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  layer_g3d_id TEXT NOT NULL REFERENCES g3d_layer(g3d_id),
  style_g3d_id TEXT NOT NULL REFERENCES g3d_style(g3d_id),
  ordinal INTEGER NOT NULL,
  UNIQUE(layer_g3d_id, ordinal)
);
CREATE TABLE IF NOT EXISTS g3d_texture (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  data BLOB NOT NULL DEFAULT x'',
  content_type TEXT NOT NULL,
  width INTEGER,
  height INTEGER,
  wrap_mode TEXT,
  border_color TEXT,
  gb_code TEXT,
  gb_stroke_color TEXT,
  gb_fill_color TEXT,
  original_uri TEXT
);
CREATE TABLE IF NOT EXISTS g3d_style_texture (
  base_id INTEGER NOT NULL REFERENCES g3d_style(id),
  related_id INTEGER NOT NULL REFERENCES g3d_texture(id),
  UNIQUE(base_id, related_id)
);
CREATE TABLE IF NOT EXISTS gpkgext_relations (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  base_table_name TEXT NOT NULL,
  base_primary_column TEXT NOT NULL DEFAULT 'id',
  related_table_name TEXT NOT NULL,
  related_primary_column TEXT NOT NULL DEFAULT 'id',
  relation_name TEXT NOT NULL,
  mapping_table_name TEXT NOT NULL UNIQUE
);
CREATE TABLE IF NOT EXISTS g3d_scene_style (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  project_g3d_id TEXT NOT NULL UNIQUE REFERENCES g3d_project(g3d_id),
  background_color TEXT
);
CREATE TABLE IF NOT EXISTS g3d_light (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  project_g3d_id TEXT NOT NULL REFERENCES g3d_project(g3d_id),
  ordinal INTEGER NOT NULL,
  is_on INTEGER NOT NULL DEFAULT 1,
  light_type TEXT NOT NULL,
  pos_x DOUBLE, pos_y DOUBLE, pos_z DOUBLE,
  focal_x DOUBLE, focal_y DOUBLE, focal_z DOUBLE,
  intensity DOUBLE,
  ambient_color TEXT,
  diffuse_color TEXT,
  specular_color TEXT,
  UNIQUE(project_g3d_id, ordinal)
);
)SQL";

		const char HexDigits[] = "0123456789ABCDEF";

		std::string ColorToHex(const geo3dml::Color& color) {
			unsigned char components[4] = { color.r(), color.g(), color.b(), color.a() };
			std::string hex = "#";
			for (unsigned char component : components) {
				hex.push_back(HexDigits[component >> 4]);
				hex.push_back(HexDigits[component & 0x0F]);
			}
			return hex;
		}

		bool ColorFromHex(const std::string& hex, geo3dml::Color& color) {
			if (hex.size() != 9 || hex[0] != '#') {
				return false;
			}
			unsigned char components[4] = { 0, 0, 0, 0 };
			for (int i = 0; i < 4; ++i) {
				int high = 0, low = 0;
				char hc = hex[1 + i * 2];
				char lc = hex[2 + i * 2];
				if (hc >= '0' && hc <= '9') high = hc - '0';
				else if (hc >= 'A' && hc <= 'F') high = hc - 'A' + 10;
				else if (hc >= 'a' && hc <= 'f') high = hc - 'a' + 10;
				else return false;
				if (lc >= '0' && lc <= '9') low = lc - '0';
				else if (lc >= 'A' && lc <= 'F') low = lc - 'A' + 10;
				else if (lc >= 'a' && lc <= 'f') low = lc - 'a' + 10;
				else return false;
				components[i] = static_cast<unsigned char>((high << 4) | low);
			}
			color = geo3dml::Color(components[0], components[1], components[2], components[3]);
			return true;
		}

		std::string WrapModeToName(geo3dml::Texture::WrapMode mode) {
			switch (mode) {
			case geo3dml::Texture::WrapMode::Repeat:
				return "Repeat";
			case geo3dml::Texture::WrapMode::MirrorRepeat:
				return "MirrorRepeat";
			case geo3dml::Texture::WrapMode::ClampToEdge:
				return "ClampToEdge";
			case geo3dml::Texture::WrapMode::ClampToBorder:
				return "ClampToBorder";
			default:
				return "Default";
			}
		}

		geo3dml::Texture::WrapMode NameToWrapMode(const std::string& name) {
			if (name == "Repeat") return geo3dml::Texture::WrapMode::Repeat;
			if (name == "MirrorRepeat") return geo3dml::Texture::WrapMode::MirrorRepeat;
			if (name == "ClampToEdge") return geo3dml::Texture::WrapMode::ClampToEdge;
			if (name == "ClampToBorder") return geo3dml::Texture::WrapMode::ClampToBorder;
			return geo3dml::Texture::WrapMode::Default;
		}

		std::string LightTypeToName(geo3dml::Light::Type type) {
			switch (type) {
			case geo3dml::Light::Light_Head:
				return "Head";
			case geo3dml::Light::Light_Camera:
				return "Camera";
			case geo3dml::Light::Light_Scene:
				return "Scene";
			case geo3dml::Light::Light_DirectionalLight:
				return "DirectionalLight";
			case geo3dml::Light::Light_PointLight:
				return "PointLight";
			case geo3dml::Light::Light_SpotLight:
				return "SpotLight";
			default:
				return "Head";
			}
		}

		std::string TextureCacheKey(const std::string& uri) {
			return "image:" + std::to_string(std::hash<std::string>{}(uri));
		}

		std::string ExtensionFromContentType(const std::string& contentType) {
			if (contentType == "image/png") return ".png";
			if (contentType == "image/jpeg") return ".jpg";
			if (contentType == "image/gif") return ".gif";
			if (contentType == "image/bmp") return ".bmp";
			if (contentType == "image/tiff") return ".tif";
			return ".bin";
		}

		void VisitMaterialTextures(geo3dml::PBRMaterial& material, const std::function<void(geo3dml::Texture&)>& visit) {
			if (material.GetBaseTexture().IsValid()) {
				geo3dml::Texture texture = material.GetBaseTexture();
				visit(texture);
				material.SetBaseTexture(texture);
			}
			if (material.GetNormalTexture().IsValid()) {
				geo3dml::Texture texture = material.GetNormalTexture();
				visit(texture);
				material.SetNormalTexture(texture);
			}
			if (material.GetOcclusionTexture().IsValid()) {
				geo3dml::Texture texture = material.GetOcclusionTexture();
				visit(texture);
				material.SetOcclusionTexture(texture);
			}
		}

		void VisitSymbolizerTextures(geo3dml::Symbolizer* symbolizer, const std::function<void(geo3dml::Texture&)>& visit) {
			if (symbolizer == nullptr) {
				return;
			}
			if (geo3dml::PointSymbolizer* pointSym = dynamic_cast<geo3dml::PointSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial material = pointSym->GetMaterial();
				VisitMaterialTextures(material, visit);
				pointSym->SetMaterial(material);
			} else if (geo3dml::LineSymbolizer* lineSym = dynamic_cast<geo3dml::LineSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial material = lineSym->GetMaterial();
				VisitMaterialTextures(material, visit);
				lineSym->SetMaterial(material);
			} else if (geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial front = surfaceSym->GetFrontMaterial();
				VisitMaterialTextures(front, visit);
				surfaceSym->SetFrontMaterial(front);
				if (surfaceSym->IsBackRenderEnabled()) {
					geo3dml::PBRMaterial back = surfaceSym->GetBackMaterial();
					VisitMaterialTextures(back, visit);
					surfaceSym->SetBackMaterial(back);
				}
				if (surfaceSym->IsVertexRenderEnabled()) {
					VisitSymbolizerTextures(surfaceSym->GetVertexSymbolizer(), visit);
				}
				if (surfaceSym->IsFrameRenderEnabled()) {
					VisitSymbolizerTextures(surfaceSym->GetFrameSymbolizer(), visit);
				}
			}
		}

		void VisitStyleTextures(geo3dml::Style* style, const std::function<void(geo3dml::Texture&)>& visit) {
			int ruleCount = style->GetRuleCount();
			for (int i = 0; i < ruleCount; ++i) {
				VisitSymbolizerTextures(style->GetRuleAt(i)->GetSymbolizer(), visit);
			}
		}

		bool BindTextOrNull(SQLiteStatement& statement, int index, const std::string& value) {
			return value.empty() ? statement.BindNull(index) : statement.BindText(index, value);
		}

		std::string ColumnTextOrEmpty(const SQLiteStatement& statement, int index) {
			return statement.IsColumnNull(index) ? std::string() : statement.ColumnText(index);
		}

	}

	StyleStore::StyleStore(Container& container) : container_(container) {
	}

	bool StyleStore::EnsureSchema() {
		SetStatus(true);
		FeatureTableManager fieldManager(container_);
		if (!fieldManager.EnsureSchema()) {
			SetStatus(false, "创建字段语义表失败：" + fieldManager.Error());
			return false;
		}
		if (!container_.Connection().Execute(StyleSchemaSQL)) {
			SetStatus(false, "创建样式与纹理表失败：" + container_.Connection().Error());
			return false;
		}
		const char* extensionTables[] = { "g3d_style", "g3d_layer_style", "g3d_texture", "g3d_scene_style", "g3d_light" };
		for (const char* tableName : extensionTables) {
			if (!container_.IsExtensionRegistered(tableName, "", Container::ExtensionName)) {
				if (!container_.RegisterExtension(tableName, "", Container::ExtensionName, "read-write", Container::ExtensionDefinitionURI)) {
					SetStatus(false, "登记样式表扩展失败：" + container_.Error());
					return false;
				}
			}
		}
		const char* rteTables[] = { "gpkgext_relations", "g3d_style_texture" };
		for (const char* tableName : rteTables) {
			if (!container_.IsExtensionRegistered(tableName, "", "related_tables")) {
				if (!container_.RegisterExtension(tableName, "", "related_tables", "read-write", Container::RelatedTablesExtensionDefinitionURI)) {
					SetStatus(false, "登记RTE扩展失败：" + container_.Error());
					return false;
				}
			}
		}
		const char* attributeTables[] = { "g3d_style", "g3d_texture" };
		for (const char* tableName : attributeTables) {
			SQLiteStatement statement;
			if (!container_.Connection().Prepare("INSERT OR IGNORE INTO gpkg_contents (table_name, data_type, identifier, description) VALUES (?, 'attributes', ?, ?);", statement)) {
				SetStatus(false, "预编译contents登记语句失败：" + container_.Connection().Error());
				return false;
			}
			std::string description = std::string("Geo3DML ") + (std::string(tableName) == "g3d_style" ? "样式" : "纹理");
			if (!statement.BindText(1, tableName) || !statement.BindText(2, tableName) || !statement.BindText(3, description)
				|| statement.Step() != StepResult::Done) {
				SetStatus(false, "登记样式/纹理contents失败：" + statement.Error());
				return false;
			}
		}
		if (!container_.Connection().Execute("INSERT OR IGNORE INTO gpkgext_relations (base_table_name, related_table_name, relation_name, mapping_table_name) VALUES ('g3d_style', 'g3d_texture', 'media', 'g3d_style_texture');")) {
			SetStatus(false, "登记RTE媒体关系失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.Connection().Execute("INSERT OR IGNORE INTO gpkg_data_columns (table_name, column_name, name, mime_type) VALUES ('g3d_style', 'style_xml', 'style_xml', 'application/xml');")) {
			SetStatus(false, "登记style_xml媒体类型失败：" + container_.Connection().Error());
			return false;
		}
		return true;
	}

	bool StyleStore::EmbedTexture(const geo3dml::Texture& texture, const std::string& sourceDirectory,
		std::string& textureG3dId, std::int64_t& textureRowId) {
		std::string cacheKey;
		std::string data;
		std::string contentType;
		std::string originalUri;
		std::string gbCode, gbStrokeColor, gbFillColor;
		if (!texture.IsImageEmpty()) {
			originalUri = texture.GetImageURI();
			cacheKey = TextureCacheKey(originalUri);
			auto cached = textureCache_.find(cacheKey);
			if (cached != textureCache_.end()) {
				textureG3dId = cached->second.first;
				textureRowId = cached->second.second;
				return true;
			}
			if (geo3dml::ImageDataURI::IsRemote(originalUri)) {
				contentType = texture.GetImageMime().empty() ? std::string("application/octet-stream") : texture.GetImageMime();
			} else if (geo3dml::ImageDataURI::IsDataURI(originalUri)) {
				std::string mime;
				if (!geo3dml::ImageDataURI::Parse(originalUri, mime, data)) {
					SetStatus(false, "纹理data URI解析失败");
					return false;
				}
				contentType = mime.empty() ? (texture.GetImageMime().empty() ? std::string("application/octet-stream") : texture.GetImageMime()) : mime;
			} else {
				std::filesystem::path imagePath(originalUri);
				if (!std::filesystem::exists(imagePath) && !imagePath.is_absolute() && !sourceDirectory.empty()) {
					imagePath = std::filesystem::path(sourceDirectory) / imagePath;
				}
				std::ifstream imageFile(imagePath, std::ios::binary);
				if (!imageFile.is_open()) {
					SetStatus(false, "纹理图片读取失败：" + imagePath.string());
					return false;
				}
				data.assign(std::istreambuf_iterator<char>(imageFile), std::istreambuf_iterator<char>());
				contentType = texture.GetImageMime().empty() ? geo3dml::ImageDataURI::MimeTypeFromExtension(originalUri) : texture.GetImageMime();
			}
		} else if (!texture.IsGBSymbolEmpty()) {
			const geo3dml::GBSymbol& symbol = texture.GetGBSymbol();
			gbCode = symbol.GetCode();
			gbStrokeColor = ColorToHex(symbol.GetStrokeColor());
			gbFillColor = ColorToHex(symbol.GetFillColor());
			cacheKey = "gb:" + gbCode + ":" + gbStrokeColor + ":" + gbFillColor;
			auto cached = textureCache_.find(cacheKey);
			if (cached != textureCache_.end()) {
				textureG3dId = cached->second.first;
				textureRowId = cached->second.second;
				return true;
			}
			contentType = "application/x-gb-symbol";
		} else {
			SetStatus(false, "纹理既无图片也无国标图例符号");
			return false;
		}
		textureG3dId = geo3dml::Object::NewID();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_texture (g3d_id, data, content_type, wrap_mode, border_color, gb_code, gb_stroke_color, gb_fill_color, original_uri) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_texture插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, textureG3dId)
			&& statement.BindBlob(2, data.data(), static_cast<int>(data.size()))
			&& statement.BindText(3, contentType)
			&& statement.BindText(4, WrapModeToName(texture.GetWrapMode()))
			&& statement.BindText(5, ColorToHex(texture.GetBorderColor()))
			&& BindTextOrNull(statement, 6, gbCode)
			&& BindTextOrNull(statement, 7, gbStrokeColor)
			&& BindTextOrNull(statement, 8, gbFillColor)
			&& BindTextOrNull(statement, 9, originalUri);
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入纹理失败：" + statement.Error());
			return false;
		}
		textureRowId = container_.Connection().LastInsertRowId();
		textureCache_[cacheKey] = { textureG3dId, textureRowId };
		return true;
	}

	bool StyleStore::WriteStyle(geo3dml::Style* style, g3dxml::SchemaVersion schemaVersion,
		const std::string& sourceDirectory, std::int64_t& styleRowId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		if (style == nullptr) {
			SetStatus(false, "样式对象为空");
			return false;
		}
		std::vector<std::pair<std::string, std::int64_t>> embeddedTextures;
		std::map<std::string, std::string> idToOriginalUri;
		auto restoreUri = [&](geo3dml::Texture& texture) {
			if (texture.IsImageEmpty()) {
				return;
			}
			const std::string& uri = texture.GetImageURI();
			if (uri.compare(0, 13, "gpkg-texture:") == 0) {
				auto it = idToOriginalUri.find(uri.substr(13));
				if (it != idToOriginalUri.end()) {
					texture.SetImageURI(it->second);
				}
			}
		};
		bool embedOK = true;
		std::string embedError;
		VisitStyleTextures(style, [&](geo3dml::Texture& texture) {
			if (!embedOK) {
				return;
			}
			std::string textureG3dId;
			std::int64_t textureRowId = 0;
			if (!EmbedTexture(texture, sourceDirectory, textureG3dId, textureRowId)) {
				embedOK = false;
				embedError = Error();
				return;
			}
			embeddedTextures.emplace_back(textureG3dId, textureRowId);
			if (!texture.IsImageEmpty()) {
				idToOriginalUri[textureG3dId] = texture.GetImageURI();
				texture.SetImageURI("gpkg-texture:" + textureG3dId);
			}
		});
		if (!embedOK) {
			VisitStyleTextures(style, restoreUri);
			SetStatus(false, embedError);
			return false;
		}
		g3dxml::XMLStyleIO styleIO;
		std::string fragment;
		if (!styleIO.WriteStyleFragment(style, schemaVersion, fragment)) {
			VisitStyleTextures(style, restoreUri);
			SetStatus(false, "生成样式XML片段失败：" + styleIO.Error());
			return false;
		}
		VisitStyleTextures(style, restoreUri);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_style (g3d_id, name, style_xml) VALUES (?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_style插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, style->GetID())
			&& BindTextOrNull(statement, 2, style->GetName())
			&& statement.BindBlob(3, fragment.data(), static_cast<int>(fragment.size()));
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入样式失败：" + statement.Error());
			return false;
		}
		styleRowId = container_.Connection().LastInsertRowId();
		std::set<std::int64_t> mappedTextures;
		for (const auto& embedded : embeddedTextures) {
			if (mappedTextures.insert(embedded.second).second) {
				SQLiteStatement mappingStatement;
				if (!container_.Connection().Prepare("INSERT OR IGNORE INTO g3d_style_texture (base_id, related_id) VALUES (?, ?);", mappingStatement)) {
					SetStatus(false, "预编译样式-纹理映射插入语句失败：" + container_.Connection().Error());
					return false;
				}
				if (!mappingStatement.BindInt64(1, styleRowId) || !mappingStatement.BindInt64(2, embedded.second)
					|| mappingStatement.Step() != StepResult::Done) {
					SetStatus(false, "写入样式-纹理映射失败：" + mappingStatement.Error());
					return false;
				}
			}
		}
		return true;
	}

	bool StyleStore::BindLayerStyle(const std::string& layerG3dId, const std::string& styleG3dId, int ordinal) {
		SetStatus(true);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_layer_style (layer_g3d_id, style_g3d_id, ordinal) VALUES (?, ?, ?);", statement)) {
			SetStatus(false, "预编译图层-样式绑定插入语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, layerG3dId) || !statement.BindText(2, styleG3dId) || !statement.BindInt(3, ordinal)
			|| statement.Step() != StepResult::Done) {
			SetStatus(false, "写入图层-样式绑定失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool StyleStore::WriteSceneStyle(const std::string& projectG3dId, const geo3dml::SceneStyle& sceneStyle) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		int lightCount = sceneStyle.GetLightCount();
		if (lightCount > 8) {
			SetStatus(false, "光源数目超过上限8");
			return false;
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_scene_style (project_g3d_id, background_color) VALUES (?, ?);", statement)) {
			SetStatus(false, "预编译场景样式插入语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, projectG3dId) || !statement.BindText(2, ColorToHex(sceneStyle.GetBackgroundColor()))
			|| statement.Step() != StepResult::Done) {
			SetStatus(false, "写入场景样式失败：" + statement.Error());
			return false;
		}
		SQLiteStatement lightStatement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_light (project_g3d_id, ordinal, is_on, light_type, pos_x, pos_y, pos_z, focal_x, focal_y, focal_z, intensity, ambient_color, diffuse_color, specular_color) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);", lightStatement)) {
			SetStatus(false, "预编译光源插入语句失败：" + container_.Connection().Error());
			return false;
		}
		for (int i = 0; i < lightCount; ++i) {
			geo3dml::Light light = sceneStyle.GetLightAt(i);
			double px = 0, py = 0, pz = 0, fx = 0, fy = 0, fz = 0;
			light.GetPosition(px, py, pz);
			light.GetFocalPosition(fx, fy, fz);
			if (!lightStatement.Reset()
				|| !lightStatement.BindText(1, projectG3dId) || !lightStatement.BindInt(2, i)
				|| !lightStatement.BindInt(3, light.IsOn() ? 1 : 0)
				|| !lightStatement.BindText(4, LightTypeToName(light.GetType()))
				|| !lightStatement.BindDouble(5, px) || !lightStatement.BindDouble(6, py) || !lightStatement.BindDouble(7, pz)
				|| !lightStatement.BindDouble(8, fx) || !lightStatement.BindDouble(9, fy) || !lightStatement.BindDouble(10, fz)
				|| !lightStatement.BindDouble(11, light.GetIntensity())
				|| !lightStatement.BindText(12, ColorToHex(light.GetAmbientColor()))
				|| !lightStatement.BindText(13, ColorToHex(light.GetDiffuseColor()))
				|| !lightStatement.BindText(14, ColorToHex(light.GetSpecularColor()))
				|| lightStatement.Step() != StepResult::Done) {
				SetStatus(false, "写入光源失败：" + lightStatement.Error());
				return false;
			}
		}
		return true;
	}

	bool StyleStore::ReadStyleXML(std::int64_t styleRowId, std::string& xml) {
		SetStatus(true);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT style_xml FROM g3d_style WHERE id = ?;", statement)) {
			SetStatus(false, "预编译样式查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt64(1, styleRowId)) {
			SetStatus(false, "绑定样式查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step != StepResult::Row) {
			SetStatus(false, step == StepResult::Done ? "样式行不存在" : "查询样式失败：" + statement.Error());
			return false;
		}
		int size = 0;
		const void* data = statement.ColumnBlob(0, size);
		xml.assign(static_cast<const char*>(data), static_cast<size_t>(size));
		return true;
	}

	geo3dml::Style* StyleStore::ReadStyle(std::int64_t styleRowId, geo3dml::ObjectFactory* factory) {
		SetStatus(true);
		std::string xml;
		if (!ReadStyleXML(styleRowId, xml)) {
			return nullptr;
		}
		g3dxml::XMLStyleIO styleIO;
		geo3dml::Style* style = styleIO.ReadStyleFragment(xml, factory);
		if (style == nullptr) {
			SetStatus(false, "解析样式XML片段失败：" + styleIO.Error());
		}
		return style;
	}

	bool StyleStore::ListLayerStyles(const std::string& layerG3dId, std::vector<LayerStyleRecord>& records) {
		SetStatus(true);
		records.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT s.id, s.g3d_id, ls.ordinal FROM g3d_layer_style ls JOIN g3d_style s ON s.g3d_id = ls.style_g3d_id WHERE ls.layer_g3d_id = ? ORDER BY ls.ordinal;", statement)) {
			SetStatus(false, "预编译图层样式清单查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, layerG3dId)) {
			SetStatus(false, "绑定图层样式清单查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			LayerStyleRecord record;
			record.styleRowId = statement.ColumnInt64(0);
			record.styleG3dId = statement.ColumnText(1);
			record.ordinal = statement.ColumnInt(2);
			records.push_back(record);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询图层样式清单失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool StyleStore::ReadTextureByG3dId(const std::string& g3dId, TextureRecord& record) {
		SetStatus(true);
		record = TextureRecord();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, name, data, content_type, wrap_mode, border_color, gb_code, gb_stroke_color, gb_fill_color, original_uri FROM g3d_texture WHERE g3d_id = ?;", statement)) {
			SetStatus(false, "预编译纹理查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, g3dId)) {
			SetStatus(false, "绑定纹理查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step != StepResult::Row) {
			SetStatus(false, step == StepResult::Done ? "纹理不存在：" + g3dId : "查询纹理失败：" + statement.Error());
			return false;
		}
		record.rowId = statement.ColumnInt64(0);
		record.g3dId = statement.ColumnText(1);
		record.name = ColumnTextOrEmpty(statement, 2);
		int size = 0;
		const void* data = statement.ColumnBlob(3, size);
		if (data != nullptr && size > 0) {
			record.data.assign(static_cast<const char*>(data), static_cast<size_t>(size));
		}
		record.contentType = statement.ColumnText(4);
		record.wrapMode = ColumnTextOrEmpty(statement, 5);
		record.borderColor = ColumnTextOrEmpty(statement, 6);
		record.gbCode = ColumnTextOrEmpty(statement, 7);
		record.gbStrokeColor = ColumnTextOrEmpty(statement, 8);
		record.gbFillColor = ColumnTextOrEmpty(statement, 9);
		record.originalUri = ColumnTextOrEmpty(statement, 10);
		return true;
	}

	bool StyleStore::ReadSceneStyle(const std::string& projectG3dId, geo3dml::SceneStyle& sceneStyle) {
		SetStatus(true);
		SQLiteStatement tableCheck;
		if (!container_.Connection().Prepare("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'g3d_scene_style';", tableCheck)
			|| tableCheck.Step() != StepResult::Row) {
			SetStatus(false, "查询场景样式表失败：" + container_.Connection().Error());
			return false;
		}
		if (tableCheck.ColumnInt(0) == 0) {
			return true;
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT background_color FROM g3d_scene_style WHERE project_g3d_id = ?;", statement)) {
			SetStatus(false, "预编译场景样式查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, projectG3dId)) {
			SetStatus(false, "绑定场景样式查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step == StepResult::Done) {
			return true;
		}
		if (step != StepResult::Row) {
			SetStatus(false, "查询场景样式失败：" + statement.Error());
			return false;
		}
		geo3dml::Color backgroundColor;
		if (!statement.IsColumnNull(0) && ColorFromHex(statement.ColumnText(0), backgroundColor)) {
			sceneStyle.SetBackgroundColor(backgroundColor);
		}
		SQLiteStatement lightStatement;
		if (!container_.Connection().Prepare("SELECT is_on, light_type, pos_x, pos_y, pos_z, focal_x, focal_y, focal_z, intensity, ambient_color, diffuse_color, specular_color FROM g3d_light WHERE project_g3d_id = ? ORDER BY ordinal;", lightStatement)) {
			SetStatus(false, "预编译光源查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!lightStatement.BindText(1, projectG3dId)) {
			SetStatus(false, "绑定光源查询参数失败：" + lightStatement.Error());
			return false;
		}
		StepResult lightStep = lightStatement.Step();
		while (lightStep == StepResult::Row) {
			geo3dml::Light light;
			light.Switch(lightStatement.ColumnInt(0) != 0);
			light.SetType(geo3dml::Light::NameToLightType(lightStatement.ColumnText(1)));
			light.SetPosition(lightStatement.ColumnDouble(2), lightStatement.ColumnDouble(3), lightStatement.ColumnDouble(4));
			light.SetFocalPosition(lightStatement.ColumnDouble(5), lightStatement.ColumnDouble(6), lightStatement.ColumnDouble(7));
			light.SetIntensity(lightStatement.ColumnDouble(8));
			geo3dml::Color color;
			if (ColorFromHex(ColumnTextOrEmpty(lightStatement, 9), color)) {
				light.SetAmbientColor(color);
			}
			if (ColorFromHex(ColumnTextOrEmpty(lightStatement, 10), color)) {
				light.SetDiffuseColor(color);
			}
			if (ColorFromHex(ColumnTextOrEmpty(lightStatement, 11), color)) {
				light.SetSpecularColor(color);
			}
			sceneStyle.AddLight(light);
			lightStep = lightStatement.Step();
		}
		if (lightStep != StepResult::Done) {
			SetStatus(false, "查询光源失败：" + lightStatement.Error());
			return false;
		}
		return true;
	}

	bool StyleStore::ExportTextures(const std::string& directory, std::vector<TextureExportInfo>& exports) {
		SetStatus(true);
		exports.clear();
		std::filesystem::create_directories(directory);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT g3d_id, data, content_type, original_uri FROM g3d_texture WHERE length(data) > 0 ORDER BY id;", statement)) {
			SetStatus(false, "预编译纹理导出查询失败：" + container_.Connection().Error());
			return false;
		}
		std::set<std::string> usedNames;
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			TextureExportInfo info;
			info.g3dId = statement.ColumnText(0);
			int size = 0;
			const void* data = statement.ColumnBlob(1, size);
			std::string contentType = statement.ColumnText(2);
			info.originalUri = ColumnTextOrEmpty(statement, 3);
			std::string baseName = info.originalUri.empty() ? info.g3dId + ExtensionFromContentType(contentType)
				: std::filesystem::path(info.originalUri).filename().string();
			std::string candidate = baseName;
			int counter = 2;
			while (usedNames.find(candidate) != usedNames.end()) {
				std::filesystem::path basePath(baseName);
				candidate = basePath.stem().string() + "_" + std::to_string(counter) + basePath.extension().string();
				++counter;
			}
			usedNames.insert(candidate);
			info.fileName = candidate;
			std::ofstream imageFile(std::filesystem::path(directory) / candidate, std::ios::binary | std::ios::trunc);
			if (!imageFile.is_open()) {
				SetStatus(false, "纹理导出文件打开失败：" + candidate);
				return false;
			}
			imageFile.write(static_cast<const char*>(data), size);
			imageFile.close();
			exports.push_back(info);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询导出纹理失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool StyleStore::IsOK() const {
		return isOK_;
	}

	std::string StyleStore::Error() const {
		return errorMessage_;
	}

	void StyleStore::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
