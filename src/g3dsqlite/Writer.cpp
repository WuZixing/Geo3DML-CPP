#include <g3dsqlite/Writer.h>

#include "Container.h"
#include "CoreGeometryCodec.h"
#include "CRSRegistry.h"
#include "FeatureTableManager.h"
#include "HierarchyStore.h"
#include "PropertyStore.h"
#include "ShapeStore.h"
#include "SpatialIndexBuilder.h"
#include "StyleStore.h"

#include <geo3dml/Feature.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/Map.h>
#include <geo3dml/MultiTIN.h>
#include <geo3dml/ShapeProperty.h>
#include <geo3dml/TIN.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <vector>

namespace g3dsqlite {

	namespace {

		void AppendByte(std::string& buffer, unsigned char value) {
			buffer.push_back(static_cast<char>(value));
		}

		void AppendUInt32(std::string& buffer, unsigned int value) {
			for (int i = 0; i < 4; ++i) {
				buffer.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
			}
		}

		void AppendDouble(std::string& buffer, double value) {
			std::uint64_t bits = 0;
			std::memcpy(&bits, &value, sizeof(bits));
			for (int i = 0; i < 8; ++i) {
				buffer.push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
			}
		}

		void AppendPreviewTriangle(std::string& wkb, double x1, double y1, double z1, double x2, double y2, double z2, double x3, double y3, double z3) {
			AppendUInt32(wkb, 1);
			AppendUInt32(wkb, 4);
			AppendDouble(wkb, x1); AppendDouble(wkb, y1); AppendDouble(wkb, z1);
			AppendDouble(wkb, x2); AppendDouble(wkb, y2); AppendDouble(wkb, z2);
			AppendDouble(wkb, x3); AppendDouble(wkb, y3); AppendDouble(wkb, z3);
			AppendDouble(wkb, x1); AppendDouble(wkb, y1); AppendDouble(wkb, z1);
		}

		bool BuildTINPreview(const geo3dml::Geometry* geometry, int srsId, std::string& blob) {
			const geo3dml::TIN* tin = dynamic_cast<const geo3dml::TIN*>(geometry);
			const geo3dml::MultiTIN* multiTin = dynamic_cast<const geo3dml::MultiTIN*>(geometry);
			if (tin == nullptr && multiTin == nullptr) {
				return false;
			}
			geo3dml::Box3D bounds = geometry->GetMinimumBoundingRectangle();
			if (bounds.IsEmpty()) {
				return false;
			}
			std::string wkb;
			AppendByte(wkb, 1);
			AppendUInt32(wkb, 1006);
			int triangleCount = 0;
			if (tin != nullptr) {
				triangleCount = tin->GetTriangleCount();
			} else {
				int tinCount = multiTin->GetTINCount();
				for (int t = 0; t < tinCount; ++t) {
					triangleCount += multiTin->GetTriangleCountOfTIN(t);
				}
			}
			AppendUInt32(wkb, static_cast<unsigned int>(triangleCount));
			if (tin != nullptr) {
				for (int i = 0; i < triangleCount; ++i) {
					int v1 = 0, v2 = 0, v3 = 0;
					tin->GetTriangleAt(i, v1, v2, v3);
					double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0, x3 = 0, y3 = 0, z3 = 0;
					tin->GetVertexAt(v1, x1, y1, z1);
					tin->GetVertexAt(v2, x2, y2, z2);
					tin->GetVertexAt(v3, x3, y3, z3);
					AppendPreviewTriangle(wkb, x1, y1, z1, x2, y2, z2, x3, y3, z3);
				}
			} else {
				int tinCount = multiTin->GetTINCount();
				for (int t = 0; t < tinCount; ++t) {
					int count = multiTin->GetTriangleCountOfTIN(t);
					for (int i = 0; i < count; ++i) {
						int v1 = 0, v2 = 0, v3 = 0;
						multiTin->GetTriangleOfTIN(t, i, v1, v2, v3);
						double x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0, x3 = 0, y3 = 0, z3 = 0;
						multiTin->GetVertexOfTIN(t, v1, x1, y1, z1);
						multiTin->GetVertexOfTIN(t, v2, x2, y2, z2);
						multiTin->GetVertexOfTIN(t, v3, x3, y3, z3);
						AppendPreviewTriangle(wkb, x1, y1, z1, x2, y2, z2, x3, y3, z3);
					}
				}
			}
			blob.clear();
			blob.append("GP", 2);
			AppendByte(blob, 0);
			AppendByte(blob, 0x0A);
			AppendUInt32(blob, static_cast<unsigned int>(srsId));
			AppendDouble(blob, bounds.min.x); AppendDouble(blob, bounds.max.x);
			AppendDouble(blob, bounds.min.y); AppendDouble(blob, bounds.max.y);
			AppendDouble(blob, bounds.min.z); AppendDouble(blob, bounds.max.z);
			blob += wkb;
			return true;
		}

	}

