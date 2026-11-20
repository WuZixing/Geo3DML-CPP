#pragma once

#include "Geo3DML.h"
#include "Layer.h"
#include <memory>
#include <vector>

namespace geo3dml {

	class Map : public Object {
	public:
		Map();
		virtual ~Map();

		Map(const Map&) = delete;
		Map& operator=(const Map&) = delete;

		//@{
		void SetName(const std::string& name);
		const std::string& GetName() const;
		void SetDescription(const std::string& s);
		const std::string& GetDescription() const;
		//@}

		//@{
		void AddLayer(Layer* layer);
		int GetLayerCount() const;
		Layer* GetLayerAt(int i) const;
		//@}

		//@{
		/// Compute the minimum bounding rectangle of the model.
		/// @return In case of an empty model or a model without a valid bounding box, it will return an invalid Box3D.
		Box3D GetMinimumBoundingRectangle() const;
		//@}

		//@{
		void SetParentProject(const std::string& id);
		const std::string& GetParentProject() const;
		//@}

	private:
		std::string name_;
		std::string description_;
		std::string parentProjectId_;
		std::vector<std::unique_ptr<Layer>> layers_;
	};
}