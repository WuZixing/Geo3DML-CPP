#include "SpatialIndexBuilder.h"
#include "CoreGeometryCodec.h"

#include <sqlite3.h>
#include <cmath>
#include <cstdint>

namespace g3dsqlite {

	namespace {

		double EnvelopeMargin(double value) {
			return std::max(1e-3, std::fabs(value) * 1e-6);
		}

		void EnvelopeFunction(sqlite3_context* context, int argc, sqlite3_value** argv) {
			if (argc != 1 || sqlite3_value_type(argv[0]) == SQLITE_NULL) {
				sqlite3_result_null(context);
				return;
			}
			const void* blob = sqlite3_value_blob(argv[0]);
			int size = sqlite3_value_bytes(argv[0]);
			geo3dml::Box3D envelope;
			bool isEmpty = false;
			if (!CoreGeometryCodec::ReadEnvelope(blob, size, envelope, isEmpty) || isEmpty || envelope.IsEmpty()) {
				sqlite3_result_null(context);
				return;
			}
			int component = static_cast<int>(reinterpret_cast<std::intptr_t>(sqlite3_user_data(context)));
			double value = 0;
			bool isMin = true;
			switch (component) {
			case 0:
				value = envelope.min.x;
				break;
			case 1:
				value = envelope.max.x;
				isMin = false;
				break;
			case 2:
				value = envelope.min.y;
				break;
			default:
				value = envelope.max.y;
				isMin = false;
				break;
			}
			double margin = EnvelopeMargin(value);
			sqlite3_result_double(context, isMin ? value - margin : value + margin);
		}

		void IsEmptyFunction(sqlite3_context* context, int argc, sqlite3_value** argv) {
			if (argc != 1 || sqlite3_value_type(argv[0]) == SQLITE_NULL) {
				sqlite3_result_int(context, 1);
				return;
			}
			const void* blob = sqlite3_value_blob(argv[0]);
			int size = sqlite3_value_bytes(argv[0]);
			geo3dml::Box3D envelope;
			bool isEmpty = false;
			if (!CoreGeometryCodec::ReadEnvelope(blob, size, envelope, isEmpty)) {
				sqlite3_result_int(context, 1);
				return;
			}
			sqlite3_result_int(context, isEmpty ? 1 : 0);
		}

		std::string FeatureIndexTriggersSQL(const std::string& tableName) {
			std::string rtree = "rtree_" + tableName + "_geom";
			std::string sql;
			sql += "CREATE TRIGGER " + rtree + "_insert AFTER INSERT ON \"" + tableName + "\"\n"
				"  WHEN (NEW.geom NOT NULL AND NOT ST_IsEmpty(NEW.geom))\n"
				"BEGIN\n"
				"  INSERT OR REPLACE INTO " + rtree + " VALUES (\n"
				"    NEW.fid,\n"
				"    ST_MinX(NEW.geom), ST_MaxX(NEW.geom),\n"
				"    ST_MinY(NEW.geom), ST_MaxY(NEW.geom)\n"
				"  );\n"
				"END;\n";
			sql += "CREATE TRIGGER " + rtree + "_update2 AFTER UPDATE OF geom ON \"" + tableName + "\"\n"
				"  WHEN OLD.fid = NEW.fid AND\n"
				"       (NEW.geom ISNULL OR ST_IsEmpty(NEW.geom))\n"
				"BEGIN\n"
				"  DELETE FROM " + rtree + " WHERE id = OLD.fid;\n"
				"END;\n";
			sql += "CREATE TRIGGER " + rtree + "_update4 AFTER UPDATE ON \"" + tableName + "\"\n"
				"  WHEN OLD.fid != NEW.fid AND\n"
				"       (NEW.geom ISNULL OR ST_IsEmpty(NEW.geom))\n"
				"BEGIN\n"
				"  DELETE FROM " + rtree + " WHERE id IN (OLD.fid, NEW.fid);\n"
				"END;\n";
			sql += "CREATE TRIGGER " + rtree + "_update5 AFTER UPDATE ON \"" + tableName + "\"\n"
				"  WHEN OLD.fid != NEW.fid AND\n"
				"       (NEW.geom NOTNULL AND NOT ST_IsEmpty(NEW.geom))\n"
				"BEGIN\n"
				"  DELETE FROM " + rtree + " WHERE id = OLD.fid;\n"
				"  INSERT OR REPLACE INTO " + rtree + " VALUES (\n"
				"    NEW.fid,\n"
				"    ST_MinX(NEW.geom), ST_MaxX(NEW.geom),\n"
				"    ST_MinY(NEW.geom), ST_MaxY(NEW.geom)\n"
				"  );\n"
				"END;\n";
			sql += "CREATE TRIGGER " + rtree + "_update6 AFTER UPDATE OF geom ON \"" + tableName + "\"\n"
				"  WHEN OLD.fid = NEW.fid AND\n"
				"       (NEW.geom NOTNULL AND NOT ST_IsEmpty(NEW.geom)) AND\n"
				"       (OLD.geom NOTNULL AND NOT ST_IsEmpty(OLD.geom))\n"
				"BEGIN\n"
				"  UPDATE " + rtree + " SET\n"
				"    minx = ST_MinX(NEW.geom),\n"
				"    maxx = ST_MaxX(NEW.geom),\n"
				"    miny = ST_MinY(NEW.geom),\n"
				"    maxy = ST_MaxY(NEW.geom)\n"
				"  WHERE id = NEW.fid;\n"
				"END;\n";
			sql += "CREATE TRIGGER " + rtree + "_update7 AFTER UPDATE OF geom ON \"" + tableName + "\"\n"
				"  WHEN OLD.fid = NEW.fid AND\n"
				"       (NEW.geom NOTNULL AND NOT ST_IsEmpty(NEW.geom)) AND\n"
				"       (OLD.geom ISNULL OR ST_IsEmpty(OLD.geom))\n"
				"BEGIN\n"
				"  INSERT INTO " + rtree + " VALUES (\n"
				"    NEW.fid,\n"
				"    ST_MinX(NEW.geom), ST_MaxX(NEW.geom),\n"
				"    ST_MinY(NEW.geom), ST_MaxY(NEW.geom)\n"
				"  );\n"
				"END;\n";
			sql += "CREATE TRIGGER " + rtree + "_delete AFTER DELETE ON \"" + tableName + "\"\n"
				"  WHEN OLD.geom NOT NULL\n"
				"BEGIN\n"
				"  DELETE FROM " + rtree + " WHERE id = OLD.fid;\n"
				"END;\n";
			return sql;
		}

