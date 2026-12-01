#include "Json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>

namespace g3dsqlite {

	namespace {

		class JsonParser {
		public:
			explicit JsonParser(const std::string& text) : text_(text), pos_(0) {
			}

			bool Parse(JsonValue& value) {
				SkipWhitespace();
				if (!ParseValue(value)) {
					return false;
				}
				SkipWhitespace();
				return pos_ == text_.size();
			}

		private:
			void SkipWhitespace() {
				while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\r' || text_[pos_] == '\n')) {
					++pos_;
				}
			}

			bool Consume(char expected) {
				SkipWhitespace();
				if (pos_ < text_.size() && text_[pos_] == expected) {
					++pos_;
					return true;
				}
				return false;
			}

			bool ParseValue(JsonValue& value) {
				SkipWhitespace();
				if (pos_ >= text_.size()) {
					return false;
				}
				char c = text_[pos_];
				if (c == '{') {
					return ParseObject(value);
				}
				if (c == '[') {
					return ParseArray(value);
				}
				if (c == '"') {
					value.type = JsonValue::String;
					return ParseString(value.stringValue);
				}
				if (c == 't') {
					if (text_.compare(pos_, 4, "true") == 0) {
						pos_ += 4;
						value.type = JsonValue::Boolean;
						value.boolValue = true;
						return true;
					}
					return false;
				}
				if (c == 'f') {
					if (text_.compare(pos_, 5, "false") == 0) {
						pos_ += 5;
						value.type = JsonValue::Boolean;
						value.boolValue = false;
						return true;
					}
					return false;
				}
				if (c == 'n') {
					if (text_.compare(pos_, 4, "null") == 0) {
						pos_ += 4;
						value.type = JsonValue::Null;
						return true;
					}
					return false;
				}
				return ParseNumber(value);
			}

			bool ParseObject(JsonValue& value) {
				if (!Consume('{')) {
					return false;
				}
				value.type = JsonValue::Object;
				SkipWhitespace();
				if (Consume('}')) {
					return true;
				}
				while (true) {
					SkipWhitespace();
					std::string key;
					if (!ParseString(key)) {
						return false;
					}
					if (!Consume(':')) {
						return false;
					}
					JsonValue member;
					if (!ParseValue(member)) {
						return false;
					}
					value.objectValue.emplace_back(key, member);
					if (Consume('}')) {
						return true;
					}
					if (!Consume(',')) {
						return false;
					}
				}
			}

			bool ParseArray(JsonValue& value) {
				if (!Consume('[')) {
					return false;
				}
				value.type = JsonValue::Array;
				SkipWhitespace();
				if (Consume(']')) {
					return true;
				}
				while (true) {
					JsonValue element;
					if (!ParseValue(element)) {
						return false;
					}
					value.arrayValue.push_back(element);
					if (Consume(']')) {
						return true;
					}
					if (!Consume(',')) {
						return false;
					}
				}
			}

			bool ParseString(std::string& text) {
				if (!Consume('"')) {
					return false;
				}
				text.clear();
				while (pos_ < text_.size()) {
					char c = text_[pos_++];
					if (c == '"') {
						return true;
					}
					if (c != '\\') {
						text.push_back(c);
						continue;
					}
					if (pos_ >= text_.size()) {
						return false;
					}
					char escaped = text_[pos_++];
					switch (escaped) {
					case '"': text.push_back('"'); break;
					case '\\': text.push_back('\\'); break;
					case '/': text.push_back('/'); break;
					case 'b': text.push_back('\b'); break;
					case 'f': text.push_back('\f'); break;
					case 'n': text.push_back('\n'); break;
					case 'r': text.push_back('\r'); break;
					case 't': text.push_back('\t'); break;
					case 'u': {
						unsigned int code = 0;
						if (!ParseHex4(code)) {
							return false;
						}
						if (code >= 0xD800 && code <= 0xDBFF) {
							if (pos_ + 1 < text_.size() && text_[pos_] == '\\' && text_[pos_ + 1] == 'u') {
								pos_ += 2;
								unsigned int low = 0;
								if (!ParseHex4(low) || low < 0xDC00 || low > 0xDFFF) {
									return false;
								}
								code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
							} else {
								return false;
							}
						}
						AppendUTF8(text, code);
						break;
					}
					default:
						return false;
					}
				}
				return false;
			}

