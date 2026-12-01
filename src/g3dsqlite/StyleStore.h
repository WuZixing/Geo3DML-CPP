// UTF-8编码
#pragma once

#include "Container.h"

#include <geo3dml/ObjectFactory.h>
#include <geo3dml/SceneStyle.h>
#include <geo3dml/Style.h>
#include <g3dxml/XMLIO.h>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace g3dsqlite {

	/// @brief 纹理行记录。
	struct TextureRecord {
		std::int64_t rowId = 0;
		std::string g3dId;
		std::string name;
		std::string data;
		std::string contentType;
		std::string wrapMode;
		std::string borderColor;
		std::string gbCode;
		std::string gbStrokeColor;
		std::string gbFillColor;
		std::string originalUri;
	};

	/// @brief 图层-样式绑定记录。
	struct LayerStyleRecord {
		std::int64_t styleRowId = 0;
		std::string styleG3dId;
		int ordinal = 0;
	};

	/// @brief 纹理导出信息（导出XML时还原图片文件与URI）。
	struct TextureExportInfo {
		std::string g3dId;
		std::string fileName;
		std::string originalUri;
	};

	/// @brief 样式与纹理存储。
	/// 样式对象树整体序列化为Geo3DML XML片段存g3d_style.style_xml（复用g3dxml::XMLStyleIO）；
	/// 纹理图片内嵌g3d_texture，片段中ImageURI改写为gpkg-texture:<g3d_id>；
	/// 样式-纹理关联按RTE media类登记；场景样式与光源按列存储。
	/// 见 doc/geo3dml-3d-extension.md 第11章。
	class StyleStore {
	public:
		explicit StyleStore(Container& container);

		/// @brief 创建样式/纹理/场景表并登记扩展、contents与RTE关系。可重复调用。
		bool EnsureSchema();

		/// @brief 写入样式：内嵌纹理、URI改写、序列化片段。
		/// @param sourceDirectory 纹理相对路径的解析基准目录（源XML文件目录）。
		/// @param embedTextures 为false时不内嵌纹理，片段保留原始URI。
		bool WriteStyle(geo3dml::Style* style, g3dxml::SchemaVersion schemaVersion,
			const std::string& sourceDirectory, std::int64_t& styleRowId, bool embedTextures = true);
		bool BindLayerStyle(const std::string& layerG3dId, const std::string& styleG3dId, int ordinal);
		bool WriteSceneStyle(const std::string& projectG3dId, const geo3dml::SceneStyle& sceneStyle);

		/// @brief 读取样式对象。纹理URI为内部scheme（gpkg-texture:<g3d_id>），纹理工厂数据经ReadTextureByG3dId供给。
		geo3dml::Style* ReadStyle(std::int64_t styleRowId, geo3dml::ObjectFactory* factory);
		bool ReadStyleXML(std::int64_t styleRowId, std::string& xml);
		bool ListLayerStyles(const std::string& layerG3dId, std::vector<LayerStyleRecord>& records);
		bool ReadTextureByG3dId(const std::string& g3dId, TextureRecord& record);
		bool ReadSceneStyle(const std::string& projectG3dId, geo3dml::SceneStyle& sceneStyle);
		/// @brief 将内嵌图片纹理写出为目录内文件（文件名取original_uri basename或g3d_id）。
		bool ExportTextures(const std::string& directory, std::vector<TextureExportInfo>& exports);

		bool IsOK() const;
		std::string Error() const;

	private:
		bool EmbedTexture(const geo3dml::Texture& texture, const std::string& sourceDirectory,
			std::string& textureG3dId, std::int64_t& textureRowId);
		void SetStatus(bool isOK, const std::string& message = "");

		Container& container_;
		std::map<std::string, std::pair<std::string, std::int64_t>> textureCache_;
		bool isOK_ = true;
		std::string errorMessage_;
	};
}
