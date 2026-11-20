#pragma once

#include <memory>

namespace g3dvtk {

	class ColorMap;

	class ContinuousAttributeColorTransfer {
	public:
		ContinuousAttributeColorTransfer();
		virtual ~ContinuousAttributeColorTransfer();

		ContinuousAttributeColorTransfer(const ContinuousAttributeColorTransfer&) = delete;
		ContinuousAttributeColorTransfer& operator=(const ContinuousAttributeColorTransfer&) = delete;

		void SetAttributeRange(double min, double max);
		void PickUpColor(double value, unsigned char& r, unsigned char& g, unsigned char& b) const;
		void PickUpColor(double value, double& r, double& g, double& b) const;

	private:
		double minValue_, maxValue_;
		std::unique_ptr<ColorMap> colorMap_;
	};
}
