#include <geo3dml/StyleRule.h>

using namespace geo3dml;

Field StyleRule::GetFieldOfFeatureID() {
	return Field().Name("gml:id").DataType(Field::Text);
}

StyleRule::StyleRule() {
}

StyleRule::~StyleRule() {
}

void StyleRule::SetSymbolizer(Symbolizer* sym) {
	if (symbolizer_.get() != sym) {
		symbolizer_.reset(sym);
	}
}

Symbolizer* StyleRule::GetSymbolizer() const {
	return symbolizer_.get();
}

bool StyleRule::DoesFeatureMatch(Feature* feature) const {
	// match any feature.
	return true;
}
