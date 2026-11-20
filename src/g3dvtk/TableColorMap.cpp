#include <g3dvtk/TableColorMap.h>

using namespace g3dvtk;

TableColorMap::TableColorMap(const std::string& name, const unsigned char* table, int size)
	: name_(name), table_(table), size_(size) {
}

TableColorMap::~TableColorMap() {
}

std::string TableColorMap::Name() const {
	return name_;
}

int TableColorMap::Size() const {
	return size_;
}

void TableColorMap::ColorAt(int i, unsigned char& r, unsigned char& g, unsigned char& b) const {
	if (size_ < 1 || table_ == nullptr) {
		r = 0;
		g = 0;
		b = 0;
		return;
	}
	int index = i;
	if (index < 0) {
		index = 0;
	}
	if (index >= size_) {
		index = size_ - 1;
	}
	r = table_[index * 3];
	g = table_[index * 3 + 1];
	b = table_[index * 3 + 2];
}

void TableColorMap::ColorAt(int i, double& r, double& g, double& b) const {
	unsigned char bR = 0, bG = 0, bB = 0;
	ColorAt(i, bR, bG, bB);
	r = bR / 255.0;
	g = bG / 255.0;
	b = bB / 255.0;
}