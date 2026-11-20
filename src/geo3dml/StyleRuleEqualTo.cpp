#include <geo3dml/StyleRuleEqualTo.h>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <geo3dml/Utils.h>

using namespace geo3dml;

StyleRuleEqualTo::StyleRuleEqualTo(const std::string& fieldName, const std::string& valueLiteral) {
	fieldName_ = fieldName;
	valueLiteral_ = valueLiteral;
}

StyleRuleEqualTo::StyleRuleEqualTo(const Field& fieldDef, const FieldValue* value) {
	fieldName_ = fieldDef.Name();
	if (value != NULL) {
		std::ostringstream ostr;
		switch (value->ValueType()) {
		case Field::ValueType::Boolean: {
			ostr << value->GetBool();
			valueLiteral_ = ostr.str();
			break;
		}
		case Field::ValueType::Integer: {
			ostr << value->GetInt();
			valueLiteral_ = ostr.str();
			break;
		}
		case Field::ValueType::Double: {
			ostr << std::setprecision(std::numeric_limits<double>::max_digits10) << value->GetDouble();
			valueLiteral_ = ostr.str();
			break;
		}
		case Field::ValueType::Text: {
			ostr << value->GetString();
			valueLiteral_ = value->GetString();
			break;
		}
		default:
			break;
		}
	}
}

StyleRuleEqualTo::~StyleRuleEqualTo() {

}

void StyleRuleEqualTo::SetFieldName(const std::string& fieldName) {
	fieldName_ = fieldName;
}

const std::string& StyleRuleEqualTo::GetFieldName() const {
	return fieldName_;
}

void StyleRuleEqualTo::SetValueLiteral(const std::string& valueLiteral) {
	valueLiteral_ = valueLiteral;
}

const std::string& StyleRuleEqualTo::GetValueLiteral() const {
	return valueLiteral_;
}

bool StyleRuleEqualTo::DoesFeatureMatch(Feature* feature) const {
	if (fieldName_ == StyleRule::GetFieldOfFeatureID().Name()) {
		return valueLiteral_ == feature->GetID();
	} else {
		const geo3dml::FieldValue* fieldValue = feature->GetField(fieldName_);
		if (fieldValue == nullptr) {
			return false;
		}
		switch (fieldValue->ValueType()) {
		case Field::ValueType::Boolean: {
			return IsTrue(valueLiteral_) == fieldValue->GetBool();
		}
		case Field::ValueType::Integer: {
			int v = (int)strtol(valueLiteral_.c_str(), NULL, 10);
			return v == fieldValue->GetInt();
		}
		case Field::ValueType::Double: {
			double v = strtod(valueLiteral_.c_str(), NULL);
			double tolerance = 1e-6 * std::max(1.0, std::fabs(fieldValue->GetDouble()));
			return std::fabs(fieldValue->GetDouble() - v) < tolerance;
		}
		case Field::ValueType::Text: {
			return valueLiteral_ == fieldValue->GetString();
		}
		default:
			return false;
		}
	}
}
