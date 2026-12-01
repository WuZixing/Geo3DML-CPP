#include "ShapeStore.h"
#include "BlobCompression.h"
#include "Geo3DMLWKBCodec.h"
#include "ShapeParams.h"

#include <geo3dml/Annotation.h>
#include <geo3dml/ObjectFactory.h>
#include <geo3dml/RectifiedGrid.h>
#include <algorithm>

namespace g3dsqlite {

	namespace {

		const char* const ShapeSchemaSQL = R"SQL(
CREATE TABLE IF NOT EXISTS g3d_shape (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  feature_table TEXT NOT NULL,
  feature_fid INTEGER NOT NULL,
  kind TEXT NOT NULL,
  srs_id INTEGER REFERENCES gpkg_spatial_ref_sys(srs_id),
  params TEXT,
  shape BLOB,
  compressed INTEGER NOT NULL DEFAULT 0,
  chunked INTEGER NOT NULL DEFAULT 0,
  min_x DOUBLE, min_y DOUBLE, min_z DOUBLE,
  max_x DOUBLE, max_y DOUBLE, max_z DOUBLE,
  UNIQUE(feature_table, feature_fid)
);
CREATE TABLE IF NOT EXISTS g3d_shape_chunk (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  shape_id INTEGER NOT NULL REFERENCES g3d_shape(id) ON DELETE CASCADE,
  chunk_no INTEGER NOT NULL,
  data BLOB NOT NULL,
  UNIQUE(shape_id, chunk_no)
);
)SQL";

		constexpr int ChunkSizeBytes = 16 * 1024 * 1024;

		const char* const RecordColumns = "id, g3d_id, feature_table, feature_fid, kind, srs_id, params, compressed, chunked, min_x, min_y, min_z, max_x, max_y, max_z";