		std::string ContentsMaintenanceTriggersSQL(const std::string& tableName) {
			std::string sql;
			const char* events[] = { "INSERT", "UPDATE", "DELETE" };
			const char* suffixes[] = { "insert", "update", "delete" };
			for (int i = 0; i < 3; ++i) {
				sql += "CREATE TRIGGER \"" + tableName + "_contents_" + suffixes[i] + "\" AFTER " + events[i] + " ON \"" + tableName + "\"\n"
					"BEGIN\n"
					"  UPDATE gpkg_contents SET last_change = strftime('%Y-%m-%dT%H:%M:%fZ','now') WHERE table_name = '" + tableName + "';\n"
					"END;\n";
			}
			return sql;
		}

		std::string ShapeIndexTriggersSQL() {
			const char* expandedValues =
				"    NEW.id,\n"
				"    NEW.min_x - MAX(0.001, ABS(NEW.min_x) * 0.000001), NEW.max_x + MAX(0.001, ABS(NEW.max_x) * 0.000001),\n"
				"    NEW.min_y - MAX(0.001, ABS(NEW.min_y) * 0.000001), NEW.max_y + MAX(0.001, ABS(NEW.max_y) * 0.000001),\n"
				"    NEW.min_z - MAX(0.001, ABS(NEW.min_z) * 0.000001), NEW.max_z + MAX(0.001, ABS(NEW.max_z) * 0.000001)\n";
			std::string sql;
			sql += std::string("CREATE TRIGGER rtree_g3d_shape_bbox_insert AFTER INSERT ON g3d_shape\n")
				+ "  WHEN NEW.min_x IS NOT NULL\n"
				+ "BEGIN\n"
				+ "  INSERT OR REPLACE INTO rtree_g3d_shape_bbox VALUES (\n"
				+ expandedValues
				+ "  );\n"
				+ "END;\n";
			sql += std::string("CREATE TRIGGER rtree_g3d_shape_bbox_update AFTER UPDATE ON g3d_shape\n")
				+ "  WHEN NEW.min_x IS NOT NULL\n"
				+ "BEGIN\n"
				+ "  INSERT OR REPLACE INTO rtree_g3d_shape_bbox VALUES (\n"
				+ expandedValues
				+ "  );\n"
				+ "END;\n";
			sql += "CREATE TRIGGER rtree_g3d_shape_bbox_update_empty AFTER UPDATE ON g3d_shape\n"
				"  WHEN NEW.min_x IS NULL\n"
				"BEGIN\n"
				"  DELETE FROM rtree_g3d_shape_bbox WHERE id = NEW.id;\n"
				"END;\n";
			sql += "CREATE TRIGGER rtree_g3d_shape_bbox_delete AFTER DELETE ON g3d_shape\n"
				"BEGIN\n"
				"  DELETE FROM rtree_g3d_shape_bbox WHERE id = OLD.id;\n"
				"END;\n";
			return sql;
		}

	}

