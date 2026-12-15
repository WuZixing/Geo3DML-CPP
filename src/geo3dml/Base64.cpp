// UTF-8编码
#include <geo3dml/Base64.h>

namespace geo3dml {

	namespace {
		const char Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

		int AlphabetValue(char c) {
			if (c >= 'A' && c <= 'Z') {
				return c - 'A';
			}
			if (c >= 'a' && c <= 'z') {
				return c - 'a' + 26;
			}
			if (c >= '0' && c <= '9') {
				return c - '0' + 52;
			}
			if (c == '+') {
				return 62;
			}
			if (c == '/') {
				return 63;
			}
			return -1;
		}

		bool IsWhitespace(char c) {
			return c == ' ' || c == '\t' || c == '\r' || c == '\n';
		}
	}

	std::string Base64::Encode(const void* data, int size) {
		std::string encoded;
		if (data == nullptr || size <= 0) {
			return encoded;
		}
		const unsigned char* bytes = static_cast<const unsigned char*>(data);
		encoded.reserve(((size + 2) / 3) * 4);
		int i = 0;
		for (; i + 2 < size; i += 3) {
			unsigned int group = (static_cast<unsigned int>(bytes[i]) << 16) | (static_cast<unsigned int>(bytes[i + 1]) << 8) | bytes[i + 2];
			encoded.push_back(Alphabet[(group >> 18) & 0x3F]);
			encoded.push_back(Alphabet[(group >> 12) & 0x3F]);
			encoded.push_back(Alphabet[(group >> 6) & 0x3F]);
			encoded.push_back(Alphabet[group & 0x3F]);
		}
		if (i + 1 == size) {
			unsigned int group = static_cast<unsigned int>(bytes[i]) << 16;
			encoded.push_back(Alphabet[(group >> 18) & 0x3F]);
			encoded.push_back(Alphabet[(group >> 12) & 0x3F]);
			encoded.append("==");
		} else if (i + 2 == size) {
			unsigned int group = (static_cast<unsigned int>(bytes[i]) << 16) | (static_cast<unsigned int>(bytes[i + 1]) << 8);
			encoded.push_back(Alphabet[(group >> 18) & 0x3F]);
			encoded.push_back(Alphabet[(group >> 12) & 0x3F]);
			encoded.push_back(Alphabet[(group >> 6) & 0x3F]);
			encoded.push_back('=');
		}
		return encoded;
	}

	bool Base64::Decode(const std::string& text, std::string& bytes) {
		bytes.clear();
		unsigned int group = 0;
		int groupSize = 0;
		int padding = 0;
		for (char c : text) {
			if (IsWhitespace(c)) {
				continue;
			}
			if (c == '=') {
				++padding;
				if (padding > 2) {
					return false;
				}
				continue;
			}
			if (padding > 0) {
				return false;
			}
			int value = AlphabetValue(c);
			if (value < 0) {
				return false;
			}
			group = (group << 6) | static_cast<unsigned int>(value);
			++groupSize;
			if (groupSize == 4) {
				bytes.push_back(static_cast<char>((group >> 16) & 0xFF));
				bytes.push_back(static_cast<char>((group >> 8) & 0xFF));
				bytes.push_back(static_cast<char>(group & 0xFF));
				group = 0;
				groupSize = 0;
			}
		}
		if (groupSize == 1) {
			return false;
		}
		if (groupSize == 2) {
			if (padding != 2) {
				return false;
			}
			bytes.push_back(static_cast<char>((group >> 4) & 0xFF));
		} else if (groupSize == 3) {
			if (padding != 1) {
				return false;
			}
			bytes.push_back(static_cast<char>((group >> 10) & 0xFF));
			bytes.push_back(static_cast<char>((group >> 2) & 0xFF));
		} else if (padding != 0) {
			return false;
		}
		return true;
	}
}
