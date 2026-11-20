#include <geo3dml/Layer.h>
#include <geo3dml/ObjectFactory.h>
#include <sstream>

using namespace geo3dml;

Layer::Layer() {
	bindingFeatureClass_ = NULL;
}

Layer::~Layer() {
}

void Layer::SetName(const std::string& name) {
	name_ = name;
}

std::string Layer::GetName() const {
	return name_;
}

void Layer::BindFeatureClass(FeatureClass* fc) {
	bindingFeatureClass_ = fc;
}

FeatureClass* Layer::GetBindingFeatureClass() const {
	return bindingFeatureClass_;
}

void Layer::SetBindingFeatureClassID(const std::string& featureClassID) {
	bindingFeatureClassID_ = featureClassID;
}

std::string Layer::GetBindingFeatureClassID() const {
	return bindingFeatureClassID_;
}

void Layer::SetParentMap(const std::string& id) {
	parentMapId_ = id;
}

std::string Layer::GetParentMap() const {
	return parentMapId_;
}

void Layer::AddStyle(Style* style) {
	if (style == NULL) {
		return;
	}
	for (const auto& existing : styles_) {
		if (existing.get() == style) {
			return;
		}
	}
	std::unique_ptr<Style> owned(style);
	styles_.push_back(std::move(owned));
}

int Layer::GetStyleCount() const {
	return (int)styles_.size();
}

Style* Layer::GetStyleAt(int i) const {
	if (i < 0 || i >= static_cast<int>(styles_.size())) {
		return nullptr;
	}
	return styles_[i].get();
}

Box3D Layer::GetMinimumBoundingRectangle() const {
	Box3D box;
	if (bindingFeatureClass_ != nullptr) {
		box = bindingFeatureClass_->GetMinimumBoundingRectangle();
	}
	return box;
}

void Layer::AddActor(Actor* actor) {
	if (actor == NULL) {
		return;
	}
	for (const auto& existing : actors_) {
		if (existing.get() == actor) {
			return;
		}
	}
	std::unique_ptr<Actor> owned(actor);
	actors_.push_back(std::move(owned));
}

int Layer::GetActorCount() const {
	return (int)actors_.size();
}

Actor* Layer::GetActorAt(int i) const {
	if (i < 0 || i >= static_cast<int>(actors_.size())) {
		return nullptr;
	}
	return actors_[i].get();
}

void Layer::BuildActorsFromFeatures(ObjectFactory* g3dFactory) {
	RebuildActorsFromFeaturesByStyle(-1, g3dFactory);
}

void Layer::RebuildActorsFromFeaturesByStyle(int styleIndex, ObjectFactory* g3dFactory) {
	if (bindingFeatureClass_ == NULL) {
		return;
	}
	Style* style = NULL;
	if (styleIndex >= 0 && styleIndex < static_cast<int>(styles_.size())) {
		style = styles_[styleIndex].get();
	}
	DeleteAllActors();
	int numberOfFeatures = bindingFeatureClass_->GetFeatureCount();
	for (int f = 0; f < numberOfFeatures; ++f) {
		geo3dml::Feature* feature = bindingFeatureClass_->GetFeatureAt(f);
		geo3dml::Symbolizer* sym = NULL;
		if (style != NULL) {
			StyleRule* rule = style->MatchWithFeature(feature);
			if (rule != NULL) {
				sym = rule->GetSymbolizer();
			}
		}
		geo3dml::Actor* actor = g3dFactory->NewActor();
		if (actor == nullptr) {
			continue;
		}
		actor->SetName(feature->GetName());
		actor->BindGeometry(feature, feature->GetGeometry(), sym);
		AddActor(actor);
	}
}

void Layer::DeleteAllActors() {
	actors_.clear();
}
