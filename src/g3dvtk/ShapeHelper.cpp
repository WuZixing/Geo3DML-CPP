#include <g3dvtk/ShapeHelper.h>
#include <g3dvtk/ShapeProperty.h>
#include <vtkPointData.h>
#include <vtkCellData.h>

using namespace g3dvtk;

ShapeHelper::ShapeHelper() {
}

ShapeHelper::~ShapeHelper() {
}

void ShapeHelper::SetProperty(geo3dml::ShapeProperty* prop, geo3dml::ShapeProperty::SamplingTarget t, const std::string& shapeId, vtkDataSet* dataSet) {
	std::unique_ptr<geo3dml::ShapeProperty>* slot = nullptr;
	vtkDataSetAttributes* attributes = nullptr;
	switch (t) {
	case geo3dml::ShapeProperty::Vertex:
		slot = &vertexProperty_;
		if (dataSet != nullptr) {
			attributes = dataSet->GetPointData();
		}
		break;
	case geo3dml::ShapeProperty::Edge:
		slot = &edgeProperty_;
		if (dataSet != nullptr) {
			attributes = dataSet->GetCellData();
		}
		break;
	case geo3dml::ShapeProperty::Face:
		slot = &faceProperty_;
		if (dataSet != nullptr) {
			attributes = dataSet->GetCellData();
		}
		break;
	case geo3dml::ShapeProperty::Voxel:
		slot = &voxelProperty_;
		if (dataSet != nullptr) {
			attributes = dataSet->GetCellData();
		}
		break;
	default:
		break;
	}
	if (slot == nullptr) {
		delete prop;
		return;
	}
	if (prop != nullptr && slot->get() != prop
		&& (vertexProperty_.get() == prop || voxelProperty_.get() == prop
			|| edgeProperty_.get() == prop || faceProperty_.get() == prop)) {
		return;
	}
	ShapeProperty* g3dvtkProp = dynamic_cast<ShapeProperty*>(prop);
	if (prop != nullptr) {
		prop->Target(shapeId, t);
	}
	if (g3dvtkProp != nullptr && attributes != nullptr) {
		g3dvtkProp->BindDataSet(attributes);
	}
	if (slot->get() != prop) {
		slot->reset(prop);
	}
}

geo3dml::ShapeProperty* ShapeHelper::GetProperty(geo3dml::ShapeProperty::SamplingTarget t, const std::string& shapeId, vtkDataSet* dataSet) const {
	switch (t) {
	case geo3dml::ShapeProperty::Vertex:
		return vertexProperty_.get();
	case geo3dml::ShapeProperty::Edge:
		return edgeProperty_.get();
	case geo3dml::ShapeProperty::Face:
		return faceProperty_.get();
	case geo3dml::ShapeProperty::Voxel:
		return voxelProperty_.get();
	default:
		return NULL;
	}
}
