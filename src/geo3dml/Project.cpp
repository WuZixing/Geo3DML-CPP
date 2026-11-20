#include <geo3dml/Project.h>
#include <geo3dml/ObjectFactory.h>

using namespace geo3dml;

Project::Project() {

}

Project::~Project() {
}

void Project::SetName(const std::string& name) {
	name_ = name;
}

const std::string& Project::GetName() const {
	return name_;
}

void Project::SetMetadata(const ProjectMetadata& meta) {
	metadata_ = meta;
}

const ProjectMetadata& Project::GetMetadata() const {
	return metadata_;
}

void Project::AddModel(Model* model) {
	if (model == NULL)
		return;
	for (const auto& existing : models_) {
		if (existing.get() == model)
			return;
	}
	std::unique_ptr<Model> owned(model);
	std::string pId = GetID();
	model->SetParentProject(pId);
	models_.push_back(std::move(owned));
}

int Project::GetModelCount() const {
	return (int)models_.size();
}

Model* Project::GetModelAt(int i) const {
	if (i < 0 || i >= static_cast<int>(models_.size())) {
		return nullptr;
	}
	return models_[i].get();
}

FeatureClass* Project::FindFeatureClass(const std::string& id) const {
	for (const auto& model : models_) {
		FeatureClass* featureClass = model->GetFeatureClass(id);
		if (featureClass != NULL) {
			return featureClass;
		}
	}
	return NULL;
}

Model* Project::RemoveModelAt(int i) {
	if (i < 0 || i >= static_cast<int>(models_.size())) {
		return nullptr;
	}
	Model* model = models_[i].release();
	models_.erase(models_.begin() + i);
	return model;
}

SceneStyle& Project::GetSceneStyle() {
	return sceneStyle_;
}

Box3D Project::GetMinimumBoundingRectangle() const {
	Box3D box;
	for (size_t i = 0; i < models_.size(); ++i) {
		box.UnionWith(models_[i]->GetMinimumBoundingRectangle());
	}
	return box;
}

void Project::AddMap(Map* map) {
	if (map == NULL)
		return;
	for (const auto& existing : maps_) {
		if (existing.get() == map)
			return;
	}
	std::unique_ptr<Map> owned(map);
	std::string pId = GetID();
	map->SetParentProject(pId);
	maps_.push_back(std::move(owned));
}

int Project::GetMapCount() const {
	return (int)maps_.size();
}

Map* Project::GetMapAt(int i) const {
	if (i < 0 || i >= static_cast<int>(maps_.size())) {
		return nullptr;
	}
	return maps_[i].get();
}

Map* Project::RemoveMapAt(int i) {
	if (i < 0 || i >= static_cast<int>(maps_.size())) {
		return nullptr;
	}
	Map* map = maps_[i].release();
	maps_.erase(maps_.begin() + i);
	return map;
}

void Project::BindFeatureClassesToLayers(ObjectFactory* g3dFactory) {
	for (const auto& map : maps_) {
		int numberOfLayers = map->GetLayerCount();
		for (int i = 0; i < numberOfLayers; ++i) {
			geo3dml::Layer* layer = map->GetLayerAt(i);
			if (layer->GetBindingFeatureClass() == NULL) {
				FeatureClass* fc = FindFeatureClass(layer->GetBindingFeatureClassID());
				layer->BindFeatureClass(fc);
				layer->RebuildActorsFromFeaturesByStyle(0, g3dFactory);
			}
		}
	}
}
