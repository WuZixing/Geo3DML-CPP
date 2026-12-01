#include "LazyShapeProperty.h"

namespace g3dsqlite {

	LazyShapeProperty::LazyShapeProperty(std::shared_ptr<Container> container, std::int64_t propertyRowId,
		const PropertyRecord& record, geo3dml::ObjectFactory* factory)
		: container_(container), propertyRowId_(propertyRowId), factory_(factory) {
		SetID(record.g3dId);
		Name(record.name);
		Target(record.targetShapeG3dId, geo3dml::ShapeProperty::NameToSamplingTarget(record.samplingTarget));
		geo3dml::ShapeProperty::Version version;
		version.VersionNo(record.versionNo);
		version.Timestamp(record.versionTimestamp);
		VersionInfo(version);
		PropertyStore store(*container_);
		std::vector<geo3dml::Field> fields;
		if (store.ReadPropertyFields(propertyRowId_, fields)) {
			for (const geo3dml::Field& field : fields) {
				AddField(field);
			}
		}
	}

	LazyShapeProperty::~LazyShapeProperty() {
		delete values_;
	}

	bool LazyShapeProperty::EnsureLoaded() const {
		if (loadAttempted_) {
			return loadOK_;
		}
		loadAttempted_ = true;
		values_ = factory_->NewShapeProperty();
		int fieldCount = GetFieldCount();
		for (int i = 0; i < fieldCount; ++i) {
			values_->AddField(GetFieldAt(i));
		}
		PropertyStore store(*container_);
		loadOK_ = store.DecodePropertyValues(propertyRowId_, values_);
		if (!loadOK_) {
			delete values_;
			values_ = nullptr;
		}
		return loadOK_;
	}

	void LazyShapeProperty::FillDoubleValue(const std::string& fieldName, int numberOfValues, double v) {
		if (EnsureLoaded()) {
			values_->FillDoubleValue(fieldName, numberOfValues, v);
		}
	}

	double LazyShapeProperty::DoubleValue(const std::string& fieldName, int targetIndex) const {
		return DoubleValue(GetFieldIndex(fieldName), targetIndex);
	}

	geo3dml::ShapeProperty& LazyShapeProperty::DoubleValue(const std::string& fieldName, int targetIndex, double v) {
		return DoubleValue(GetFieldIndex(fieldName), targetIndex, v);
	}

	void LazyShapeProperty::FillTextValue(const std::string& fieldName, int numberOfValues, const std::string& v) {
		if (EnsureLoaded()) {
			values_->FillTextValue(fieldName, numberOfValues, v);
		}
	}

	std::string LazyShapeProperty::TextValue(const std::string& fieldName, int targetIndex) const {
		return TextValue(GetFieldIndex(fieldName), targetIndex);
	}

	geo3dml::ShapeProperty& LazyShapeProperty::TextValue(const std::string& fieldName, int targetIndex, const std::string& v) {
		return TextValue(GetFieldIndex(fieldName), targetIndex, v);
	}

	void LazyShapeProperty::FillIntValue(const std::string& fieldName, int numberOfValues, int v) {
		if (EnsureLoaded()) {
			values_->FillIntValue(fieldName, numberOfValues, v);
		}
	}

	int LazyShapeProperty::IntValue(const std::string& fieldName, int targetIndex) const {
		return IntValue(GetFieldIndex(fieldName), targetIndex);
	}

	geo3dml::ShapeProperty& LazyShapeProperty::IntValue(const std::string& fieldName, int targetIndex, int v) {
		return IntValue(GetFieldIndex(fieldName), targetIndex, v);
	}

	void LazyShapeProperty::FillBooleanValue(const std::string& fieldName, int numberOfValues, bool v) {
		if (EnsureLoaded()) {
			values_->FillBooleanValue(fieldName, numberOfValues, v);
		}
	}

	bool LazyShapeProperty::BooleanValue(const std::string& fieldName, int targetIndex) const {
		return BooleanValue(GetFieldIndex(fieldName), targetIndex);
	}

	geo3dml::ShapeProperty& LazyShapeProperty::BooleanValue(const std::string& fieldName, int targetIndex, bool v) {
		return BooleanValue(GetFieldIndex(fieldName), targetIndex, v);
	}

	double LazyShapeProperty::DoubleValue(int fieldIndex, int targetIndex) const {
		if (EnsureLoaded() && values_ != nullptr) {
			return values_->DoubleValue(fieldIndex, targetIndex);
		}
		return 0;
	}

	geo3dml::ShapeProperty& LazyShapeProperty::DoubleValue(int fieldIndex, int targetIndex, double v) {
		if (EnsureLoaded() && values_ != nullptr) {
			values_->DoubleValue(fieldIndex, targetIndex, v);
		}
		return *this;
	}

	std::string LazyShapeProperty::TextValue(int fieldIndex, int targetIndex) const {
		if (EnsureLoaded() && values_ != nullptr) {
			return values_->TextValue(fieldIndex, targetIndex);
		}
		return std::string();
	}

	geo3dml::ShapeProperty& LazyShapeProperty::TextValue(int fieldIndex, int targetIndex, const std::string& v) {
		if (EnsureLoaded() && values_ != nullptr) {
			values_->TextValue(fieldIndex, targetIndex, v);
		}
		return *this;
	}

	int LazyShapeProperty::IntValue(int fieldIndex, int targetIndex) const {
		if (EnsureLoaded() && values_ != nullptr) {
			return values_->IntValue(fieldIndex, targetIndex);
		}
		return 0;
	}

	geo3dml::ShapeProperty& LazyShapeProperty::IntValue(int fieldIndex, int targetIndex, int v) {
		if (EnsureLoaded() && values_ != nullptr) {
			values_->IntValue(fieldIndex, targetIndex, v);
		}
		return *this;
	}

	bool LazyShapeProperty::BooleanValue(int fieldIndex, int targetIndex) const {
		if (EnsureLoaded() && values_ != nullptr) {
			return values_->BooleanValue(fieldIndex, targetIndex);
		}
		return false;
	}

	geo3dml::ShapeProperty& LazyShapeProperty::BooleanValue(int fieldIndex, int targetIndex, bool v) {
		if (EnsureLoaded() && values_ != nullptr) {
			values_->BooleanValue(fieldIndex, targetIndex, v);
		}
		return *this;
	}

	int LazyShapeProperty::GetValueCount(int fieldIndex) const {
		if (EnsureLoaded() && values_ != nullptr) {
			return values_->GetValueCount(fieldIndex);
		}
		return 0;
	}

	int LazyShapeProperty::GetValueCount(const std::string& fieldName) const {
		return GetValueCount(GetFieldIndex(fieldName));
	}
}