		bool BindBounds(SQLiteStatement& statement, int startIndex, const geo3dml::Box3D& bounds) {
			if (bounds.IsEmpty()) {
				return statement.BindNull(startIndex) && statement.BindNull(startIndex + 1) && statement.BindNull(startIndex + 2)
					&& statement.BindNull(startIndex + 3) && statement.BindNull(startIndex + 4) && statement.BindNull(startIndex + 5);
			}
			return statement.BindDouble(startIndex, bounds.min.x) && statement.BindDouble(startIndex + 1, bounds.min.y) && statement.BindDouble(startIndex + 2, bounds.min.z)
				&& statement.BindDouble(startIndex + 3, bounds.max.x) && statement.BindDouble(startIndex + 4, bounds.max.y) && statement.BindDouble(startIndex + 5, bounds.max.z);
		}

	}

	ShapeStore::ShapeStore(Container& container) : container_(container) {
	}

	bool ShapeStore::EnsureSchema() {
		SetStatus(true);
		if (!container_.Connection().Execute(ShapeSchemaSQL)) {
			SetStatus(false, "创建几何注册表失败：" + container_.Connection().Error());
			return false;
		}
		const char* shapeTables[] = { "g3d_shape", "g3d_shape_chunk" };
		for (const char* tableName : shapeTables) {
			if (!container_.IsExtensionRegistered(tableName, "", Container::ExtensionName)) {
				if (!container_.RegisterExtension(tableName, "", Container::ExtensionName, "read-write", Container::ExtensionDefinitionURI)) {
					SetStatus(false, "登记几何注册表扩展失败：" + container_.Error());
					return false;
				}
			}
		}
		return true;
	}

	bool ShapeStore::WriteShape(const geo3dml::Geometry* geometry, const std::string& featureTable, std::int64_t featureFid,
		int srsId, const ShapeWriteOptions& options, std::int64_t& shapeRowId) {
		SetStatus(true);
		if (geometry == nullptr) {
			SetStatus(false, "几何对象为空");
			return false;
		}
		if (geometry->GetID().empty()) {
			SetStatus(false, "几何对象缺少ID，无法登记g3d_shape.g3d_id");
			return false;
		}
		std::string kind = geo3dml::ObjectFactory::TypeNameOfGeometry(const_cast<geo3dml::Geometry*>(geometry));
		if (kind.empty()) {
			SetStatus(false, "无法识别的几何类型");
			return false;
		}
		std::string params;
		if (const geo3dml::Annotation* annotation = dynamic_cast<const geo3dml::Annotation*>(geometry)) {
			std::vector<std::string> labels;
			int pointCount = annotation->GetPointCount();
			for (int i = 0; i < pointCount; ++i) {
				labels.push_back(annotation->GetLabelOfPointAt(i));
			}
			params = shape_params::AnnotationLabels(labels);
		} else if (const geo3dml::RectifiedGrid* grid = dynamic_cast<const geo3dml::RectifiedGrid*>(geometry)) {
			params = shape_params::RectifiedGridParams(*grid);
		}
		std::string wkbBytes;
		if (Geo3DMLWKBCodec::IsWKBExtendedGeometry(geometry)) {
			Geo3DMLWKBCodec codec;
			if (!codec.Encode(geometry, wkbBytes)) {
				SetStatus(false, "几何WKB编码失败：" + codec.Error());
				return false;
			}
		}
		geo3dml::Box3D bounds = geometry->GetMinimumBoundingRectangle();
		return InsertShapeRow(geometry->GetID(), kind, params, bounds, featureTable, featureFid, srsId, wkbBytes, options, shapeRowId);
	}

	bool ShapeStore::WriteShapeBytes(const std::string& g3dId, const std::string& kind, const void* wkbBytes, int size, const std::string& params,
		const geo3dml::Box3D& bounds, const std::string& featureTable, std::int64_t featureFid,
		int srsId, const ShapeWriteOptions& options, std::int64_t& shapeRowId) {
		SetStatus(true);
		if (g3dId.empty()) {
			SetStatus(false, "几何对象ID为空");
			return false;
		}
		if (kind.empty()) {
			SetStatus(false, "几何类型名为空");
			return false;
		}
		std::string payload;
		if (wkbBytes != nullptr && size > 0) {
			payload.assign(static_cast<const char*>(wkbBytes), static_cast<size_t>(size));
		}
		return InsertShapeRow(g3dId, kind, params, bounds, featureTable, featureFid, srsId, payload, options, shapeRowId);
	}

	bool ShapeStore::InsertShapeRow(const std::string& g3dId, const std::string& kind, const std::string& params,
		const geo3dml::Box3D& bounds, const std::string& featureTable, std::int64_t featureFid, int srsId,
		const std::string& payload, const ShapeWriteOptions& options, std::int64_t& shapeRowId) {
		std::string stored = payload;
		bool compressed = false;
		if (!stored.empty() && options.compressBlobs) {
			std::string compressedBytes;
			if (!BlobCompression::Compress(stored.data(), static_cast<int>(stored.size()), compressedBytes)) {
				SetStatus(false, "几何BLOB压缩失败");
				return false;
			}
			stored.swap(compressedBytes);
			compressed = true;
		}
		int thresholdMB = std::max(1, options.chunkThresholdMB);
		bool chunked = static_cast<std::int64_t>(stored.size()) > static_cast<std::int64_t>(thresholdMB) * 1024 * 1024;
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_shape (g3d_id, feature_table, feature_fid, kind, srs_id, params, shape, compressed, chunked, min_x, min_y, min_z, max_x, max_y, max_z) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_shape插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, g3dId)
			&& statement.BindText(2, featureTable)
			&& statement.BindInt64(3, featureFid)
			&& statement.BindText(4, kind)
			&& statement.BindInt(5, srsId)
			&& (params.empty() ? statement.BindNull(6) : statement.BindText(6, params))
			&& (chunked || stored.empty() ? statement.BindNull(7) : statement.BindBlob(7, stored.data(), static_cast<int>(stored.size())))
			&& statement.BindInt(8, compressed ? 1 : 0)
			&& statement.BindInt(9, chunked ? 1 : 0)
			&& BindBounds(statement, 10, bounds);
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入g3d_shape失败：" + statement.Error());
			return false;
		}
		shapeRowId = container_.Connection().LastInsertRowId();
		if (chunked) {
			SQLiteStatement chunkStatement;
			if (!container_.Connection().Prepare("INSERT INTO g3d_shape_chunk (shape_id, chunk_no, data) VALUES (?, ?, ?);", chunkStatement)) {
				SetStatus(false, "预编译g3d_shape_chunk插入语句失败：" + container_.Connection().Error());
				return false;
			}
			int chunkNo = 0;
			for (size_t offset = 0; offset < stored.size(); offset += ChunkSizeBytes) {
				int chunkSize = static_cast<int>(std::min<size_t>(ChunkSizeBytes, stored.size() - offset));
				if (!chunkStatement.Reset()
					|| !chunkStatement.BindInt64(1, shapeRowId) || !chunkStatement.BindInt(2, chunkNo)
					|| !chunkStatement.BindBlob(3, stored.data() + offset, chunkSize)
					|| chunkStatement.Step() != StepResult::Done) {
					SetStatus(false, "写入几何分块失败：" + chunkStatement.Error());
					return false;
				}
				++chunkNo;
			}
		}
		return true;
	}

	bool ShapeStore::ReadShapeBytes(std::int64_t shapeRowId, std::string& wkbBytes) {
		SetStatus(true);
		wkbBytes.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT shape, compressed, chunked FROM g3d_shape WHERE id = ?;", statement)) {
			SetStatus(false, "预编译几何BLOB查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt64(1, shapeRowId)) {
			SetStatus(false, "绑定几何BLOB查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step == StepResult::Done) {
			SetStatus(false, "几何注册行不存在：" + std::to_string(shapeRowId));
			return false;
		}
		if (step != StepResult::Row) {
			SetStatus(false, "查询几何BLOB失败：" + statement.Error());
			return false;
		}
		bool compressed = statement.ColumnInt(1) != 0;
		bool chunked = statement.ColumnInt(2) != 0;
		if (!chunked) {
			if (!statement.IsColumnNull(0)) {
				int size = 0;
				const void* data = statement.ColumnBlob(0, size);
				wkbBytes.assign(static_cast<const char*>(data), static_cast<size_t>(size));
			}
		} else {
			SQLiteStatement chunkStatement;
			if (!container_.Connection().Prepare("SELECT data FROM g3d_shape_chunk WHERE shape_id = ? ORDER BY chunk_no;", chunkStatement)) {
				SetStatus(false, "预编译几何分块查询失败：" + container_.Connection().Error());
				return false;
			}
			if (!chunkStatement.BindInt64(1, shapeRowId)) {
				SetStatus(false, "绑定几何分块查询参数失败：" + chunkStatement.Error());
				return false;
			}
			StepResult chunkStep = chunkStatement.Step();
			while (chunkStep == StepResult::Row) {
				int size = 0;
				const void* data = chunkStatement.ColumnBlob(0, size);
				wkbBytes.append(static_cast<const char*>(data), static_cast<size_t>(size));
				chunkStep = chunkStatement.Step();
			}
			if (chunkStep != StepResult::Done) {
				SetStatus(false, "读取几何分块失败：" + chunkStatement.Error());
				return false;
			}
		}
		if (compressed) {
			std::string raw;
			if (!BlobCompression::Decompress(wkbBytes.data(), static_cast<int>(wkbBytes.size()), raw)) {
				SetStatus(false, "几何BLOB解压失败");
				return false;
			}
			wkbBytes.swap(raw);
		}
		return true;
	}

	bool ShapeStore::ReadRecordColumns(const SQLiteStatement& statement, ShapeRecord& record) {
		record.rowId = statement.ColumnInt64(0);
		record.g3dId = statement.IsColumnNull(1) ? std::string() : statement.ColumnText(1);
		record.featureTable = statement.ColumnText(2);
		record.featureFid = statement.ColumnInt64(3);
		record.kind = statement.ColumnText(4);
		record.srsId = statement.IsColumnNull(5) ? 0 : statement.ColumnInt(5);
		record.params = statement.IsColumnNull(6) ? std::string() : statement.ColumnText(6);
		record.compressed = statement.ColumnInt(7) != 0;
		record.chunked = statement.ColumnInt(8) != 0;
		if (statement.IsColumnNull(9) || statement.IsColumnNull(12)) {
			record.bounds = geo3dml::Box3D();
		} else {
			record.bounds = geo3dml::Box3D(
				geo3dml::Point3D(statement.ColumnDouble(9), statement.ColumnDouble(10), statement.ColumnDouble(11)),
				geo3dml::Point3D(statement.ColumnDouble(12), statement.ColumnDouble(13), statement.ColumnDouble(14)));
		}
		return true;
	}

	bool ShapeStore::FindShapeByFeature(const std::string& featureTable, std::int64_t featureFid, ShapeRecord& record) {
		SetStatus(true);
		record = ShapeRecord();
		std::string sql = "SELECT ";
		sql += RecordColumns;
		sql += " FROM g3d_shape WHERE feature_table = ? AND feature_fid = ?;";
		SQLiteStatement statement;
		if (!container_.Connection().Prepare(sql, statement)) {
			SetStatus(false, "预编译几何注册查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, featureTable) || !statement.BindInt64(2, featureFid)) {
			SetStatus(false, "绑定几何注册查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step == StepResult::Done) {
			return true;
		}
		if (step != StepResult::Row) {
			SetStatus(false, "查询几何注册行失败：" + statement.Error());
			return false;
		}
		return ReadRecordColumns(statement, record);
	}

	bool ShapeStore::ReadShapeRecord(std::int64_t shapeRowId, ShapeRecord& record) {
		SetStatus(true);
		record = ShapeRecord();
		std::string sql = "SELECT ";
		sql += RecordColumns;
		sql += " FROM g3d_shape WHERE id = ?;";
		SQLiteStatement statement;
		if (!container_.Connection().Prepare(sql, statement)) {
			SetStatus(false, "预编译几何注册查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt64(1, shapeRowId)) {
			SetStatus(false, "绑定几何注册查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step == StepResult::Done) {
			SetStatus(false, "几何注册行不存在：" + std::to_string(shapeRowId));
			return false;
		}
		if (step != StepResult::Row) {
			SetStatus(false, "查询几何注册行失败：" + statement.Error());
			return false;
		}
		return ReadRecordColumns(statement, record);
	}

	bool ShapeStore::IsOK() const {
		return isOK_;
	}

	std::string ShapeStore::Error() const {
		return errorMessage_;
	}

	void ShapeStore::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
