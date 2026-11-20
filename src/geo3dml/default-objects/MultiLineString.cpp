// UTF-8编码
#include "MultiLineString.h"

using namespace geo3dml::geometry;

MultiLineString::MultiLineString() {

}

MultiLineString::~MultiLineString() {

}

int MultiLineString::AddLineString(const geo3dml::LineString* line) {
    if (line == nullptr) {
        return -1;
    }
    auto owned = std::make_unique<geometry::LineString>();
    double x = 0, y = 0, z = 0;
    for (int n = 0; n < line->GetVertexCount(); ++n) {
        line->GetVertexAt(n, x, y, z);
        owned->AddVertex(x, y, z);
    }
    lines_.push_back(std::move(owned));
    return static_cast<int>(lines_.size()) - 1;
}

int MultiLineString::GetLineStringCount() const {
    return static_cast<int>(lines_.size());
}

int MultiLineString::GetVertexCountOfLineString(int lineIndex) const {
    if (lineIndex < 0 || lineIndex >= static_cast<int>(lines_.size())) {
        return 0;
    }
    return lines_[lineIndex]->GetVertexCount();
}

void MultiLineString::GetVertexOfLineString(int lineIndex, int vertexIndex, double& x, double& y, double& z) const {
    if (lineIndex < 0 || lineIndex >= static_cast<int>(lines_.size())) {
        return;
    }
    lines_[lineIndex]->GetVertexAt(vertexIndex, x, y, z);
}

geo3dml::Box3D MultiLineString::GetMinimumBoundingRectangle() const {
    geo3dml::Box3D box;
    for (const auto& line : lines_) {
        box.UnionWith(line->GetMinimumBoundingRectangle());
    }
    return box;
}