	struct Writer::Impl {
		Container container;
		CRSRegistry crs;
		HierarchyStore hierarchy;
		FeatureTableManager featureTables;
		ShapeStore shapes;
		PropertyStore properties;
		StyleStore styles;
		SpatialIndexBuilder indexes;
		std::vector<std::string> featureTableNames;
		std::map<std::string, std::int64_t> writtenStyles;
		bool ok = true;
		std::string error;

		Impl() : crs(container), hierarchy(container), featureTables(container),
			shapes(container), properties(container), styles(container), indexes(container) {
		}

		std::string FirstError() {
			if (!container.IsOK() && !container.Error().empty()) {
				return container.Error();
			}
			const std::string storeErrors[] = {
				crs.Error(), hierarchy.Error(), featureTables.Error(), shapes.Error(),
				properties.Error(), styles.Error(), indexes.Error()
			};
			for (const std::string& message : storeErrors) {
				if (!message.empty()) {
					return message;
				}
			}
			return container.Error();
		}

		bool EnsureAllSchemas(const WriteOptions& options) {
			return hierarchy.EnsureSchema()
				&& featureTables.EnsureSchema()
				&& shapes.EnsureSchema()
				&& properties.EnsureSchema()
				&& styles.EnsureSchema()
				&& crs.EnsureSchema()
				&& indexes.RegisterGeometryFunctions()
				&& container.Connection().Execute("UPDATE g3d_info SET geo3dml_schema_version = '" + g3dxml::SchemaVersionToString(options.schemaVersion) + "';");
		}

