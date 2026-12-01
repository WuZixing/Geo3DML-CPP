#include "ShapeParams.h"
#include "Json.h"

namespace g3dsqlite {

	namespace {

		std::string Vector3JSON(const double v[3]) {
			return "[" + Json::NumberToString(v[0]) + "," + Json::NumberToString(v[1]) + "," + Json::NumberToString(v[2]) + "]";
		}

		bool ReadVector3(const JsonValue& value, double v[3]) {
			if (value.type != JsonValue::Array || value.arrayValue.size() != 3) {
				return false;
			}
			for (int i = 0; i < 3; ++i) {
				if (value.arrayValue[i].type != JsonValue::Number) {
					return false;
				}
				v[i] = value.arrayValue[i].numberValue;
			}
			return true;
		}

		bool ReadIntVector3(const JsonValue& value, int v[3]) {
			if (value.type != JsonValue::Array || value.arrayValue.size() != 3) {
				return false;
			}
			for (int i = 0; i < 3; ++i) {
				if (value.arrayValue[i].type != JsonValue::Number) {
					return false;
				}
				double number = value.arrayValue[i].numberValue;
				if (number < -2147483648.0 || number > 2147483647.0 || number != static_cast<double>(static_cast<int>(number))) {
					return false;
				}
				v[i] = static_cast<int>(number);
			}
			return true;
		}

	}

	namespace shape_params {

		std::string AnnotationLabels(const std::vector<std::string>& labels) {
			std::string json = "{\"labels\":[";
			for (size_t i = 0; i < labels.size(); ++i) {
				if (i > 0) {
					json += ",";
				}
				json += Json::QuoteString(labels[i]);
			}
			json += "]}";
			return json;
		}

		bool ParseAnnotationLabels(const std::string& json, std::vector<std::string>& labels) {
			labels.clear();
			JsonValue root;
			if (!Json::Parse(json, root)) {
				return false;
			}
			const JsonValue* labelsValue = root.Find("labels");
			if (labelsValue == nullptr || labelsValue->type != JsonValue::Array) {
				return false;
			}
			for (const JsonValue& label : labelsValue->arrayValue) {
				if (label.type != JsonValue::String) {
					return false;
				}
				labels.push_back(label.stringValue);
			}
			return true;
		}

		std::string RectifiedGridParams(const geo3dml::RectifiedGrid& grid) {
			const geo3dml::Point3D& origin = grid.Origin();
			const geo3dml::Vector3D& axisI = grid.AxisI();
			const geo3dml::Vector3D& axisJ = grid.AxisJ();
			const geo3dml::Vector3D& axisK = grid.AxisK();
			int lowI = 0, lowJ = 0, lowK = 0, highI = 0, highJ = 0, highK = 0;
			grid.GetCellRange(lowI, lowJ, lowK, highI, highJ, highK);
			double originArray[3] = { origin.x, origin.y, origin.z };
			double axisIArray[3] = { axisI.X(), axisI.Y(), axisI.Z() };
			double axisJArray[3] = { axisJ.X(), axisJ.Y(), axisJ.Z() };
			double axisKArray[3] = { axisK.X(), axisK.Y(), axisK.Z() };
			return "{\"origin\":" + Vector3JSON(originArray)
				+ ",\"axisI\":" + Vector3JSON(axisIArray)
				+ ",\"axisJ\":" + Vector3JSON(axisJArray)
				+ ",\"axisK\":" + Vector3JSON(axisKArray)
				+ ",\"low\":[" + std::to_string(lowI) + "," + std::to_string(lowJ) + "," + std::to_string(lowK) + "]"
				+ ",\"high\":[" + std::to_string(highI) + "," + std::to_string(highJ) + "," + std::to_string(highK) + "]}";
		}

		bool ParseRectifiedGridParams(const std::string& json, double origin[3], double axisI[3], double axisJ[3], double axisK[3], int low[3], int high[3]) {
			JsonValue root;
			if (!Json::Parse(json, root)) {
				return false;
			}
			const JsonValue* originValue = root.Find("origin");
			const JsonValue* axisIValue = root.Find("axisI");
			const JsonValue* axisJValue = root.Find("axisJ");
			const JsonValue* axisKValue = root.Find("axisK");
			const JsonValue* lowValue = root.Find("low");
			const JsonValue* highValue = root.Find("high");
			if (originValue == nullptr || axisIValue == nullptr || axisJValue == nullptr || axisKValue == nullptr || lowValue == nullptr || highValue == nullptr) {
				return false;
			}
			return ReadVector3(*originValue, origin) && ReadVector3(*axisIValue, axisI)
				&& ReadVector3(*axisJValue, axisJ) && ReadVector3(*axisKValue, axisK)
				&& ReadIntVector3(*lowValue, low) && ReadIntVector3(*highValue, high);
		}

	}
}
