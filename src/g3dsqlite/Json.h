// UTF-8编码
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace g3dsqlite {

	/// @brief 轻量JSON值。仅覆盖g3d_shape.params所需的子集（对象、数组、字符串、数字、布尔、null）。
	struct JsonValue {
		enum Type { Null, Boolean, Number, String, Array, Object };

		Type type = Null;
		bool boolValue = false;
		double numberValue = 0;
		std::string stringValue;
		std::vector<JsonValue> arrayValue;
		std::vector<std::pair<std::string, JsonValue>> objectValue;

		const JsonValue* Find(const std::string& key) const;
	};

	/// @brief 轻量JSON解析与字符串转义。
	class Json {
	public:
		static bool Parse(const std::string& text, JsonValue& value);
		/// @brief 将字符串转义为带双引号的JSON字符串字面量。
		static std::string QuoteString(const std::string& text);
		/// @brief 以无损精度（max_digits10）格式化浮点数。
		static std::string NumberToString(double value);
	};
}