		bool WriteFeatureClass(geo3dml::FeatureClass& featureClass, const std::string& modelG3dId, int ordinal, int srsId, const WriteOptions& options) {
			std::int64_t featureClassRowId = 0;
			if (!hierarchy.RegisterFeatureClass(featureClass, modelG3dId, ordinal, featureClassRowId)) {
				return false;
			}
			std::string tableName = FeatureTableManager::SanitizeFeatureClassTableName(featureClass.GetName(), featureClassRowId);
			if (!hierarchy.SetFeatureClassTableName(featureClassRowId, tableName)
				|| !featureTables.CreateFeatureTable(featureClass, tableName, srsId)) {
				return false;
			}
			featureTableNames.push_back(tableName);
			ShapeWriteOptions shapeOptions;
			shapeOptions.compressBlobs = options.compressBlobs;
			PropertyWriteOptions propertyOptions;
			propertyOptions.compressBlobs = options.compressBlobs;
			propertyOptions.chunkThresholdMB = options.chunkThresholdMB;
			int featureCount = featureClass.GetFeatureCount();
			for (int i = 0; i < featureCount; ++i) {
				geo3dml::Feature* feature = featureClass.GetFeatureAt(i);
				geo3dml::Geometry* geometry = feature->GetGeometry();
				if (geometry != nullptr && geometry->GetID().empty()) {
					geometry->SetID(geo3dml::Object::NewID());
				}
				std::string blob;
				const void* blobData = nullptr;
				int blobSize = 0;
				if (geometry != nullptr && CoreGeometryCodec::IsCoreGeometry(geometry)) {
					CoreGeometryCodec codec;
					if (!codec.Encode(geometry, srsId, blob)) {
						return false;
					}
					blobData = blob.data();
					blobSize = static_cast<int>(blob.size());
				}
				std::int64_t fid = 0;
				if (!featureTables.InsertFeature(tableName, featureClass, *feature, blobData, blobSize, fid)) {
					return false;
				}
				if (geometry == nullptr) {
					continue;
				}
				std::int64_t shapeRowId = 0;
				if (!shapes.WriteShape(geometry, tableName, fid, srsId, shapeOptions, shapeRowId)) {
					return false;
				}
				const geo3dml::ShapeProperty::SamplingTarget targets[] = {
					geo3dml::ShapeProperty::Vertex, geo3dml::ShapeProperty::Edge, geo3dml::ShapeProperty::Face, geo3dml::ShapeProperty::Voxel
				};
				for (geo3dml::ShapeProperty::SamplingTarget target : targets) {
					geo3dml::ShapeProperty* property = geometry->GetProperty(target);
					if (property != nullptr) {
						std::int64_t propertyRowId = 0;
						if (!properties.WriteProperty(property, geometry, propertyOptions, propertyRowId)) {
							return false;
						}
					}
				}
				if (options.previewGeometry) {
					std::string preview;
					if (BuildTINPreview(geometry, srsId, preview)) {
						SQLiteStatement statement;
						if (!container.Connection().Prepare("UPDATE \"" + tableName + "\" SET geom = ? WHERE fid = ?;", statement)
							|| !statement.BindBlob(1, preview.data(), static_cast<int>(preview.size()))
							|| !statement.BindInt64(2, fid)
							|| statement.Step() != StepResult::Done) {
							return false;
						}
					}
				}
			}
			geo3dml::Box3D bounds = featureClass.GetMinimumBoundingRectangle();
			return hierarchy.UpdateFeatureClassBounds(featureClass.GetID(), bounds)
				&& featureTables.UpdateBounds(tableName, bounds);
		}

		bool WriteModelContent(geo3dml::Model& model, const std::string& projectG3dId, int ordinal, std::int64_t parentMetadataId, const WriteOptions& options) {
			int srsId = 0;
			std::int64_t modelRowId = 0;
			if (!crs.RegisterModelCRS(model.GetMetadata(), srsId)
				|| !hierarchy.WriteModel(model, projectG3dId, ordinal, srsId, options.schemaVersion, parentMetadataId, modelRowId)) {
				return false;
			}
			int featureClassCount = model.GetFeatureClassCount();
			for (int f = 0; f < featureClassCount; ++f) {
				if (!WriteFeatureClass(*model.GetFeatureClassAt(f), model.GetID(), f, srsId, options)) {
					return false;
				}
			}
			return true;
		}

		bool WriteModelRelations(geo3dml::Model& model) {
			int relationCount = model.GetFeatureRelationCount();
			for (int r = 0; r < relationCount; ++r) {
				std::int64_t relationRowId = 0;
				if (!hierarchy.WriteFeatureRelation(*model.GetFeatureRelation(r), model.GetID(), r, relationRowId)) {
					return false;
				}
			}
			return true;
		}

		bool BuildIndexes(const WriteOptions& options) {
			if (!options.buildSpatialIndex) {
				return true;
			}
			for (const std::string& tableName : featureTableNames) {
				if (!indexes.BuildFeatureTableIndex(tableName)) {
					return false;
				}
			}
			return indexes.BuildShapeIndex();
		}

		bool Finish(bool success, const std::string& filePath) {
			ok = success;
			if (!success) {
				error = FirstError();
			}
			container.Close();
			if (!success) {
				std::error_code ignored;
				std::filesystem::remove(filePath, ignored);
			}
			return success;
		}
	};

