#pragma once

#include "TableColorMap.h"

namespace g3dvtk {

	/// Color map of Viridis from <a href="http://www.kennethmoreland.com/color-advice/">Color Map Advice for Scientific Visualization</a>.
	class ColorMapViridis : public TableColorMap {
	public:
		ColorMapViridis();
		virtual ~ColorMapViridis();
	};
}