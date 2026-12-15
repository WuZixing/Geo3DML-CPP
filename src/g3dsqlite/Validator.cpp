#include "Validator.h"
#include "CoreGeometryCodec.h"
#include "Geo3DMLWKBCodec.h"
#include "GeometryElementCount.h"
#include "ShapeParams.h"
#include "ShapeStore.h"

#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Feature.h>
#include <geo3dml/RectifiedGrid.h>
#include <cmath>
#include <cstring>
#include <memory>
#include <set>

namespace g3dsqlite {

	namespace {

		bool QueryInt(SQLiteConnection& connection, const std::string& sql, int& value) {
			SQLiteStatement statement;
			if (!connection.Prepare(sql, statement) || statement.Step() != StepResult::Row) {
				return false;
			}
			value = statement.ColumnInt(0);
			return true;
		}

		bool QueryStrings(SQLiteConnection& connection, const std::string& sql, std::vector<std::string>& values) {
			SQLiteStatement statement;
			if (!connection.Prepare(sql, statement)) {
				return false;
			}
			StepResult step = statement.Step();
			while (step == StepResult::Row) {
				values.push_back(statement.IsColumnNull(0) ? std::string() : statement.ColumnText(0));
				step = statement.Step();
			}
			return step == StepResult::Done;
		}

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

		unsigned int WKBTypeOfKind(const std::string& kind) {
			if (kind == "TIN") return 9111;
			if (kind == "MultiTIN") return 7;
			if (kind == "CornerPointGrid") return 9117;
			if (kind == "CuboidVolume") return 9115;
			if (kind == "TetrahedronVolume") return 9113;
			if (kind == "TriangularPrismVolume") return 9124;
			if (kind == "TruncatedRegularGrid") return 9120;
			return 0;
		}

		bool IsCoreKind(const std::string& kind) {
			return kind == "Point" || kind == "LineString" || kind == "MultiPoint" || kind == "MultiLineString" || kind == "Annotation";
		}

		bool IsValidGeometryTypeName(const std::string& name) {
			return name == "GEOMETRY" || name == "POINT" || name == "LINESTRING" || name == "POLYGON"
				|| name == "MULTIPOINT" || name == "MULTILINESTRING" || name == "MULTIPOLYGON" || name == "GEOMETRYCOLLECTION";
		}

		unsigned int ReadUInt32LE(const unsigned char* data) {
			unsigned int value = 0;
			for (int i = 0; i < 4; ++i) {
				value |= static_cast<unsigned int>(data[i]) << (8 * i);
			}
			return value;
		}

	}

	Validator::Validator(Container& container) : container_(container) {
	}

	void Validator::AddIssue(const std::string& check, const std::string& message) {
		issues_.push_back(check + ": " + message);
	}