	Writer::Writer() : impl_(new Impl()) {
	}

	Writer::~Writer() {
		delete impl_;
	}

	bool Writer::WriteProject(const geo3dml::Project& project, const std::string& filePath, const WriteOptions& options) {
		delete impl_;
		impl_ = new Impl();
		if (!impl_->container.Create(filePath)) {
			impl_->ok = false;
			impl_->error = impl_->container.Error();
			return false;
		}
		bool success = impl_->EnsureAllSchemas(options);
		if (success) {
			SQLiteTransaction transaction(impl_->container.Connection());
			std::int64_t projectRowId = 0;
			std::int64_t projectMetadataId = 0;
			success = transaction.IsActive()
				&& impl_->hierarchy.WriteProject(project, options.schemaVersion, projectRowId, projectMetadataId)
				&& impl_->styles.WriteSceneStyle(project.GetID(), const_cast<geo3dml::Project&>(project).GetSceneStyle());
			int modelCount = project.GetModelCount();
			for (int m = 0; success && m < modelCount; ++m) {
				success = impl_->WriteModelContent(*project.GetModelAt(m), project.GetID(), m, projectMetadataId, options);
			}
			for (int m = 0; success && m < modelCount; ++m) {
				success = impl_->WriteModelRelations(*project.GetModelAt(m));
			}
			int mapCount = project.GetMapCount();
			for (int m = 0; success && m < mapCount; ++m) {
				geo3dml::Map* map = project.GetMapAt(m);
				std::int64_t mapRowId = 0;
				success = impl_->hierarchy.WriteMap(*map, project.GetID(), m, mapRowId);
				int layerCount = map->GetLayerCount();
				for (int l = 0; success && l < layerCount; ++l) {
					geo3dml::Layer* layer = map->GetLayerAt(l);
					std::int64_t layerRowId = 0;
					success = impl_->hierarchy.WriteLayer(*layer, map->GetID(), l, layerRowId);
					int styleCount = layer->GetStyleCount();
					for (int s = 0; success && s < styleCount; ++s) {
						geo3dml::Style* style = layer->GetStyleAt(s);
						if (style->GetID().empty()) {
							style->SetID(geo3dml::Object::NewID());
						}
						auto written = impl_->writtenStyles.find(style->GetID());
						if (written == impl_->writtenStyles.end()) {
							std::int64_t styleRowId = 0;
							success = impl_->styles.WriteStyle(style, options.schemaVersion, options.sourceDirectory, styleRowId, options.embedTextures);
							if (success) {
								impl_->writtenStyles[style->GetID()] = styleRowId;
							}
						}
						if (success) {
							success = impl_->styles.BindLayerStyle(layer->GetID(), style->GetID(), s);
						}
					}
				}
			}
			if (success) {
				success = impl_->BuildIndexes(options) && transaction.Commit();
			}
		}
		return impl_->Finish(success, filePath);
	}

	bool Writer::WriteModel(const geo3dml::Model& model, const std::string& filePath, const WriteOptions& options) {
		delete impl_;
		impl_ = new Impl();
		if (!impl_->container.Create(filePath)) {
			impl_->ok = false;
			impl_->error = impl_->container.Error();
			return false;
		}
		bool success = impl_->EnsureAllSchemas(options);
		if (success) {
			SQLiteTransaction transaction(impl_->container.Connection());
			success = transaction.IsActive()
				&& impl_->WriteModelContent(const_cast<geo3dml::Model&>(model), "", 0, 0, options)
				&& impl_->WriteModelRelations(const_cast<geo3dml::Model&>(model))
				&& impl_->BuildIndexes(options)
				&& transaction.Commit();
		}
		return impl_->Finish(success, filePath);
	}

	bool Writer::IsOK() const {
		return impl_->ok;
	}

	std::string Writer::Error() const {
		return impl_->error;
	}
}
