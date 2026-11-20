#include <geo3dml/SceneStyle.h>
#include <cmath>

using namespace geo3dml;

SceneStyle::SceneStyle() {

}

SceneStyle::~SceneStyle() {

}

SceneStyle& SceneStyle::SetBackgroundColor(const Color& c) {
	std::lock_guard<std::recursive_mutex> lock(mtx_);
	color_ = c;
	return *this;
}

Color SceneStyle::GetBackgroundColor() const {
	std::lock_guard<std::recursive_mutex> lock(mtx_);
	return color_;
}

SceneStyle& SceneStyle::AddLight(const Light& lit) {
	std::lock_guard<std::recursive_mutex> lock(mtx_);
	if (lights_.size() > 7) {
		return *this;
	}
	lights_.push_back(lit);
	return *this;
}

int SceneStyle::GetLightCount() const {
	std::lock_guard<std::recursive_mutex> lock(mtx_);
	return (int)lights_.size();
}

Light SceneStyle::GetLightAt(int i) const {
	std::lock_guard<std::recursive_mutex> lock(mtx_);
	if (i < 0 || i >= static_cast<int>(lights_.size())) {
		return Light();
	}
	return lights_[i];
}