	SpatialIndexBuilder::SpatialIndexBuilder(Container& container) : container_(container) {
	}

	bool SpatialIndexBuilder::RegisterGeometryFunctions() {
		SetStatus(true);
		if (geometryFunctionsRegistered_) {
			return true;
		}
		sqlite3* db = container_.Connection().Handle();
		const char* functionNames[] = { "ST_MinX", "ST_MaxX", "ST_MinY", "ST_MaxY" };
		for (int i = 0; i < 4; ++i) {
			int result = sqlite3_create_function_v2(db, functionNames[i], 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC,
				reinterpret_cast<void*>(static_cast<std::intptr_t>(i)), EnvelopeFunction, nullptr, nullptr, nullptr);
			if (result != SQLITE_OK) {
				SetStatus(false, std::string("注册SQL函数失败：") + functionNames[i] + "（" + sqlite3_errstr(result) + "：" + sqlite3_errmsg(db) + "）");
				return false;
			}
		}
		int result = sqlite3_create_function_v2(db, "ST_IsEmpty", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC,
			nullptr, IsEmptyFunction, nullptr, nullptr, nullptr);
		if (result != SQLITE_OK) {
			SetStatus(false, "注册SQL函数失败：ST_IsEmpty");
			return false;
		}
		geometryFunctionsRegistered_ = true;
		return true;
	}

	bool SpatialIndexBuilder::BuildFeatureTableIndex(const std::string& tableName) {
		SetStatus(true);
		if (!RegisterGeometryFunctions()) {
			return false;
		}
		std::string rtree = "rtree_" + tableName + "_geom";
		if (!container_.Connection().Execute("CREATE VIRTUAL TABLE \"" + rtree + "\" USING rtree(id, minx, maxx, miny, maxy);")) {
			SetStatus(false, "创建要素RTree失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.Connection().Execute(FeatureIndexTriggersSQL(tableName))) {
			SetStatus(false, "创建要素RTree触发器失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.Connection().Execute(ContentsMaintenanceTriggersSQL(tableName))) {
			SetStatus(false, "创建contents维护触发器失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.Connection().Execute("INSERT OR REPLACE INTO \"" + rtree + "\" SELECT fid, ST_MinX(geom), ST_MaxX(geom), ST_MinY(geom), ST_MaxY(geom) FROM \"" + tableName + "\" WHERE geom NOT NULL AND NOT ST_IsEmpty(geom);")) {
			SetStatus(false, "初始装载要素RTree失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.IsExtensionRegistered(tableName, "geom", "gpkg_rtree_index")) {
			if (!container_.RegisterExtension(tableName, "geom", "gpkg_rtree_index", "write-only", Container::RTreeExtensionDefinitionURI)) {
				SetStatus(false, "登记gpkg_rtree_index扩展失败：" + container_.Error());
				return false;
			}
		}
		return true;
	}

	bool SpatialIndexBuilder::BuildShapeIndex() {
		SetStatus(true);
		if (!container_.Connection().Execute("CREATE VIRTUAL TABLE rtree_g3d_shape_bbox USING rtree(id, minx, maxx, miny, maxy, minz, maxz);")) {
			SetStatus(false, "创建几何三维RTree失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.Connection().Execute(ShapeIndexTriggersSQL())) {
			SetStatus(false, "创建几何三维RTree触发器失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.Connection().Execute(
			"INSERT OR REPLACE INTO rtree_g3d_shape_bbox SELECT id,"
			" min_x - MAX(0.001, ABS(min_x) * 0.000001), max_x + MAX(0.001, ABS(max_x) * 0.000001),"
			" min_y - MAX(0.001, ABS(min_y) * 0.000001), max_y + MAX(0.001, ABS(max_y) * 0.000001),"
			" min_z - MAX(0.001, ABS(min_z) * 0.000001), max_z + MAX(0.001, ABS(max_z) * 0.000001)"
			" FROM g3d_shape WHERE min_x IS NOT NULL;")) {
			SetStatus(false, "初始装载几何三维RTree失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.IsExtensionRegistered("rtree_g3d_shape_bbox", "", Container::ExtensionName)) {
			if (!container_.RegisterExtension("rtree_g3d_shape_bbox", "", Container::ExtensionName, "write-only", Container::ExtensionDefinitionURI)) {
				SetStatus(false, "登记三维RTree扩展失败：" + container_.Error());
				return false;
			}
		}
		return true;
	}

	bool SpatialIndexBuilder::IsOK() const {
		return isOK_;
	}

	std::string SpatialIndexBuilder::Error() const {
		return errorMessage_;
	}

	void SpatialIndexBuilder::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
