#pragma once

#include <geo3dml/ShapeProperty.h>
#include <vtkDataSet.h>
#include <memory>

namespace g3dvtk {

	class ShapeHelper {
	public:
		ShapeHelper();
		virtual ~ShapeHelper();

		ShapeHelper(const ShapeHelper&) = delete;
		ShapeHelper& operator=(const ShapeHelper&) = delete;

	public:
		void SetProperty(geo3dml::ShapeProperty* prop, geo3dml::ShapeProperty::SamplingTarget t, const std::string& shapeId, vtkDataSet* dataSet);
		geo3dml::ShapeProperty* GetProperty(geo3dml::ShapeProperty::SamplingTarget t, const std::string& shapeId, vtkDataSet* dataSet) const;

	private:
		std::unique_ptr<geo3dml::ShapeProperty> vertexProperty_;
		std::unique_ptr<geo3dml::ShapeProperty> voxelProperty_;
		std::unique_ptr<geo3dml::ShapeProperty> edgeProperty_;
		std::unique_ptr<geo3dml::ShapeProperty> faceProperty_;
	};
}