// UTF-8编码
#include <geo3dml/Geometry.h>

using namespace geo3dml;

Geometry::Geometry() {
}

Geometry::~Geometry() {
}

void Geometry::SetProperty(ShapeProperty* prop, ShapeProperty::SamplingTarget t) {
    if (prop == nullptr) {
        return;
    }
    std::unique_ptr<ShapeProperty>* slot = nullptr;
    switch (t) {
    case ShapeProperty::SamplingTarget::Vertex:
        slot = &vertexProperty_;
        break;
    case ShapeProperty::SamplingTarget::Edge:
        slot = &edgeProperty_;
        break;
    case ShapeProperty::SamplingTarget::Face:
        slot = &faceProperty_;
        break;
    case ShapeProperty::SamplingTarget::Voxel:
        slot = &voxelProperty_;
        break;
    default:
        break;
    }
    if (slot == nullptr) {
        delete prop;
        return;
    }
    if (slot->get() == prop) {
        prop->Target(GetID(), t);
        return;
    }
    if (vertexProperty_.get() == prop || edgeProperty_.get() == prop
        || faceProperty_.get() == prop || voxelProperty_.get() == prop) {
        return;
    }
    prop->Target(GetID(), t);
    slot->reset(prop);
}

ShapeProperty* Geometry::GetProperty(ShapeProperty::SamplingTarget t) const {
    switch (t) {
    case ShapeProperty::SamplingTarget::Vertex:
        return vertexProperty_.get();
    case ShapeProperty::SamplingTarget::Edge:
        return edgeProperty_.get();
    case ShapeProperty::SamplingTarget::Face:
        return faceProperty_.get();
    case ShapeProperty::SamplingTarget::Voxel:
        return voxelProperty_.get();
    default:
        return nullptr;
    }
}
