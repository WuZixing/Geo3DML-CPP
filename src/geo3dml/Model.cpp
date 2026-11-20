#include <geo3dml/Model.h>
#include <geo3dml/Utils.h>
#include <algorithm>

using namespace geo3dml;

Model::ModelType Model::NameToModelType(const std::string& n) {
	if (geo3dml::IsiEqual("Drill", n)) {
		return Drill;
	} else if (geo3dml::IsiEqual("Section", n)) {
		return Section;
	} else if (geo3dml::IsiEqual("3DModel", n) || geo3dml::IsiEqual("Map3D", n)) {
		return Model3D;
	} else if (geo3dml::IsiEqual("Isogram", n)) {
		return Isogram;
	} else {
		return Other;
	}
}

std::string Model::ModelTypeToName(Model::ModelType t) {
	switch (t) {
	case Drill:
		return "Drill";
	case Section:
		return "Section";
	case Model3D:
		return "3DModel";
	case Isogram:
		return "Isogram";
	default:
		return "Other";
	}
}

Model::Model() {
	type_ = Other;
}

Model::~Model() {
}

void Model::SetName(const std::string& name) {
	name_ = name;
}

const std::string& Model::GetName() const {
	return name_;
}

void Model::SetType(ModelType t) {
	type_ = t;
}

Model::ModelType Model::GetType() const {
	return type_;
}

void Model::AddFeatureClass(FeatureClass* f) {
	if (f == NULL)
		return;
	for (const auto& existing : featureClasses_) {
		if (existing.get() == f)
			return;
	}
	std::unique_ptr<FeatureClass> owned(f);
	f->SetParentModel(GetID());
	featureClasses_.push_back(std::move(owned));
}

int Model::GetFeatureClassCount() const {
	return (int)featureClasses_.size();
}

FeatureClass* Model::GetFeatureClassAt(int i) const {
	if (i < 0 || i >= static_cast<int>(featureClasses_.size())) {
		return nullptr;
	}
	return featureClasses_[i].get();
}

FeatureClass* Model::GetFeatureClass(const std::string& id) const {
	for (const auto& fc : featureClasses_) {
		if (fc->GetID() == id) {
			return fc.get();
		}
	}
	return NULL;
}

FeatureClass* Model::RemoveFeatureClass(const std::string& id) {
	for (auto itor = featureClasses_.begin(); itor != featureClasses_.end(); ++itor) {
		if ((*itor)->GetID() == id) {
			FeatureClass* fc = itor->release();
			featureClasses_.erase(itor);
			return fc;
		}
	}
	return nullptr;
}

Feature* Model::FindFeatureById(const std::string& id) {
	Feature* feature = nullptr;
	for (auto citor = featureClasses_.cbegin(); citor != featureClasses_.cend(); ++citor) {
		feature = (*citor)->GetFeature(id);
		if (feature != nullptr) {
			break;
		}
	}
	return feature;
}

void Model::AddFeatureRelation(FeatureRelation* fr) {
	if (fr == nullptr)
		return;
	for (const auto& existing : featureRelations_) {
		if (existing.get() == fr)
			return;
	}
	std::unique_ptr<FeatureRelation> owned(fr);
	featureRelations_.push_back(std::move(owned));
}

int Model::GetFeatureRelationCount() const {
	return static_cast<int>(featureRelations_.size());
}

FeatureRelation* Model::GetFeatureRelation(int i) const {
	if (i < 0 || i >= static_cast<int>(featureRelations_.size())) {
		return nullptr;
	}
	return featureRelations_[i].get();
}

FeatureRelation* Model::RemoveFeatureRelation(int i) {
	if (i < 0 || i >= static_cast<int>(featureRelations_.size())) {
		return nullptr;
	}
	FeatureRelation* fr = featureRelations_[i].release();
	featureRelations_.erase(featureRelations_.begin() + i);
	return fr;
}

Box3D Model::GetMinimumBoundingRectangle() const {
	Box3D box;
	for (size_t i = 0; i < featureClasses_.size(); ++i) {
		box.UnionWith(featureClasses_[i]->GetMinimumBoundingRectangle());
	}
	return box;
}

void Model::SetMetadata(const ModelMetadata& meta) {
	metadata_ = meta;
}

const ModelMetadata& Model::GetMetadata() const {
	return metadata_;
}

void Model::SetParentProject(const std::string& id) {
	parentProjectId_ = id;
}

const std::string& Model::GetParentProject() const {
	return parentProjectId_;
}
