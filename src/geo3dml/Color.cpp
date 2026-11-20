#include <geo3dml/Color.h>
#include <algorithm>
#include <cmath>

using namespace geo3dml;

namespace {
	unsigned char ColorComponentFromDouble(double v) {
		double clamped = std::min(1.0, std::max(0.0, v));
		return static_cast<unsigned char>(std::floor(clamped * 255.0 + 0.5));
	}
}

Color::Color() {
	color_ = 0;
}

Color::Color(double r, double g, double b, double a) {
	color_ = 0;
	SetR(r);
	SetG(g);
	SetB(b);
	SetA(a);
}

Color::Color(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
	color_ = 0;
	SetR(r);
	SetG(g);
	SetB(b);
	SetA(a);
}

Color::Color(int r, int g, int b, int a) {
	color_ = 0;
	SetR(static_cast<unsigned char>(std::min(255, std::max(0, r))));
	SetG(static_cast<unsigned char>(std::min(255, std::max(0, g))));
	SetB(static_cast<unsigned char>(std::min(255, std::max(0, b))));
	SetA(static_cast<unsigned char>(std::min(255, std::max(0, a))));
}

Color::~Color() {

}

Color& Color::SetR(double r) {
	return SetR(ColorComponentFromDouble(r));
}

Color& Color::SetG(double g) {
	return SetG(ColorComponentFromDouble(g));
}

Color& Color::SetB(double b) {
	return SetB(ColorComponentFromDouble(b));
}

Color& Color::SetA(double a) {
	return SetA(ColorComponentFromDouble(a));
}

Color& Color::SetR(unsigned char r) {
	color_ = (color_ & 0x00FFFFFF) + (static_cast<unsigned long>(r) << 24);
	return *this;
}

Color& Color::SetG(unsigned char g) {
	color_ = (color_ & 0xFF00FFFF) + (static_cast<unsigned long>(g) << 16);
	return *this;
}

Color& Color::SetB(unsigned char b) {
	color_ = (color_ & 0xFFFF00FF) + (static_cast<unsigned long>(b) << 8);
	return *this;
}

Color& Color::SetA(unsigned char a) {
	color_ = (color_ & 0xFFFFFF00) + a;
	return *this;
}

double Color::R() const {
	return r() / 255.0;
}

double Color::G() const {
	return g() / 255.0;
}

double Color::B() const {
	return b() / 255.0;
}

double Color::A() const {
	return a() / 255.0;
}

unsigned char Color::r() const {
	return (color_ & 0xFF000000) >> 24;

}

unsigned char Color::g() const {
	return (unsigned char)((color_ & 0x00FF0000) >> 16);
}

unsigned char Color::b() const {
	return (unsigned char)((color_ & 0x0000FF00) >> 8);
}

unsigned char Color::a() const {
	return (unsigned char)(color_ & 0x000000FF);
}
