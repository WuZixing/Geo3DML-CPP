#pragma once

#include "TableColorMap.h"

namespace g3dvtk {

	/// Color map of Plasma from <a href="http://www.kennethmoreland.com/color-advice/">Color Map Advice for Scientific Visualization</a>.
	class ColorMapPlasma : public TableColorMap {
	public:
		ColorMapPlasma();
		virtual ~ColorMapPlasma();
	};
}