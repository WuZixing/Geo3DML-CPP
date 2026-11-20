// UTF-8编码
#include <geo3dml/FeatureClass.h>

using namespace geo3dml;

FeatureClass::FeatureClass() {

}

FeatureClass::~FeatureClass() {
}

FeatureClass& FeatureClass::SetName(const std::string& name) {
	name_ = name;
	return *this;
}

const std::string& FeatureClass::GetName() const {
	return name_;
}

FeatureClass& FeatureClass::AddFeature(Feature* f) {
	if (f == NULL)
		return *this;
	for (const auto& existing : features_) {
		if (existing.get() == f)
			return *this;
	}
	std::unique_ptr<Feature> owned(f);
	f->SetParentFeatureClass(GetID());
	features_.push_back(std::move(owned));
	return *this;
}

int FeatureClass::GetFeatureCount() const {
	return (int)features_.size();
}

Feature* FeatureClass::GetFeatureAt(int i) const {
	if (i < 0 || i >= static_cast<int>(features_.size())) {
		return nullptr;
	}
	return features_[i].get();
}

Feature* FeatureClass::GetFeature(const std::string& id) const {
	for (const auto& feature : features_) {
		if (feature->GetID() == id) {
			return feature.get();
		}
	}
	return NULL;
}

FeatureClass& FeatureClass::SetParentModel(const std::string& id) {
	parentModelId_ = id;
	return *this;
}

const std::string& FeatureClass::GetParentModel() const {
	return parentModelId_;
}

FeatureClass& FeatureClass::AddField(const Field& f) {
	fields_.push_back(f);
	return *this;
}

int FeatureClass::GetFieldCount() const {
	return (int)fields_.size();
}

const Field& FeatureClass::GetFieldAt(int i) const {
	return fields_.at(i);
}

Box3D FeatureClass::GetMinimumBoundingRectangle() const {
	Box3D box;
	for (size_t i = 0; i < features_.size(); ++i) {
		box.UnionWith(features_[i]->GetMinimumBoundingRectangle());
	}
	return box;
}
