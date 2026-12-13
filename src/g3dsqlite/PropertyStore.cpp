#include "PropertyStore.h"
#include "BlobCompression.h"
#include "GeometryElementCount.h"
#include "PropertyValueCodec.h"

#include <algorithm>

namespace g3dsqlite {

	namespace {

		const char* const PropertySchemaSQL = R"SQL(
CREATE TABLE IF NOT EXISTS g3d_property (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  target_shape_g3d_id TEXT NOT NULL REFERENCES g3d_shape(g3d_id),
  sampling_target TEXT NOT NULL
    CHECK (sampling_target IN ('Vertex','Edge','Face','Voxel')),
  version_no TEXT,
  version_timestamp TEXT
);
CREATE TABLE IF NOT EXISTS g3d_property_field (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  property_id INTEGER NOT NULL REFERENCES g3d_property(id) ON DELETE CASCADE,
  field_index INTEGER NOT NULL,
  name TEXT NOT NULL,
  label TEXT,
  value_type TEXT NOT NULL
    CHECK (value_type IN ('Text','Integer','Double','Boolean','Category','Object')),
  uom TEXT,
  definition TEXT,
  description TEXT,
  no_data_value TEXT,
  UNIQUE(property_id, field_index),
  UNIQUE(property_id, name)
);
CREATE TABLE IF NOT EXISTS g3d_property_values (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  property_field_id INTEGER NOT NULL UNIQUE REFERENCES g3d_property_field(id) ON DELETE CASCADE,
  value_count INTEGER NOT NULL,
  encoding TEXT NOT NULL CHECK (encoding IN ('f64','i32','u8','text')),
  compressed INTEGER NOT NULL DEFAULT 0,
  chunked INTEGER NOT NULL DEFAULT 0,
  "values" BLOB
);
CREATE TABLE IF NOT EXISTS g3d_property_values_chunk (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  property_values_id INTEGER NOT NULL REFERENCES g3d_property_values(id) ON DELETE CASCADE,
  chunk_no INTEGER NOT NULL,
  data BLOB NOT NULL,
  UNIQUE(property_values_id, chunk_no)
);
)SQL";

		constexpr int ChunkSizeBytes = 16 * 1024 * 1024;

		bool BindTextOrNull(SQLiteStatement& statement, int index, const std::string& value) {
			return value.empty() ? statement.BindNull(index) : statement.BindText(index, value);
		}

		std::string ColumnTextOrEmpty(const SQLiteStatement& statement, int index) {
			return statement.IsColumnNull(index) ? std::string() : statement.ColumnText(index);
		}

		std::string EncodingOfFieldType(geo3dml::Field::ValueType type) {
			switch (type) {
			case geo3dml::Field::Double:
				return "f64";
			case geo3dml::Field::Integer:
				return "i32";
			case geo3dml::Field::Boolean:
				return "u8";
			case geo3dml::Field::Text:
			case geo3dml::Field::Category:
				return "text";
			default:
				return std::string();
			}
		}