	bool Validator::TableExists(const std::string& tableName) {
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = ?;", statement)) {
			return false;
		}
		if (!statement.BindText(1, tableName) || statement.Step() != StepResult::Row) {
			return false;
		}
		return statement.ColumnInt(0) > 0;
	}

	bool Validator::TriggerExists(const std::string& triggerName) {
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT COUNT(*) FROM sqlite_master WHERE type = 'trigger' AND name = ?;", statement)) {
			return false;
		}
		if (!statement.BindText(1, triggerName) || statement.Step() != StepResult::Row) {
			return false;
		}
		return statement.ColumnInt(0) > 0;
	}

	std::vector<std::string> Validator::FeatureTableNames() {
		std::vector<std::string> names;
		QueryStrings(container_.Connection(), "SELECT table_name FROM gpkg_contents WHERE data_type = 'features' ORDER BY table_name;", names);
		return names;
	}

	bool Validator::Validate() {
		issues_.clear();
		if (!container_.Validate()) {
			AddIssue("容器", container_.Error());
			return false;
		}
		CheckFeatureTables();
		CheckExtensions();
		CheckReferences();
		CheckProperties();
		CheckGeometryBlobs();
		CheckIndexes();
		CheckRTE();
		return issues_.empty();
	}

	bool Validator::CheckFeatureTables() {
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT table_name, identifier, srs_id FROM gpkg_contents WHERE data_type = 'features';", statement)) {
			AddIssue("要素表", "无法查询gpkg_contents");
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			std::string tableName = statement.ColumnText(0);
			std::string identifier = statement.IsColumnNull(1) ? std::string() : statement.ColumnText(1);
			int contentsSrsId = statement.IsColumnNull(2) ? 0 : statement.ColumnInt(2);
			if (!TableExists(tableName)) {
				AddIssue("要素表", "gpkg_contents登记的表不存在：" + tableName);
				step = statement.Step();
				continue;
			}
			if (identifier.empty()) {
				AddIssue("要素表", tableName + "的gpkg_contents.identifier为空");
			}
			SQLiteStatement geometryStatement;
			if (!container_.Connection().Prepare("SELECT column_name, geometry_type_name, srs_id, z, m FROM gpkg_geometry_columns WHERE table_name = ?;", geometryStatement)) {
				AddIssue("要素表", "无法查询gpkg_geometry_columns");
				return false;
			}
			if (!geometryStatement.BindText(1, tableName)) {
				AddIssue("要素表", "绑定gpkg_geometry_columns查询参数失败");
				return false;
			}
			if (geometryStatement.Step() != StepResult::Row) {
				AddIssue("要素表", tableName + "缺少gpkg_geometry_columns声明");
			} else {
				std::string columnName = geometryStatement.ColumnText(0);
				std::string typeName = geometryStatement.ColumnText(1);
				int srsId = geometryStatement.ColumnInt(2);
				int z = geometryStatement.ColumnInt(3);
				int m = geometryStatement.ColumnInt(4);
				if (!IsValidGeometryTypeName(typeName)) {
					AddIssue("要素表", tableName + "的geometry_type_name非法：" + typeName);
				}
				if (srsId != contentsSrsId) {
					AddIssue("要素表", tableName + "的gpkg_geometry_columns.srs_id与gpkg_contents不一致");
				}
				if (z < 0 || z > 2 || m < 0 || m > 2) {
					AddIssue("要素表", tableName + "的z/m取值非法");
				}
				SQLiteStatement columnStatement;
				if (!container_.Connection().Prepare("SELECT COUNT(*) FROM pragma_table_info(?) WHERE name = ?;", columnStatement)) {
					AddIssue("要素表", "无法查询表结构");
					return false;
				}
				if (!columnStatement.BindText(1, tableName) || !columnStatement.BindText(2, columnName)
					|| columnStatement.Step() != StepResult::Row || columnStatement.ColumnInt(0) == 0) {
					AddIssue("要素表", tableName + "缺少几何列" + columnName);
				}
			}
			step = statement.Step();
		}
		return true;
	}

	bool Validator::CheckExtensions() {
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT table_name, column_name, extension_name, definition, scope FROM gpkg_extensions;", statement)) {
			AddIssue("扩展", "无法查询gpkg_extensions");
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			std::string definition = statement.IsColumnNull(3) ? std::string() : statement.ColumnText(3);
			std::string scope = statement.ColumnText(4);
			if (definition.empty()) {
				AddIssue("扩展", "存在definition为空的登记行");
			}
			if (scope != "read-write" && scope != "write-only") {
				AddIssue("扩展", "存在非法scope：" + scope);
			}
			step = statement.Step();
		}
		std::vector<std::string> g3dTables;
		QueryStrings(container_.Connection(), "SELECT name FROM sqlite_master WHERE type = 'table' AND name LIKE 'g3d_%';", g3dTables);
		for (const std::string& tableName : g3dTables) {
			if (tableName == "g3d_style_texture") {
				continue;
			}
			if (!container_.IsExtensionRegistered(tableName, "", Container::ExtensionName)) {
				AddIssue("扩展", tableName + "缺少geo3dml_3d扩展登记");
			}
		}
		const char* metadataTables[] = { "gpkg_metadata", "gpkg_metadata_reference" };
		for (const char* tableName : metadataTables) {
			if (TableExists(tableName) && !container_.IsExtensionRegistered(tableName, "", "gpkg_metadata")) {
				AddIssue("扩展", std::string(tableName) + "缺少gpkg_metadata扩展登记");
			}
		}
		const char* schemaTables[] = { "gpkg_data_columns", "gpkg_data_column_constraints" };
		for (const char* tableName : schemaTables) {
			if (TableExists(tableName) && !container_.IsExtensionRegistered(tableName, "", "gpkg_schema")) {
				AddIssue("扩展", std::string(tableName) + "缺少gpkg_schema扩展登记");
			}
		}
		if (!container_.IsExtensionRegistered("gpkg_spatial_ref_sys", "definition_12_063", "gpkg_crs_wkt")) {
			AddIssue("扩展", "gpkg_spatial_ref_sys.definition_12_063缺少gpkg_crs_wkt扩展登记");
		}
		for (const std::string& tableName : FeatureTableNames()) {
			if (TableExists("rtree_" + tableName + "_geom") && !container_.IsExtensionRegistered(tableName, "geom", "gpkg_rtree_index")) {
				AddIssue("扩展", tableName + "缺少gpkg_rtree_index扩展登记");
			}
		}
		const char* rteTables[] = { "gpkgext_relations", "g3d_style_texture" };
		for (const char* tableName : rteTables) {
			if (TableExists(tableName) && !container_.IsExtensionRegistered(tableName, "", "related_tables")) {
				AddIssue("扩展", std::string(tableName) + "缺少related_tables扩展登记");
			}
		}
		if (TableExists("rtree_g3d_shape_bbox") && !container_.IsExtensionRegistered("rtree_g3d_shape_bbox", "", Container::ExtensionName)) {
			AddIssue("扩展", "rtree_g3d_shape_bbox缺少geo3dml_3d扩展登记");
		}
		return true;
	}

	bool Validator::CheckReferences() {
		std::set<std::string> featureIds;
		for (const std::string& tableName : FeatureTableNames()) {
			std::vector<std::string> ids;
			if (!QueryStrings(container_.Connection(), "SELECT g3d_id FROM " + QuoteIdentifier(tableName) + ";", ids)) {
				AddIssue("引用", "无法查询要素表" + tableName);
				continue;
			}
			for (const std::string& id : ids) {
				if (!featureIds.insert(id).second) {
					AddIssue("引用", "要素ID跨表重复：" + id);
				}
			}
		}
		SQLiteStatement shapeStatement;
		if (!container_.Connection().Prepare("SELECT g3d_id, feature_table, feature_fid FROM g3d_shape;", shapeStatement)) {
			AddIssue("引用", "无法查询g3d_shape");
			return false;
		}
		StepResult step = shapeStatement.Step();
		while (step == StepResult::Row) {
			std::string shapeId = shapeStatement.ColumnText(0);
			std::string featureTable = shapeStatement.ColumnText(1);
			std::int64_t fid = shapeStatement.ColumnInt64(2);
			if (!TableExists(featureTable)) {
				AddIssue("引用", "几何" + shapeId + "的feature_table不存在：" + featureTable);
			} else {
				SQLiteStatement fidStatement;
				if (!container_.Connection().Prepare("SELECT COUNT(*) FROM " + QuoteIdentifier(featureTable) + " WHERE fid = ?;", fidStatement)
					|| !fidStatement.BindInt64(1, fid) || fidStatement.Step() != StepResult::Row || fidStatement.ColumnInt(0) == 0) {
					AddIssue("引用", "几何" + shapeId + "引用的要素行不存在：" + featureTable + ".fid=" + std::to_string(fid));
				}
			}
			step = shapeStatement.Step();
		}
		std::vector<std::string> relationFeatureIds;
		QueryStrings(container_.Connection(), "SELECT source_feature_g3d_id FROM g3d_feature_relation;", relationFeatureIds);
		QueryStrings(container_.Connection(), "SELECT target_feature_g3d_id FROM g3d_relation_target;", relationFeatureIds);
		for (const std::string& id : relationFeatureIds) {
			if (featureIds.find(id) == featureIds.end()) {
				AddIssue("引用", "要素关系引用的要素不存在：" + id);
			}
		}
		if (TableExists("gpkg_metadata_reference")) {
			SQLiteStatement referenceStatement;
			if (!container_.Connection().Prepare("SELECT reference_scope, table_name, column_name, row_id_value FROM gpkg_metadata_reference;", referenceStatement)) {
				AddIssue("引用", "无法查询gpkg_metadata_reference");
				return false;
			}
			StepResult referenceStep = referenceStatement.Step();
			while (referenceStep == StepResult::Row) {
				std::string scope = referenceStatement.ColumnText(0);
				if (scope == "geopackage") {
					if (!referenceStatement.IsColumnNull(1) || !referenceStatement.IsColumnNull(2) || !referenceStatement.IsColumnNull(3)) {
						AddIssue("引用", "geopackage级元数据引用的table_name/column_name/row_id_value须为NULL（Requirement 97/98/99）");
					}
				} else {
					if (referenceStatement.IsColumnNull(1)) {
						AddIssue("引用", "非geopackage级元数据引用的table_name为空（Requirement 97）");
					} else {
						std::string tableName = referenceStatement.ColumnText(1);
						SQLiteStatement contentsStatement;
						if (!container_.Connection().Prepare("SELECT COUNT(*) FROM gpkg_contents WHERE table_name = ?;", contentsStatement)
							|| !contentsStatement.BindText(1, tableName) || contentsStatement.Step() != StepResult::Row || contentsStatement.ColumnInt(0) == 0) {
							AddIssue("引用", "元数据引用的表未登记gpkg_contents：" + tableName + "（Requirement 97）");
						}
						if (scope == "row" || scope == "row/col") {
							if (referenceStatement.IsColumnNull(3)) {
								AddIssue("引用", "row级元数据引用的row_id_value为空（Requirement 99）");
							} else if (tableName == "g3d_model") {
								std::int64_t modelRowId = referenceStatement.ColumnInt64(3);
								SQLiteStatement modelStatement;
								if (!container_.Connection().Prepare("SELECT COUNT(*) FROM g3d_model WHERE id = ?;", modelStatement)
									|| !modelStatement.BindInt64(1, modelRowId) || modelStatement.Step() != StepResult::Row || modelStatement.ColumnInt(0) == 0) {
									AddIssue("引用", "模型元数据引用的g3d_model行不存在：" + std::to_string(modelRowId));
								}
							}
						}
					}
				}
				referenceStep = referenceStatement.Step();
			}
		}
		return true;
	}

	bool Validator::CheckProperties() {
		if (!TableExists("g3d_property")) {
			return true;
		}
		geo3dml::DefaultObjectFactory factory;
		ShapeStore shapes(container_);
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, target_shape_g3d_id, sampling_target FROM g3d_property;", statement)) {
			AddIssue("属性场", "无法查询g3d_property");
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			std::int64_t propertyRowId = statement.ColumnInt64(0);
			std::string propertyId = statement.ColumnText(1);
			std::string targetShapeId = statement.ColumnText(2);
			std::string samplingTarget = statement.ColumnText(3);
			geo3dml::ShapeProperty::SamplingTarget target = geo3dml::ShapeProperty::NameToSamplingTarget(samplingTarget);
			if (target == geo3dml::ShapeProperty::Unknown) {
				AddIssue("属性场", propertyId + "的采样目标非法：" + samplingTarget);
				step = statement.Step();
				continue;
			}
			SQLiteStatement shapeStatement;
			if (!container_.Connection().Prepare("SELECT id, feature_table, feature_fid, kind, params FROM g3d_shape WHERE g3d_id = ?;", shapeStatement)
				|| !shapeStatement.BindText(1, targetShapeId)) {
				AddIssue("属性场", "查询目标几何失败");
				return false;
			}
			if (shapeStatement.Step() != StepResult::Row) {
				AddIssue("属性场", propertyId + "的目标几何不存在：" + targetShapeId);
				step = statement.Step();
				continue;
			}
			std::int64_t shapeRowId = shapeStatement.ColumnInt64(0);
			std::string featureTable = shapeStatement.ColumnText(1);
			std::int64_t featureFid = shapeStatement.ColumnInt64(2);
			std::string kind = shapeStatement.ColumnText(3);
			std::string params = shapeStatement.IsColumnNull(4) ? std::string() : shapeStatement.ColumnText(4);
			std::unique_ptr<geo3dml::Geometry> geometry;
			if (kind == "RectifiedGrid") {
				double origin[3], axisI[3], axisJ[3], axisK[3];
				int low[3], high[3];
				if (shape_params::ParseRectifiedGridParams(params, origin, axisI, axisJ, axisK, low, high)) {
					geometry.reset(new geo3dml::RectifiedGrid(
						geo3dml::Point3D(origin[0], origin[1], origin[2]),
						geo3dml::Vector3D(axisI[0], axisI[1], axisI[2]),
						geo3dml::Vector3D(axisJ[0], axisJ[1], axisJ[2]),
						geo3dml::Vector3D(axisK[0], axisK[1], axisK[2]),
						high[0], high[1], high[2], low[0], low[1], low[2]));
				}
			} else if (IsCoreKind(kind)) {
				SQLiteStatement geomStatement;
				if (!container_.Connection().Prepare("SELECT geom FROM " + QuoteIdentifier(featureTable) + " WHERE fid = ?;", geomStatement)
					|| !geomStatement.BindInt64(1, featureFid) || geomStatement.Step() != StepResult::Row) {
					AddIssue("属性场", propertyId + "的目标要素行不存在");
					step = statement.Step();
					continue;
				}
				if (!geomStatement.IsColumnNull(0)) {
					int size = 0;
					const void* data = geomStatement.ColumnBlob(0, size);
					CoreGeometryCodec codec;
					geometry.reset(codec.Decode(data, size, &factory));
				}
			} else {
				std::string wkbBytes;
				if (shapes.ReadShapeBytes(shapeRowId, wkbBytes)) {
					Geo3DMLWKBCodec codec;
					geometry.reset(codec.Decode(wkbBytes.data(), static_cast<int>(wkbBytes.size()), &factory));
				}
			}
			if (geometry == nullptr) {
				AddIssue("属性场", propertyId + "的目标几何无法解码（" + kind + "）");
				step = statement.Step();
				continue;
			}
			GeometryElementCount elementCount;
			if (!CountGeometryElements(geometry.get(), elementCount)) {
				AddIssue("属性场", propertyId + "的目标几何元素数无法计算");
				step = statement.Step();
				continue;
			}
			int expectedCount = elementCount.OfTarget(target);
			SQLiteStatement valuesStatement;
			if (!container_.Connection().Prepare(
				"SELECT f.field_index, v.value_count, v.id, v.chunked, v.\"values\" IS NULL"
				" FROM g3d_property_values v JOIN g3d_property_field f ON f.id = v.property_field_id"
				" WHERE f.property_id = ? ORDER BY f.field_index;", valuesStatement)
				|| !valuesStatement.BindInt64(1, propertyRowId)) {
				AddIssue("属性场", "查询属性值失败");
				return false;
			}
			StepResult valuesStep = valuesStatement.Step();
			while (valuesStep == StepResult::Row) {
				int fieldIndex = valuesStatement.ColumnInt(0);
				int valueCount = valuesStatement.ColumnInt(1);
				std::int64_t valuesRowId = valuesStatement.ColumnInt64(2);
				bool chunked = valuesStatement.ColumnInt(3) != 0;
				bool valuesNull = valuesStatement.ColumnInt(4) != 0;
				std::string fieldLocation = propertyId + "字段" + std::to_string(fieldIndex);
				if (valueCount != expectedCount) {
					AddIssue("属性场", fieldLocation + "的value_count（" + std::to_string(valueCount) + "）与几何元素数（" + std::to_string(expectedCount) + "）不一致");
				}
				if (chunked) {
					if (!valuesNull) {
						AddIssue("属性场", fieldLocation + "的chunked=1但values非NULL");
					}
					SQLiteStatement chunkStatement;
					int chunkCount = 0;
					int minChunkNo = 0;
					int maxChunkNo = 0;
					if (!container_.Connection().Prepare("SELECT COUNT(*), MIN(chunk_no), MAX(chunk_no) FROM g3d_property_values_chunk WHERE property_values_id = ?;", chunkStatement)
						|| !chunkStatement.BindInt64(1, valuesRowId) || chunkStatement.Step() != StepResult::Row) {
						AddIssue("属性场", "查询属性值分块失败");
						return false;
					}
					chunkCount = chunkStatement.ColumnInt(0);
					minChunkNo = chunkStatement.IsColumnNull(1) ? -1 : chunkStatement.ColumnInt(1);
					maxChunkNo = chunkStatement.IsColumnNull(2) ? -1 : chunkStatement.ColumnInt(2);
					if (chunkCount == 0 || minChunkNo != 0 || maxChunkNo != chunkCount - 1) {
						AddIssue("属性场", fieldLocation + "的chunked=1但分块行缺失或chunk_no未自0连续");
					}
				} else if (valuesNull) {
					AddIssue("属性场", fieldLocation + "的chunked=0但values为NULL");
				}
				valuesStep = valuesStatement.Step();
			}
			step = statement.Step();
		}
		return true;
	}

	bool Validator::CheckGeometryBlobs() {
		geo3dml::DefaultObjectFactory factory;
		for (const std::string& tableName : FeatureTableNames()) {
			SQLiteStatement statement;
			if (!container_.Connection().Prepare("SELECT fid, geom FROM " + QuoteIdentifier(tableName) + " WHERE geom IS NOT NULL;", statement)) {
				AddIssue("几何", "无法查询要素表" + tableName);
				continue;
			}
			StepResult step = statement.Step();
			while (step == StepResult::Row) {
				std::int64_t fid = statement.ColumnInt64(0);
				int size = 0;
				const void* data = statement.ColumnBlob(1, size);
				const unsigned char* bytes = static_cast<const unsigned char*>(data);
				std::string location = tableName + ".fid=" + std::to_string(fid);
				geo3dml::Box3D envelope;
				bool isEmpty = false;
				if (size < 8 || !CoreGeometryCodec::ReadEnvelope(data, size, envelope, isEmpty)) {
					AddIssue("几何", location + "的GP头非法");
					step = statement.Step();
					continue;
				}
				unsigned char flags = bytes[3];
				int indicator = flags & 0x07;
				if (isEmpty && indicator != 0) {
					AddIssue("几何", location + "的空几何包络指示不为0（Requirement 152）");
				}
				int envelopeBytes = 0;
				switch (indicator) {
				case 0: envelopeBytes = 0; break;
				case 1: case 3: envelopeBytes = 32; break;
				case 2: envelopeBytes = 48; break;
				case 4: envelopeBytes = 64; break;
				default: envelopeBytes = -1; break;
				}
				if (envelopeBytes >= 0 && size >= 8 + envelopeBytes + 5) {
					const unsigned char* wkb = bytes + 8 + envelopeBytes;
					bool wkbLE = (wkb[0] == 1);
					unsigned int wkbType = 0;
					for (int i = 0; i < 4; ++i) {
						wkbType |= static_cast<unsigned int>(wkb[1 + i]) << (8 * (wkbLE ? i : 3 - i));
					}
					bool isPoint = (wkbType == 1 || wkbType == 1001);
					if (isPoint && size >= 8 + envelopeBytes + 29) {
						const unsigned char* coords = wkb + 5;
						bool allNaN = true;
						for (int c = 0; c < 3; ++c) {
							double value = 0;
							std::uint64_t bits = 0;
							for (int b = 0; b < 8; ++b) {
								bits |= static_cast<std::uint64_t>(coords[c * 8 + b]) << (8 * (wkbLE ? b : 7 - b));
							}
							std::memcpy(&value, &bits, sizeof(value));
							if (!std::isnan(value)) {
								allNaN = false;
							}
						}
						if (isEmpty && !allNaN) {
							AddIssue("几何", location + "的空Point坐标非NaN（Requirement 152）");
						}
						if (!isEmpty && allNaN) {
							AddIssue("几何", location + "的Point坐标为NaN但未置空标志（Requirement 152）");
						}
					}
					if (wkbType != 1006 && wkbType != 6) {
						CoreGeometryCodec codec;
						std::unique_ptr<geo3dml::Geometry> decoded(codec.Decode(data, size, &factory));
						if (decoded == nullptr) {
							AddIssue("几何", location + "的WKB载荷解码失败：" + codec.Error());
						}
					}
				}
				step = statement.Step();
			}
		}
		if (!TableExists("g3d_shape")) {
			return true;
		}
		ShapeStore shapes(container_);
		SQLiteStatement shapeStatement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, kind, shape FROM g3d_shape;", shapeStatement)) {
			AddIssue("几何", "无法查询g3d_shape");
			return false;
		}
		StepResult shapeStep = shapeStatement.Step();
		while (shapeStep == StepResult::Row) {
			std::int64_t shapeRowId = shapeStatement.ColumnInt64(0);
			std::string shapeId = shapeStatement.ColumnText(1);
			std::string kind = shapeStatement.ColumnText(2);
			bool hasBlob = !shapeStatement.IsColumnNull(3);
			if (IsCoreKind(kind) || kind == "RectifiedGrid") {
				if (hasBlob) {
					AddIssue("几何", shapeId + "为" + kind + "，不应有WKB载荷");
				}
				shapeStep = shapeStatement.Step();
				continue;
			}
			unsigned int expectedType = WKBTypeOfKind(kind);
			if (expectedType == 0) {
				AddIssue("几何", shapeId + "的kind非法：" + kind);
				shapeStep = shapeStatement.Step();
				continue;
			}
			std::string wkbBytes;
			if (!shapes.ReadShapeBytes(shapeRowId, wkbBytes)) {
				AddIssue("几何", shapeId + "的WKB读取失败：" + shapes.Error());
				shapeStep = shapeStatement.Step();
				continue;
			}
			if (wkbBytes.size() < 5) {
				AddIssue("几何", shapeId + "的WKB字节流过短");
				shapeStep = shapeStatement.Step();
				continue;
			}
			const unsigned char* bytes = reinterpret_cast<const unsigned char*>(wkbBytes.data());
			bool littleEndian = (bytes[0] == 1);
			unsigned int wkbType = 0;
			for (int i = 0; i < 4; ++i) {
				wkbType |= static_cast<unsigned int>(bytes[1 + i]) << (8 * (littleEndian ? i : 3 - i));
			}
			if (wkbType != expectedType) {
				AddIssue("几何", shapeId + "的wkbType（" + std::to_string(wkbType) + "）与kind（" + kind + "）不符");
			}
			Geo3DMLWKBCodec codec;
			std::unique_ptr<geo3dml::Geometry> decoded(codec.Decode(wkbBytes.data(), static_cast<int>(wkbBytes.size()), &factory));
			if (decoded == nullptr) {
				AddIssue("几何", shapeId + "的WKB解码失败：" + codec.Error());
			}
			shapeStep = shapeStatement.Step();
		}
		return true;
	}

	bool Validator::CheckIndexes() {
		for (const std::string& tableName : FeatureTableNames()) {
			std::string rtree = "rtree_" + tableName + "_geom";
			if (!TableExists(rtree)) {
				AddIssue("索引", "要素表缺少二维RTree索引：" + rtree);
				continue;
			}
			const char* requiredSuffixes[] = { "insert", "update2", "update4", "update5", "update6", "update7", "delete" };
			for (const char* suffix : requiredSuffixes) {
				if (!TriggerExists(rtree + "_" + suffix)) {
					AddIssue("索引", "缺少1.4触发器：" + rtree + "_" + suffix);
				}
			}
			if (TriggerExists(rtree + "_update1") || TriggerExists(rtree + "_update3")) {
				AddIssue("索引", "存在已弃用触发器（update1/update3）：" + rtree);
			}
			const char* contentsSuffixes[] = { "insert", "update", "delete" };
			for (const char* suffix : contentsSuffixes) {
				if (!TriggerExists(tableName + "_contents_" + suffix)) {
					AddIssue("索引", "缺少contents维护触发器：" + tableName + "_contents_" + suffix);
				}
			}
			SQLiteStatement statement;
			if (!container_.Connection().Prepare(
				"SELECT r.id, r.minx, r.maxx, r.miny, r.maxy, f.geom FROM " + QuoteIdentifier(rtree) + " r JOIN "
				+ QuoteIdentifier(tableName) + " f ON f.fid = r.id;", statement)) {
				AddIssue("索引", "无法查询索引包络");
				continue;
			}
			StepResult step = statement.Step();
			while (step == StepResult::Row) {
				int size = 0;
				const void* data = statement.IsColumnNull(5) ? nullptr : statement.ColumnBlob(5, size);
				geo3dml::Box3D envelope;
				bool isEmpty = false;
				if (data != nullptr && CoreGeometryCodec::ReadEnvelope(data, size, envelope, isEmpty) && !isEmpty && envelope.IsValid()) {
					double tolerance = 1e-6;
					if (statement.ColumnDouble(1) > envelope.min.x + tolerance
						|| statement.ColumnDouble(2) < envelope.max.x - tolerance
						|| statement.ColumnDouble(3) > envelope.min.y + tolerance
						|| statement.ColumnDouble(4) < envelope.max.y - tolerance) {
						AddIssue("索引", rtree + "行" + std::to_string(statement.ColumnInt64(0)) + "的包络未覆盖实际几何");
					}
				}
				step = statement.Step();
			}
		}
		if (TableExists("g3d_shape")) {
			if (!TableExists("rtree_g3d_shape_bbox")) {
				AddIssue("索引", "g3d_shape缺少三维RTree索引：rtree_g3d_shape_bbox");
				return true;
			}
			const char* shapeTriggerSuffixes[] = { "insert", "update", "update_empty", "delete" };
			for (const char* suffix : shapeTriggerSuffixes) {
				if (!TriggerExists(std::string("rtree_g3d_shape_bbox_") + suffix)) {
					AddIssue("索引", "缺少三维索引维护触发器：rtree_g3d_shape_bbox_" + std::string(suffix));
				}
			}
			SQLiteStatement statement;
			if (!container_.Connection().Prepare(
				"SELECT r.id, r.minx, r.maxx, r.miny, r.maxy, r.minz, r.maxz, s.min_x, s.max_x, s.min_y, s.max_y, s.min_z, s.max_z"
				" FROM rtree_g3d_shape_bbox r JOIN g3d_shape s ON s.id = r.id;", statement)) {
				AddIssue("索引", "无法查询三维索引包络");
				return false;
			}
			StepResult step = statement.Step();
			while (step == StepResult::Row) {
				double tolerance = 1e-6;
				bool covered = statement.ColumnDouble(1) <= statement.ColumnDouble(7) + tolerance
					&& statement.ColumnDouble(2) >= statement.ColumnDouble(8) - tolerance
					&& statement.ColumnDouble(3) <= statement.ColumnDouble(9) + tolerance
					&& statement.ColumnDouble(4) >= statement.ColumnDouble(10) - tolerance
					&& statement.ColumnDouble(5) <= statement.ColumnDouble(11) + tolerance
					&& statement.ColumnDouble(6) >= statement.ColumnDouble(12) - tolerance;
				if (!covered) {
					AddIssue("索引", "rtree_g3d_shape_bbox行" + std::to_string(statement.ColumnInt64(0)) + "的包络未覆盖实际几何");
				}
				step = statement.Step();
			}
		}
		return true;
	}

	bool Validator::CheckRTE() {
		if (!TableExists("g3d_style_texture")) {
			return true;
		}
		int relationCount = 0;
		if (!QueryInt(container_.Connection(),
			"SELECT COUNT(*) FROM gpkgext_relations WHERE base_table_name = 'g3d_style' AND related_table_name = 'g3d_texture' AND relation_name = 'media' AND mapping_table_name = 'g3d_style_texture';",
			relationCount) || relationCount != 1) {
			AddIssue("RTE", "缺少样式-纹理media关系登记");
		}
		const char* attributeTables[] = { "g3d_style", "g3d_texture" };
		for (const char* tableName : attributeTables) {
			int contentsCount = 0;
			if (!QueryInt(container_.Connection(),
				std::string("SELECT COUNT(*) FROM gpkg_contents WHERE table_name = '") + tableName + "' AND data_type = 'attributes';",
				contentsCount) || contentsCount != 1) {
				AddIssue("RTE", std::string(tableName) + "未登记gpkg_contents（attributes）");
			}
		}
		return true;
	}

	bool Validator::IsOK() const {
		return issues_.empty();
	}

	const std::vector<std::string>& Validator::Issues() const {
		return issues_;
	}

	std::string Validator::Error() const {
		if (issues_.empty()) {
			return std::string();
		}
		std::string message;
		for (const std::string& issue : issues_) {
			if (!message.empty()) {
				message += "\n";
			}
			message += issue;
		}
		return message;
	}
}
