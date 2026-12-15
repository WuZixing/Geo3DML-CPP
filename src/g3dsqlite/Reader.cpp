#include <g3dsqlite/Reader.h>

#include "Container.h"
#include "CoreGeometryCodec.h"
#include "FeatureTableManager.h"
#include "Geo3DMLWKBCodec.h"
#include "HierarchyStore.h"
#include "LazyShapeProperty.h"
#include "MetadataStore.h"
#include "PropertyStore.h"
#include "ShapeParams.h"
#include "ShapeStore.h"
#include "StyleStore.h"

#include <geo3dml/Annotation.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Feature.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/FieldValue.h>
#include <geo3dml/Layer.h>
#include <geo3dml/LineSymbolizer.h>
#include <geo3dml/Map.h>
#include <geo3dml/MultiPoint.h>
#include <geo3dml/PBRMaterial.h>
#include <geo3dml/PointSymbolizer.h>
#include <geo3dml/Project.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/Style.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/Symbolizer.h>
#include <geo3dml/Texture.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace g3dsqlite {

	namespace {

		std::string QuoteIdentifier(const std::string& identifier) {
			std::string quoted = "\"";
			for (char c : identifier) {
				if (c == '"') {
					quoted += "\"\"";
				} else {
					quoted += c;
				}
			}
			quoted += "\"";
			return quoted;
		}

		const char* const TextureURIPrefix = "gpkg-texture:";
		const size_t TextureURIPrefixLength = 13;

		std::string TextureFileExtension(const std::string& contentType) {
			if (contentType == "image/png") return ".png";
			if (contentType == "image/jpeg") return ".jpg";
			if (contentType == "image/gif") return ".gif";
			if (contentType == "image/bmp") return ".bmp";
			if (contentType == "image/tiff") return ".tif";
			return ".dat";
		}

		/// 内嵌纹理临时目录。随Reader析构清理，存续期覆盖所加载对象的使用期。
		class TempTextureDir {
		public:
			~TempTextureDir() {
				if (!path_.empty()) {
					std::error_code ec;
					std::filesystem::remove_all(path_, ec);
				}
			}

			bool EnsureCreated() {
				if (!path_.empty()) {
					return true;
				}
				std::error_code ec;
				std::filesystem::path base = std::filesystem::temp_directory_path(ec);
				if (ec) {
					return false;
				}
				std::random_device rd;
				for (int attempt = 0; attempt < 100; ++attempt) {
					std::filesystem::path candidate = base / ("g3dml-textures-" + std::to_string(rd()) + "-" + std::to_string(attempt));
					if (std::filesystem::create_directory(candidate, ec)) {
						path_ = candidate;
						return true;
					}
				}
				return false;
			}

			std::filesystem::path FilePath(const std::string& fileName) const {
				return path_ / fileName;
			}

		private:
			std::filesystem::path path_;
		};

		void RewriteTextureURI(geo3dml::Texture& texture, StyleStore& styles,
			TempTextureDir& textureDir, std::map<std::string, std::string>& extractedTextures) {
			const std::string& uri = texture.GetImageURI();
			if (uri.compare(0, TextureURIPrefixLength, TextureURIPrefix) != 0) {
				return;
			}
			std::string textureId = uri.substr(TextureURIPrefixLength);
			auto it = extractedTextures.find(textureId);
			if (it != extractedTextures.end()) {
				texture.SetImageURI(it->second);
				return;
			}
			TextureRecord record;
			if (!styles.ReadTextureByG3dId(textureId, record) || record.data.empty()) {
				return;
			}
			if (!textureDir.EnsureCreated()) {
				return;
			}
			std::filesystem::path filePath = textureDir.FilePath(textureId + TextureFileExtension(record.contentType));
			std::ofstream imageFile(filePath, std::ios::binary | std::ios::trunc);
			if (!imageFile.is_open()) {
				return;
			}
			imageFile.write(record.data.data(), static_cast<std::streamsize>(record.data.size()));
			imageFile.close();
			std::string localPath = filePath.u8string();
			extractedTextures[textureId] = localPath;
			texture.SetImageURI(localPath);
		}

		void RewriteMaterialTextures(geo3dml::PBRMaterial& material, StyleStore& styles,
			TempTextureDir& textureDir, std::map<std::string, std::string>& extractedTextures) {
			geo3dml::Texture base = material.GetBaseTexture();
			RewriteTextureURI(base, styles, textureDir, extractedTextures);
			material.SetBaseTexture(base);
			geo3dml::Texture normal = material.GetNormalTexture();
			RewriteTextureURI(normal, styles, textureDir, extractedTextures);
			material.SetNormalTexture(normal);
			geo3dml::Texture occlusion = material.GetOcclusionTexture();
			RewriteTextureURI(occlusion, styles, textureDir, extractedTextures);
			material.SetOcclusionTexture(occlusion);
		}

		void RewriteSymbolizerTextures(geo3dml::Symbolizer* symbolizer, StyleStore& styles,
			TempTextureDir& textureDir, std::map<std::string, std::string>& extractedTextures) {
			if (symbolizer == nullptr) {
				return;
			}
			if (geo3dml::PointSymbolizer* pointSym = dynamic_cast<geo3dml::PointSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial material = pointSym->GetMaterial();
				RewriteMaterialTextures(material, styles, textureDir, extractedTextures);
				pointSym->SetMaterial(material);
			} else if (geo3dml::LineSymbolizer* lineSym = dynamic_cast<geo3dml::LineSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial material = lineSym->GetMaterial();
				RewriteMaterialTextures(material, styles, textureDir, extractedTextures);
				lineSym->SetMaterial(material);
			} else if (geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(symbolizer)) {
				geo3dml::PBRMaterial front = surfaceSym->GetFrontMaterial();
				RewriteMaterialTextures(front, styles, textureDir, extractedTextures);
				surfaceSym->SetFrontMaterial(front);
				if (surfaceSym->IsBackRenderEnabled()) {
					geo3dml::PBRMaterial back = surfaceSym->GetBackMaterial();
					RewriteMaterialTextures(back, styles, textureDir, extractedTextures);
					surfaceSym->SetBackMaterial(back);
				}
				if (surfaceSym->IsVertexRenderEnabled()) {
					RewriteSymbolizerTextures(surfaceSym->GetVertexSymbolizer(), styles, textureDir, extractedTextures);
				}
				if (surfaceSym->IsFrameRenderEnabled()) {
					RewriteSymbolizerTextures(surfaceSym->GetFrameSymbolizer(), styles, textureDir, extractedTextures);
				}
			}
		}

		void RewriteStyleTextures(geo3dml::Style* style, StyleStore& styles,
			TempTextureDir& textureDir, std::map<std::string, std::string>& extractedTextures) {
			int ruleCount = style->GetRuleCount();
			for (int r = 0; r < ruleCount; ++r) {
				RewriteSymbolizerTextures(style->GetRuleAt(r)->GetSymbolizer(), styles, textureDir, extractedTextures);
			}
		}

	}

	struct Reader::Impl {
		std::shared_ptr<Container> container;
		geo3dml::ObjectFactory* factory = nullptr;
		bool ownsFactory = false;
		bool ok = true;
		std::string error;
		TempTextureDir textureDir;

		void Fail(const std::string& message) {
			ok = false;
			error = message;
		}

		geo3dml::Geometry* LoadGeometry(const void* geomBlob, int geomBlobSize, const ShapeRecord& shapeRecord) {
			geo3dml::Geometry* geometry = nullptr;
			if (shapeRecord.kind == "Annotation") {
				CoreGeometryCodec codec;
				std::unique_ptr<geo3dml::Geometry> decoded(codec.Decode(geomBlob, geomBlobSize, factory));
				geo3dml::MultiPoint* multiPoint = dynamic_cast<geo3dml::MultiPoint*>(decoded.get());
				if (multiPoint == nullptr) {
					Fail("Annotation几何解码失败：" + codec.Error());
					return nullptr;
				}
				std::vector<std::string> labels;
				if (!shape_params::ParseAnnotationLabels(shapeRecord.params, labels)
					|| static_cast<int>(labels.size()) != multiPoint->GetPointCount()) {
					Fail("Annotation标注文本与点数不一致");
					return nullptr;
				}
				geo3dml::Annotation* annotation = factory->NewAnnotation();
				int pointCount = multiPoint->GetPointCount();
				for (int i = 0; i < pointCount; ++i) {
					double x = 0, y = 0, z = 0;
					multiPoint->GetPointAt(i, x, y, z);
					annotation->AddPoint(x, y, z);
					annotation->SetLabelOfPointAt(i, labels[i]);
				}
				geometry = annotation;
			} else if (shapeRecord.kind == "RectifiedGrid") {
				double origin[3], axisI[3], axisJ[3], axisK[3];
				int low[3], high[3];
				if (!shape_params::ParseRectifiedGridParams(shapeRecord.params, origin, axisI, axisJ, axisK, low, high)) {
					Fail("RectifiedGrid参数解析失败");
					return nullptr;
				}
				geometry = factory->NewRectifiedGrid(
					geo3dml::Point3D(origin[0], origin[1], origin[2]),
					geo3dml::Vector3D(axisI[0], axisI[1], axisI[2]),
					geo3dml::Vector3D(axisJ[0], axisJ[1], axisJ[2]),
					geo3dml::Vector3D(axisK[0], axisK[1], axisK[2]),
					high[0], high[1], high[2], low[0], low[1], low[2]);
			} else if (shapeRecord.kind == "Point" || shapeRecord.kind == "LineString"
				|| shapeRecord.kind == "MultiPoint" || shapeRecord.kind == "MultiLineString") {
				CoreGeometryCodec codec;
				geometry = codec.Decode(geomBlob, geomBlobSize, factory);
				if (geometry == nullptr) {
					Fail("核心几何解码失败：" + codec.Error());
					return nullptr;
				}
			} else {
				ShapeStore shapes(*container);
				std::string wkbBytes;
				if (!shapes.ReadShapeBytes(shapeRecord.rowId, wkbBytes)) {
					Fail("读取几何WKB失败：" + shapes.Error());
					return nullptr;
				}
				Geo3DMLWKBCodec codec;
				geometry = codec.Decode(wkbBytes.data(), static_cast<int>(wkbBytes.size()), factory);
				if (geometry == nullptr) {
					Fail("Geo3DML WKB解码失败：" + codec.Error());
					return nullptr;
				}
			}
			geometry->SetID(shapeRecord.g3dId);
			PropertyStore properties(*container);
			std::vector<PropertyRecord> propertyRecords;
			if (!properties.ListPropertiesByShape(shapeRecord.g3dId, propertyRecords)) {
				Fail("查询属性场失败：" + properties.Error());
				delete geometry;
				return nullptr;
			}
			for (const PropertyRecord& propertyRecord : propertyRecords) {
				geo3dml::ShapeProperty::SamplingTarget target = geo3dml::ShapeProperty::NameToSamplingTarget(propertyRecord.samplingTarget);
				geometry->SetProperty(new LazyShapeProperty(container, propertyRecord.rowId, propertyRecord, factory), target);
			}
			return geometry;
		}

		geo3dml::FeatureClass* LoadFeatureClass(const FeatureClassRecord& record) {
			geo3dml::FeatureClass* featureClass = factory->NewFeatureClass();
			featureClass->SetID(record.g3dId);
			featureClass->SetName(record.name);
			featureClass->SetParentModel(record.modelG3dId);
			FeatureTableManager featureTables(*container);
			std::vector<geo3dml::Field> fields;
			if (!featureTables.ReadFieldDefinitions(record.tableName, fields)) {
				Fail("读取字段定义失败：" + featureTables.Error());
				delete featureClass;
				return nullptr;
			}
			for (const geo3dml::Field& field : fields) {
				featureClass->AddField(field);
			}
			std::string sql = "SELECT fid, g3d_id, g3d_name, geom";
			for (const geo3dml::Field& field : fields) {
				sql += ", " + QuoteIdentifier(FeatureTableManager::FieldColumnName(field.Name()));
			}
			sql += " FROM " + QuoteIdentifier(record.tableName) + " ORDER BY fid;";
			SQLiteStatement statement;
			if (!container->Connection().Prepare(sql, statement)) {
				Fail("预编译要素查询失败：" + container->Connection().Error());
				delete featureClass;
				return nullptr;
			}
			ShapeStore shapes(*container);
			StepResult step = statement.Step();
			while (step == StepResult::Row) {
				geo3dml::Feature* feature = factory->NewFeature();
				feature->SetID(statement.ColumnText(1));
				if (!statement.IsColumnNull(2)) {
					feature->SetName(statement.ColumnText(2));
				}
				feature->SetParentFeatureClass(record.g3dId);
				for (size_t i = 0; i < fields.size(); ++i) {
					int column = static_cast<int>(4 + i);
					if (statement.IsColumnNull(column)) {
						continue;
					}
					geo3dml::FieldValue value(fields[i].Name());
					switch (fields[i].DataType()) {
					case geo3dml::Field::Integer:
						value.SetInt(statement.ColumnInt(column));
						break;
					case geo3dml::Field::Double:
						value.SetDouble(statement.ColumnDouble(column));
						break;
					case geo3dml::Field::Boolean:
						value.SetBool(statement.ColumnInt(column) != 0);
						break;
					default:
						value.SetString(statement.ColumnText(column));
						break;
					}
					feature->SetField(value);
				}
				std::int64_t fid = statement.ColumnInt64(0);
				ShapeRecord shapeRecord;
				if (!shapes.FindShapeByFeature(record.tableName, fid, shapeRecord)) {
					Fail("查询几何注册失败：" + shapes.Error());
					delete feature;
					delete featureClass;
					return nullptr;
				}
				if (shapeRecord.rowId > 0) {
					int geomSize = 0;
					const void* geomBlob = statement.IsColumnNull(3) ? nullptr : statement.ColumnBlob(3, geomSize);
					geo3dml::Geometry* geometry = LoadGeometry(geomBlob, geomSize, shapeRecord);
					if (geometry == nullptr) {
						delete feature;
						delete featureClass;
						return nullptr;
					}
					feature->SetGeometry(geometry);
				}
				featureClass->AddFeature(feature);
				step = statement.Step();
			}
			if (step != StepResult::Done) {
				Fail("读取要素失败：" + statement.Error());
				delete featureClass;
				return nullptr;
			}
			return featureClass;
		}

		geo3dml::Model* LoadModel(const ModelRecord& record) {
			geo3dml::Model* model = factory->NewModel();
			model->SetID(record.g3dId);
			model->SetName(record.name);
			model->SetType(geo3dml::Model::NameToModelType(record.modelType));
			model->SetParentProject(record.projectG3dId);
			MetadataStore metadataStore(*container);
			geo3dml::ModelMetadata metadata;
			if (!metadataStore.ReadModelMetadata(record.rowId, metadata)) {
				Fail("读取模型元数据失败：" + metadataStore.Error());
				delete model;
				return nullptr;
			}
			model->SetMetadata(metadata);
			HierarchyStore hierarchy(*container);
			std::vector<FeatureClassRecord> featureClassRecords;
			if (!hierarchy.ListFeatureClasses(record.g3dId, featureClassRecords)) {
				Fail("查询要素类失败：" + hierarchy.Error());
				delete model;
				return nullptr;
			}
			for (const FeatureClassRecord& featureClassRecord : featureClassRecords) {
				geo3dml::FeatureClass* featureClass = LoadFeatureClass(featureClassRecord);
				if (featureClass == nullptr) {
					delete model;
					return nullptr;
				}
				model->AddFeatureClass(featureClass);
			}
			std::vector<FeatureRelationRecord> relationRecords;
			if (!hierarchy.ListFeatureRelations(record.g3dId, relationRecords)) {
				Fail("查询要素关系失败：" + hierarchy.Error());
				delete model;
				return nullptr;
			}
			for (const FeatureRelationRecord& relationRecord : relationRecords) {
				geo3dml::FeatureRelation* relation = new geo3dml::FeatureRelation(
					geo3dml::FeatureRelation::NameToFeatureRelationType(relationRecord.relationType));
				relation->SetID(relationRecord.g3dId);
				relation->SetName(relationRecord.name);
				relation->SetSourceFeatureId(relationRecord.sourceFeatureG3dId);
				relation->SetSourceRole(relationRecord.sourceRole);
				relation->SetTargetRole(relationRecord.targetRole);
				for (const std::string& targetId : relationRecord.targetFeatureG3dIds) {
					relation->AddTargetFeatureId(targetId);
				}
				model->AddFeatureRelation(relation);
			}
			return model;
		}

		bool LoadMaps(geo3dml::Project* project) {
			HierarchyStore hierarchy(*container);
			StyleStore styles(*container);
			std::vector<MapRecord> mapRecords;
			if (!hierarchy.ListMaps(mapRecords)) {
				Fail("查询地图失败：" + hierarchy.Error());
				return false;
			}
			for (const MapRecord& mapRecord : mapRecords) {
				geo3dml::Map* map = factory->NewMap();
				map->SetID(mapRecord.g3dId);
				map->SetName(mapRecord.name);
				map->SetDescription(mapRecord.description);
				map->SetParentProject(mapRecord.projectG3dId);
				std::vector<LayerRecord> layerRecords;
				if (!hierarchy.ListLayers(mapRecord.g3dId, layerRecords)) {
					Fail("查询图层失败：" + hierarchy.Error());
					delete map;
					return false;
				}
				for (const LayerRecord& layerRecord : layerRecords) {
					geo3dml::Layer* layer = factory->NewLayer();
					layer->SetID(layerRecord.g3dId);
					layer->SetName(layerRecord.name);
					layer->SetParentMap(layerRecord.mapG3dId);
					layer->SetBindingFeatureClassID(layerRecord.featureClassG3dId);
					std::vector<LayerStyleRecord> styleRecords;
					if (!styles.ListLayerStyles(layerRecord.g3dId, styleRecords)) {
						Fail("查询图层样式失败：" + styles.Error());
						delete layer;
						delete map;
						return false;
					}
					for (const LayerStyleRecord& styleRecord : styleRecords) {
						geo3dml::Style* style = styles.ReadStyle(styleRecord.styleRowId, factory);
						if (style == nullptr) {
							Fail("读取样式失败：" + styles.Error());
							delete layer;
							delete map;
							return false;
						}
						layer->AddStyle(style);
					}
					map->AddLayer(layer);
				}
				project->AddMap(map);
			}
			return true;
		}

		void MaterializeEmbeddedTextures(geo3dml::Project* project) {
			StyleStore styles(*container);
			std::map<std::string, std::string> extractedTextures;
			int mapCount = project->GetMapCount();
			for (int m = 0; m < mapCount; ++m) {
				geo3dml::Map* map = project->GetMapAt(m);
				int layerCount = map->GetLayerCount();
				for (int l = 0; l < layerCount; ++l) {
					geo3dml::Layer* layer = map->GetLayerAt(l);
					int styleCount = layer->GetStyleCount();
					for (int s = 0; s < styleCount; ++s) {
						RewriteStyleTextures(layer->GetStyleAt(s), styles, textureDir, extractedTextures);
					}
				}
			}
		}
	};

	Reader::Reader(geo3dml::ObjectFactory* factory) : impl_(new Impl()) {
		if (factory != nullptr) {
			impl_->factory = factory;
		} else {
			impl_->factory = new geo3dml::DefaultObjectFactory();
			impl_->ownsFactory = true;
		}
	}

	Reader::~Reader() {
		if (impl_->ownsFactory) {
			delete impl_->factory;
		}
		delete impl_;
	}

	geo3dml::Object* Reader::LoadFile(const std::string& filePath, bool materializeEmbeddedTextures) {
		impl_->ok = true;
		impl_->error.clear();
		impl_->container = std::make_shared<Container>();
		if (!impl_->container->Open(filePath, true)) {
			impl_->Fail("打开GeoPackage失败：" + impl_->container->Error());
			return nullptr;
		}
		HierarchyStore hierarchy(*impl_->container);
		ProjectRecord projectRecord;
		if (!hierarchy.ReadProject(projectRecord)) {
			impl_->Fail("读取工程失败：" + hierarchy.Error());
			return nullptr;
		}
		std::vector<ModelRecord> modelRecords;
		if (!hierarchy.ListModels(modelRecords)) {
			impl_->Fail("查询模型失败：" + hierarchy.Error());
			return nullptr;
		}
		if (modelRecords.empty()) {
			impl_->Fail("GeoPackage中无模型");
			return nullptr;
		}
		if (projectRecord.rowId == 0) {
			return impl_->LoadModel(modelRecords[0]);
		}
		geo3dml::Project* project = impl_->factory->NewProject();
		project->SetID(projectRecord.g3dId);
		project->SetName(projectRecord.name);
		MetadataStore metadataStore(*impl_->container);
		geo3dml::ProjectMetadata projectMetadata;
		if (!metadataStore.ReadProjectMetadata(projectMetadata)) {
			impl_->Fail("读取工程元数据失败：" + metadataStore.Error());
			delete project;
			return nullptr;
		}
		project->SetMetadata(projectMetadata);
		StyleStore styles(*impl_->container);
		if (!styles.ReadSceneStyle(projectRecord.g3dId, project->GetSceneStyle())) {
			impl_->Fail("读取场景样式失败：" + styles.Error());
			delete project;
			return nullptr;
		}
		for (const ModelRecord& modelRecord : modelRecords) {
			geo3dml::Model* model = impl_->LoadModel(modelRecord);
			if (model == nullptr) {
				delete project;
				return nullptr;
			}
			project->AddModel(model);
		}
		if (!impl_->LoadMaps(project)) {
			delete project;
			return nullptr;
		}
		if (materializeEmbeddedTextures) {
			impl_->MaterializeEmbeddedTextures(project);
		}
		project->BindFeatureClassesToLayers(impl_->factory);
		return project;
	}

	bool Reader::GetTextureData(const std::string& textureG3dId, std::string& data, std::string& contentType) {
		if (impl_->container == nullptr || !impl_->container->Connection().IsOpen()) {
			impl_->Fail("容器未打开");
			return false;
		}
		StyleStore styles(*impl_->container);
		TextureRecord record;
		if (!styles.ReadTextureByG3dId(textureG3dId, record)) {
			impl_->Fail("读取纹理失败：" + styles.Error());
			return false;
		}
		data = record.data;
		contentType = record.contentType;
		return true;
	}

	bool Reader::IsOK() const {
		return impl_->ok;
	}

	std::string Reader::Error() const {
		return impl_->error;
	}
}