		std::string StorageSamplingTargetName(geo3dml::ShapeProperty::SamplingTarget target) {
			switch (target) {
			case geo3dml::ShapeProperty::Vertex:
				return "Vertex";
			case geo3dml::ShapeProperty::Edge:
				return "Edge";
			case geo3dml::ShapeProperty::Face:
				return "Face";
			case geo3dml::ShapeProperty::Voxel:
				return "Voxel";
			default:
				return std::string();
			}
		}

	}

	PropertyStore::PropertyStore(Container& container) : container_(container) {
	}

	bool PropertyStore::EnsureSchema() {
		SetStatus(true);
		if (!container_.Connection().Execute(PropertySchemaSQL)) {
			SetStatus(false, "创建属性场表失败：" + container_.Connection().Error());
			return false;
		}
		const char* propertyTables[] = { "g3d_property", "g3d_property_field", "g3d_property_values", "g3d_property_values_chunk" };
		for (const char* tableName : propertyTables) {
			if (!container_.IsExtensionRegistered(tableName, "", Container::ExtensionName)) {
				if (!container_.RegisterExtension(tableName, "", Container::ExtensionName, "read-write", Container::ExtensionDefinitionURI)) {
					SetStatus(false, "登记属性场表扩展失败：" + container_.Error());
					return false;
				}
			}
		}
		return true;
	}

	bool PropertyStore::EncodeFieldValues(const geo3dml::ShapeProperty* property, int fieldIndex, const geo3dml::Field& field,
		int valueCount, std::string& encoding, std::string& blob) {
		encoding = EncodingOfFieldType(field.DataType());
		if (encoding.empty()) {
			SetStatus(false, "属性字段" + field.Name() + "的类型无法编码为值数组");
			return false;
		}
		if (field.DataType() == geo3dml::Field::Double) {
			std::vector<double> values;
			values.reserve(valueCount);
			for (int i = 0; i < valueCount; ++i) {
				values.push_back(property->DoubleValue(fieldIndex, i));
			}
			PropertyValueCodec::EncodeDouble(values, blob);
			return true;
		}
		if (field.DataType() == geo3dml::Field::Integer) {
			std::vector<int> values;
			values.reserve(valueCount);
			for (int i = 0; i < valueCount; ++i) {
				values.push_back(property->IntValue(fieldIndex, i));
			}
			PropertyValueCodec::EncodeInt(values, blob);
			return true;
		}
		if (field.DataType() == geo3dml::Field::Boolean) {
			std::vector<bool> values;
			values.reserve(valueCount);
			for (int i = 0; i < valueCount; ++i) {
				values.push_back(property->BooleanValue(fieldIndex, i));
			}
			PropertyValueCodec::EncodeBool(values, blob);
			return true;
		}
		std::vector<std::string> values;
		values.reserve(valueCount);
		for (int i = 0; i < valueCount; ++i) {
			values.push_back(property->TextValue(fieldIndex, i));
		}
		PropertyValueCodec::EncodeText(values, blob);
		return true;
	}

	bool PropertyStore::WriteProperty(const geo3dml::ShapeProperty* property, const geo3dml::Geometry* targetGeometry,
		const PropertyWriteOptions& options, std::int64_t& propertyRowId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		if (property == nullptr || targetGeometry == nullptr) {
			SetStatus(false, "属性场或目标几何为空");
			return false;
		}
		geo3dml::ShapeProperty::SamplingTarget samplingTarget = property->TargetComponent();
		if (samplingTarget == geo3dml::ShapeProperty::Unknown) {
			SetStatus(false, "属性场采样目标未知");
			return false;
		}
		std::string targetShapeId = property->TargetShape();
		if (targetShapeId.empty()) {
			targetShapeId = targetGeometry->GetID();
		} else if (targetShapeId != targetGeometry->GetID()) {
			SetStatus(false, "属性场TargetShape与目标几何ID不一致");
			return false;
		}
		if (targetShapeId.empty()) {
			SetStatus(false, "目标几何缺少ID");
			return false;
		}
		GeometryElementCount elementCount;
		if (!CountGeometryElements(targetGeometry, elementCount)) {
			SetStatus(false, "无法计算目标几何的元素数");
			return false;
		}
		int expectedCount = elementCount.OfTarget(samplingTarget);
		int fieldCount = property->GetFieldCount();
		for (int i = 0; i < fieldCount; ++i) {
			if (property->GetValueCount(i) != expectedCount) {
				SetStatus(false, "属性字段" + property->GetFieldAt(i).Name() + "的value_count与几何元素数不一致");
				return false;
			}
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_property (g3d_id, name, target_shape_g3d_id, sampling_target, version_no, version_timestamp) VALUES (?, ?, ?, ?, ?, ?);", statement)) {
			SetStatus(false, "预编译g3d_property插入语句失败：" + container_.Connection().Error());
			return false;
		}
		bool bound = statement.BindText(1, property->GetID())
			&& BindTextOrNull(statement, 2, property->Name())
			&& statement.BindText(3, targetShapeId)
			&& statement.BindText(4, StorageSamplingTargetName(samplingTarget))
			&& BindTextOrNull(statement, 5, property->VersionInfo().VersionNo())
			&& BindTextOrNull(statement, 6, property->VersionInfo().Timestamp());
		if (!bound || statement.Step() != StepResult::Done) {
			SetStatus(false, "写入g3d_property失败：" + statement.Error());
			return false;
		}
		propertyRowId = container_.Connection().LastInsertRowId();
		for (int i = 0; i < fieldCount; ++i) {
			const geo3dml::Field& field = property->GetFieldAt(i);
			SQLiteStatement fieldStatement;
			if (!container_.Connection().Prepare("INSERT INTO g3d_property_field (property_id, field_index, name, label, value_type, uom, definition, description, no_data_value) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);", fieldStatement)) {
				SetStatus(false, "预编译g3d_property_field插入语句失败：" + container_.Connection().Error());
				return false;
			}
			bound = fieldStatement.BindInt64(1, propertyRowId)
				&& fieldStatement.BindInt(2, i)
				&& fieldStatement.BindText(3, field.Name())
				&& BindTextOrNull(fieldStatement, 4, field.Label())
				&& fieldStatement.BindText(5, geo3dml::Field::ValueTypeToName(field.DataType()))
				&& BindTextOrNull(fieldStatement, 6, field.Uom())
				&& BindTextOrNull(fieldStatement, 7, field.Definition())
				&& BindTextOrNull(fieldStatement, 8, field.Description())
				&& BindTextOrNull(fieldStatement, 9, field.NoDataValue());
			if (!bound || fieldStatement.Step() != StepResult::Done) {
				SetStatus(false, "写入g3d_property_field失败：" + fieldStatement.Error());
				return false;
			}
			std::int64_t fieldRowId = container_.Connection().LastInsertRowId();
			std::string encoding;
			std::string blob;
			if (!EncodeFieldValues(property, i, field, expectedCount, encoding, blob)) {
				return false;
			}
			bool compressed = false;
			if (options.compressBlobs) {
				std::string compressedBlob;
				if (!BlobCompression::Compress(blob.data(), static_cast<int>(blob.size()), compressedBlob)) {
					SetStatus(false, "属性值数组压缩失败");
					return false;
				}
				blob.swap(compressedBlob);
				compressed = true;
			}
			int thresholdMB = std::max(1, options.chunkThresholdMB);
			bool chunked = static_cast<std::int64_t>(blob.size()) > static_cast<std::int64_t>(thresholdMB) * 1024 * 1024;
			SQLiteStatement valuesStatement;
			if (!container_.Connection().Prepare("INSERT INTO g3d_property_values (property_field_id, value_count, encoding, compressed, chunked, \"values\") VALUES (?, ?, ?, ?, ?, ?);", valuesStatement)) {
				SetStatus(false, "预编译g3d_property_values插入语句失败：" + container_.Connection().Error());
				return false;
			}
			bound = valuesStatement.BindInt64(1, fieldRowId)
				&& valuesStatement.BindInt(2, expectedCount)
				&& valuesStatement.BindText(3, encoding)
				&& valuesStatement.BindInt(4, compressed ? 1 : 0)
				&& valuesStatement.BindInt(5, chunked ? 1 : 0)
				&& (chunked ? valuesStatement.BindNull(6) : valuesStatement.BindBlob(6, blob.data(), static_cast<int>(blob.size())));
			if (!bound || valuesStatement.Step() != StepResult::Done) {
				SetStatus(false, "写入g3d_property_values失败：" + valuesStatement.Error());
				return false;
			}
			if (chunked && !WriteValueChunks(container_.Connection().LastInsertRowId(), blob)) {
				return false;
			}
		}
		return true;
	}

	bool PropertyStore::WriteValueChunks(std::int64_t valuesRowId, const std::string& blob) {
		SQLiteStatement chunkStatement;
		if (!container_.Connection().Prepare("INSERT INTO g3d_property_values_chunk (property_values_id, chunk_no, data) VALUES (?, ?, ?);", chunkStatement)) {
			SetStatus(false, "预编译g3d_property_values_chunk插入语句失败：" + container_.Connection().Error());
			return false;
		}
		int chunkNo = 0;
		for (size_t offset = 0; offset < blob.size(); offset += ChunkSizeBytes) {
			int chunkSize = static_cast<int>(std::min<size_t>(ChunkSizeBytes, blob.size() - offset));
			if (!chunkStatement.Reset()
				|| !chunkStatement.BindInt64(1, valuesRowId) || !chunkStatement.BindInt(2, chunkNo)
				|| !chunkStatement.BindBlob(3, blob.data() + offset, chunkSize)
				|| chunkStatement.Step() != StepResult::Done) {
				SetStatus(false, "写入属性值分块失败：" + chunkStatement.Error());
				return false;
			}
			++chunkNo;
		}
		return true;
	}

	bool PropertyStore::ReadValueChunks(std::int64_t valuesRowId, std::string& blob) {
		blob.clear();
		SQLiteStatement chunkStatement;
		if (!container_.Connection().Prepare("SELECT data FROM g3d_property_values_chunk WHERE property_values_id = ? ORDER BY chunk_no;", chunkStatement)) {
			SetStatus(false, "预编译属性值分块查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!chunkStatement.BindInt64(1, valuesRowId)) {
			SetStatus(false, "绑定属性值分块查询参数失败：" + chunkStatement.Error());
			return false;
		}
		StepResult chunkStep = chunkStatement.Step();
		while (chunkStep == StepResult::Row) {
			int size = 0;
			const void* data = chunkStatement.ColumnBlob(0, size);
			blob.append(static_cast<const char*>(data), static_cast<size_t>(size));
			chunkStep = chunkStatement.Step();
		}
		if (chunkStep != StepResult::Done) {
			SetStatus(false, "读取属性值分块失败：" + chunkStatement.Error());
			return false;
		}
		return true;
	}

	bool PropertyStore::ReadPropertyRecord(std::int64_t propertyRowId, PropertyRecord& record) {
		SetStatus(true);
		record = PropertyRecord();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, name, target_shape_g3d_id, sampling_target, version_no, version_timestamp FROM g3d_property WHERE id = ?;", statement)) {
			SetStatus(false, "预编译属性场查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt64(1, propertyRowId)) {
			SetStatus(false, "绑定属性场查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		if (step == StepResult::Done) {
			SetStatus(false, "属性场行不存在：" + std::to_string(propertyRowId));
			return false;
		}
		if (step != StepResult::Row) {
			SetStatus(false, "查询属性场失败：" + statement.Error());
			return false;
		}
		record.rowId = statement.ColumnInt64(0);
		record.g3dId = statement.ColumnText(1);
		record.name = ColumnTextOrEmpty(statement, 2);
		record.targetShapeG3dId = statement.ColumnText(3);
		record.samplingTarget = statement.ColumnText(4);
		record.versionNo = ColumnTextOrEmpty(statement, 5);
		record.versionTimestamp = ColumnTextOrEmpty(statement, 6);
		return true;
	}

	bool PropertyStore::ListPropertiesByShape(const std::string& shapeG3dId, std::vector<PropertyRecord>& records) {
		SetStatus(true);
		records.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT id, g3d_id, name, target_shape_g3d_id, sampling_target, version_no, version_timestamp FROM g3d_property WHERE target_shape_g3d_id = ? ORDER BY id;", statement)) {
			SetStatus(false, "预编译属性场清单查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindText(1, shapeG3dId)) {
			SetStatus(false, "绑定属性场清单查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			PropertyRecord record;
			record.rowId = statement.ColumnInt64(0);
			record.g3dId = statement.ColumnText(1);
			record.name = ColumnTextOrEmpty(statement, 2);
			record.targetShapeG3dId = statement.ColumnText(3);
			record.samplingTarget = statement.ColumnText(4);
			record.versionNo = ColumnTextOrEmpty(statement, 5);
			record.versionTimestamp = ColumnTextOrEmpty(statement, 6);
			records.push_back(record);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询属性场清单失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool PropertyStore::ReadPropertyFields(std::int64_t propertyRowId, std::vector<geo3dml::Field>& fields) {
		SetStatus(true);
		fields.clear();
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT name, label, value_type, uom, definition, description, no_data_value FROM g3d_property_field WHERE property_id = ? ORDER BY field_index;", statement)) {
			SetStatus(false, "预编译属性字段查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt64(1, propertyRowId)) {
			SetStatus(false, "绑定属性字段查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			geo3dml::Field field;
			field.Name(statement.ColumnText(0));
			field.Label(ColumnTextOrEmpty(statement, 1));
			field.DataType(geo3dml::Field::NameToValueType(statement.ColumnText(2)));
			field.Uom(ColumnTextOrEmpty(statement, 3));
			field.Definition(ColumnTextOrEmpty(statement, 4));
			field.Description(ColumnTextOrEmpty(statement, 5));
			field.NoDataValue(ColumnTextOrEmpty(statement, 6));
			fields.push_back(field);
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "读取属性字段失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool PropertyStore::DecodeFieldValues(const std::string& encoding, const void* data, int size, const geo3dml::Field& field,
		int fieldIndex, int valueCount, geo3dml::ShapeProperty* property) {
		if (encoding != EncodingOfFieldType(field.DataType())) {
			SetStatus(false, "属性字段" + field.Name() + "的值数组编码与字段类型不匹配");
			return false;
		}
		if (encoding == "f64") {
			std::vector<double> values;
			if (!PropertyValueCodec::DecodeDouble(data, size, values) || static_cast<int>(values.size()) != valueCount) {
				SetStatus(false, "属性字段" + field.Name() + "的f64值数组解析失败");
				return false;
			}
			for (int i = 0; i < valueCount; ++i) {
				property->DoubleValue(fieldIndex, i, values[i]);
			}
			return true;
		}
		if (encoding == "i32") {
			std::vector<int> values;
			if (!PropertyValueCodec::DecodeInt(data, size, values) || static_cast<int>(values.size()) != valueCount) {
				SetStatus(false, "属性字段" + field.Name() + "的i32值数组解析失败");
				return false;
			}
			for (int i = 0; i < valueCount; ++i) {
				property->IntValue(fieldIndex, i, values[i]);
			}
			return true;
		}
		if (encoding == "u8") {
			std::vector<bool> values;
			if (!PropertyValueCodec::DecodeBool(data, size, values) || static_cast<int>(values.size()) != valueCount) {
				SetStatus(false, "属性字段" + field.Name() + "的u8值数组解析失败");
				return false;
			}
			for (int i = 0; i < valueCount; ++i) {
				property->BooleanValue(fieldIndex, i, values[i]);
			}
			return true;
		}
		std::vector<std::string> values;
		if (!PropertyValueCodec::DecodeText(data, size, values) || static_cast<int>(values.size()) != valueCount) {
			SetStatus(false, "属性字段" + field.Name() + "的text值数组解析失败");
			return false;
		}
		for (int i = 0; i < valueCount; ++i) {
			property->TextValue(fieldIndex, i, values[i]);
		}
		return true;
	}

	bool PropertyStore::DecodePropertyValues(std::int64_t propertyRowId, geo3dml::ShapeProperty* property) {
		SetStatus(true);
		if (property == nullptr) {
			SetStatus(false, "属性场对象为空");
			return false;
		}
		SQLiteStatement statement;
		if (!container_.Connection().Prepare(
			"SELECT f.field_index, v.value_count, v.encoding, v.compressed, v.chunked, v.\"values\", v.id"
			" FROM g3d_property_values v JOIN g3d_property_field f ON f.id = v.property_field_id"
			" WHERE f.property_id = ? ORDER BY f.field_index;", statement)) {
			SetStatus(false, "预编译属性值查询失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt64(1, propertyRowId)) {
			SetStatus(false, "绑定属性值查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			int fieldIndex = statement.ColumnInt(0);
			int valueCount = statement.ColumnInt(1);
			std::string encoding = statement.ColumnText(2);
			bool compressed = statement.ColumnInt(3) != 0;
			bool chunked = statement.ColumnInt(4) != 0;
			std::string blob;
			if (chunked) {
				if (!ReadValueChunks(statement.ColumnInt64(6), blob)) {
					return false;
				}
			} else if (!statement.IsColumnNull(5)) {
				int size = 0;
				const void* data = statement.ColumnBlob(5, size);
				blob.assign(static_cast<const char*>(data), static_cast<size_t>(size));
			}
			const void* data = blob.data();
			int size = static_cast<int>(blob.size());
			std::string raw;
			if (compressed) {
				if (!BlobCompression::Decompress(data, size, raw)) {
					SetStatus(false, "属性值数组解压失败");
					return false;
				}
				data = raw.data();
				size = static_cast<int>(raw.size());
			}
			if (fieldIndex < 0 || fieldIndex >= property->GetFieldCount()) {
				SetStatus(false, "属性值字段索引越界");
				return false;
			}
			if (!DecodeFieldValues(encoding, data, size, property->GetFieldAt(fieldIndex), fieldIndex, valueCount, property)) {
				return false;
			}
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "读取属性值失败：" + statement.Error());
			return false;
		}
		return true;
	}

	geo3dml::ShapeProperty* PropertyStore::ReadProperty(std::int64_t propertyRowId, geo3dml::ObjectFactory* factory) {
		SetStatus(true);
		if (factory == nullptr) {
			SetStatus(false, "对象工厂为空");
			return nullptr;
		}
		PropertyRecord record;
		if (!ReadPropertyRecord(propertyRowId, record)) {
			return nullptr;
		}
		geo3dml::ShapeProperty* property = factory->NewShapeProperty();
		property->SetID(record.g3dId);
		property->Name(record.name);
		property->Target(record.targetShapeG3dId, geo3dml::ShapeProperty::NameToSamplingTarget(record.samplingTarget));
		geo3dml::ShapeProperty::Version version;
		version.VersionNo(record.versionNo);
		version.Timestamp(record.versionTimestamp);
		property->VersionInfo(version);
		std::vector<geo3dml::Field> fields;
		if (!ReadPropertyFields(propertyRowId, fields)) {
			delete property;
			return nullptr;
		}
		for (const geo3dml::Field& field : fields) {
			property->AddField(field);
		}
		if (!DecodePropertyValues(propertyRowId, property)) {
			delete property;
			return nullptr;
		}
		return property;
	}

	bool PropertyStore::IsOK() const {
		return isOK_;
	}

	std::string PropertyStore::Error() const {
		return errorMessage_;
	}

	void PropertyStore::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
