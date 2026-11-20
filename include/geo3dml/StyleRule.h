#pragma once

#include "Symbolizer.h"
#include "Feature.h"
#include <memory>

namespace geo3dml {

	class StyleRule {
	public:
		/// Make the field definition for the feature ID property.
		static Field GetFieldOfFeatureID();

	public:
		StyleRule();
		virtual ~StyleRule();

		StyleRule(const StyleRule&) = delete;
		StyleRule& operator=(const StyleRule&) = delete;

		void SetSymbolizer(Symbolizer* sym);
		Symbolizer* GetSymbolizer() const;

		virtual bool DoesFeatureMatch(Feature* feature) const;

	private:
		std::unique_ptr<Symbolizer> symbolizer_;
	};
}
