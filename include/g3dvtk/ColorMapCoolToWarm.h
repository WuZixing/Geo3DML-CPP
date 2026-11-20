#pragma once

#include "TableColorMap.h"

namespace g3dvtk {

	/// Diverging color map of Cool To Warm from <a href="http://www.kennethmoreland.com/color-advice/">Color Map Advice for Scientific Visualization</a>.
	class ColorMapCoolToWarm : public TableColorMap {
	public:
		ColorMapCoolToWarm();
		virtual ~ColorMapCoolToWarm();
	};
}