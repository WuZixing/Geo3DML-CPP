#include <g3dvtk/ColorMap.h>
#include <g3dvtk/ColorMapCoolToWarm.h>
#include <g3dvtk/ColorMapPlasma.h>
#include <g3dvtk/ColorMapViridis.h>
#include <random>

using namespace g3dvtk;

ColorMap* ColorMap::NewDefaultMap() {
	return new ColorMapCoolToWarm();
}

ColorMap::ColorMap() {

}

ColorMap::~ColorMap() {

}

void ColorMap::RandomColor(unsigned char& r, unsigned char& g, unsigned char& b) const {
	const int size = Size();
	if (size < 1) {
		r = 0;
		g = 0;
		b = 0;
		return;
	}
	static thread_local std::mt19937 generator(std::random_device{}());
	std::uniform_int_distribution<int> distribution(0, size - 1);
	ColorAt(distribution(generator), r, g, b);
}

void ColorMap::RandomColor(double& r, double& g, double& b) const {
	const int size = Size();
	if (size < 1) {
		r = 0;
		g = 0;
		b = 0;
		return;
	}
	static thread_local std::mt19937 generator(std::random_device{}());
	std::uniform_int_distribution<int> distribution(0, size - 1);
	ColorAt(distribution(generator), r, g, b);
}