			bool ParseHex4(unsigned int& code) {
				if (pos_ + 4 > text_.size()) {
					return false;
				}
				code = 0;
				for (int i = 0; i < 4; ++i) {
					char c = text_[pos_++];
					unsigned int digit = 0;
					if (c >= '0' && c <= '9') {
						digit = c - '0';
					} else if (c >= 'a' && c <= 'f') {
						digit = c - 'a' + 10;
					} else if (c >= 'A' && c <= 'F') {
						digit = c - 'A' + 10;
					} else {
						return false;
					}
					code = (code << 4) | digit;
				}
				return true;
			}

			static void AppendUTF8(std::string& text, unsigned int code) {
				if (code <= 0x7F) {
					text.push_back(static_cast<char>(code));
				} else if (code <= 0x7FF) {
					text.push_back(static_cast<char>(0xC0 | (code >> 6)));
					text.push_back(static_cast<char>(0x80 | (code & 0x3F)));
				} else if (code <= 0xFFFF) {
					text.push_back(static_cast<char>(0xE0 | (code >> 12)));
					text.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
					text.push_back(static_cast<char>(0x80 | (code & 0x3F)));
				} else {
					text.push_back(static_cast<char>(0xF0 | (code >> 18)));
					text.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
					text.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
					text.push_back(static_cast<char>(0x80 | (code & 0x3F)));
				}
			}

			bool ParseNumber(JsonValue& value) {
				size_t start = pos_;
				if (pos_ < text_.size() && text_[pos_] == '-') {
					++pos_;
				}
				size_t digitsStart = pos_;
				while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
					++pos_;
				}
				if (pos_ == digitsStart) {
					return false;
				}
				if (pos_ < text_.size() && text_[pos_] == '.') {
					++pos_;
					size_t fractionStart = pos_;
					while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
						++pos_;
					}
					if (pos_ == fractionStart) {
						return false;
					}
				}
				if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
					++pos_;
					if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) {
						++pos_;
					}
					size_t exponentStart = pos_;
					while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
						++pos_;
					}
					if (pos_ == exponentStart) {
						return false;
					}
				}
				std::string token = text_.substr(start, pos_ - start);
				char* end = nullptr;
				double number = std::strtod(token.c_str(), &end);
				if (end != token.c_str() + token.size() || !std::isfinite(number)) {
					return false;
				}
				value.type = JsonValue::Number;
				value.numberValue = number;
				return true;
			}

			const std::string& text_;
			size_t pos_;
		};

	}

	const JsonValue* JsonValue::Find(const std::string& key) const {
		if (type != Object) {
			return nullptr;
		}
		for (const auto& member : objectValue) {
			if (member.first == key) {
				return &member.second;
			}
		}
		return nullptr;
	}

	bool Json::Parse(const std::string& text, JsonValue& value) {
		JsonParser parser(text);
		return parser.Parse(value);
	}

	std::string Json::QuoteString(const std::string& text) {
		std::string quoted = "\"";
		for (unsigned char c : text) {
			switch (c) {
			case '"': quoted += "\\\""; break;
			case '\\': quoted += "\\\\"; break;
			case '\b': quoted += "\\b"; break;
			case '\f': quoted += "\\f"; break;
			case '\n': quoted += "\\n"; break;
			case '\r': quoted += "\\r"; break;
			case '\t': quoted += "\\t"; break;
			default:
				if (c < 0x20) {
					char buffer[8];
					std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
					quoted += buffer;
				} else {
					quoted.push_back(static_cast<char>(c));
				}
				break;
			}
		}
		quoted += "\"";
		return quoted;
	}

	std::string Json::NumberToString(double value) {
		std::ostringstream output;
		output.imbue(std::locale::classic());
		output << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
		return output.str();
	}
}
