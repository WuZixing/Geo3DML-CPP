#include <geo3dml/Map.h>

using namespace geo3dml;

Map::Map() {

}

Map::~Map() {
}

void Map::SetName(const std::string& name) {
	name_ = name;
}

const std::string& Map::GetName() const {
	return name_;
}

void Map::SetDescription(const std::string& s) {
	description_ = s;
}

const std::string& Map::GetDescription() const {
	return description_;
}

void Map::SetParentProject(const std::string& id) {
	parentProjectId_ = id;
}

const std::string& Map::GetParentProject() const {
	return parentProjectId_;
}

void Map::AddLayer(Layer* layer) {
	if (layer == nullptr) {
		return;
	}
	for (const auto& existing : layers_) {
		if (existing.get() == layer) {
			return;
		}
	}
	std::unique_ptr<Layer> owned(layer);
	layer->SetParentMap(GetID());
	layers_.push_back(std::move(owned));
}

int Map::GetLayerCount() const {
	return (int)layers_.size();
}

Layer* Map::GetLayerAt(int i) const {
	if (i < 0 || i >= static_cast<int>(layers_.size())) {
		return nullptr;
	}
	return layers_[i].get();
}

Box3D Map::GetMinimumBoundingRectangle() const {
	Box3D box;
	for (size_t i = 0; i < layers_.size(); ++i) {
		box.UnionWith(layers_[i]->GetMinimumBoundingRectangle());
	}
	return box;
}
