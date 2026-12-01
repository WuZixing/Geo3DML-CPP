#include "PropertyValueCodec.h"

#include <cstdint>
#include <cstring>

namespace g3dsqlite {

	namespace {

		void AppendUInt32(std::string& blob, unsigned int value) {
			for (int i = 0; i < 4; ++i) {
				blob.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
			}
		}

		unsigned int ReadUInt32(const unsigned char* data) {
			unsigned int value = 0;
			for (int i = 0; i < 4; ++i) {
				value |= static_cast<unsigned int>(data[i]) << (8 * i);
			}
			return value;
		}

	}

	void PropertyValueCodec::EncodeDouble(const std::vector<double>& values, std::string& blob) {
		blob.clear();
		blob.reserve(values.size() * 8);
		for (double value : values) {
			std::uint64_t bits = 0;
			std::memcpy(&bits, &value, sizeof(bits));
			for (int i = 0; i < 8; ++i) {
				blob.push_back(static_cast<char>((bits >> (8 * i)) & 0xFF));
			}
		}
	}

	bool PropertyValueCodec::DecodeDouble(const void* data, int size, std::vector<double>& values) {
		values.clear();
		if (data == nullptr || size < 0 || size % 8 != 0) {
			return false;
		}
		const unsigned char* bytes = static_cast<const unsigned char*>(data);
		int count = size / 8;
		values.reserve(count);
		for (int i = 0; i < count; ++i) {
			std::uint64_t bits = 0;
			for (int b = 0; b < 8; ++b) {
				bits |= static_cast<std::uint64_t>(bytes[i * 8 + b]) << (8 * b);
			}
			double value = 0;
			std::memcpy(&value, &bits, sizeof(value));
			values.push_back(value);
		}
		return true;
	}

	void PropertyValueCodec::EncodeInt(const std::vector<int>& values, std::string& blob) {
		blob.clear();
		blob.reserve(values.size() * 4);
		for (int value : values) {
			AppendUInt32(blob, static_cast<unsigned int>(value));
		}
	}

	bool PropertyValueCodec::DecodeInt(const void* data, int size, std::vector<int>& values) {
		values.clear();
		if (data == nullptr || size < 0 || size % 4 != 0) {
			return false;
		}
		const unsigned char* bytes = static_cast<const unsigned char*>(data);
		int count = size / 4;
		values.reserve(count);
		for (int i = 0; i < count; ++i) {
			values.push_back(static_cast<int>(ReadUInt32(bytes + i * 4)));
		}
		return true;
	}

	void PropertyValueCodec::EncodeBool(const std::vector<bool>& values, std::string& blob) {
		blob.clear();
		blob.reserve(values.size());
		for (bool value : values) {
			blob.push_back(value ? '\1' : '\0');
		}
	}

	bool PropertyValueCodec::DecodeBool(const void* data, int size, std::vector<bool>& values) {
		values.clear();
		if (data == nullptr || size < 0) {
			return false;
		}
		const unsigned char* bytes = static_cast<const unsigned char*>(data);
		values.reserve(size);
		for (int i = 0; i < size; ++i) {
			if (bytes[i] > 1) {
				return false;
			}
			values.push_back(bytes[i] != 0);
		}
		return true;
	}

	void PropertyValueCodec::EncodeText(const std::vector<std::string>& values, std::string& blob) {
		blob.clear();
		unsigned int offset = 0;
		AppendUInt32(blob, 0);
		for (const std::string& value : values) {
			offset += static_cast<unsigned int>(value.size());
			AppendUInt32(blob, offset);
		}
		for (const std::string& value : values) {
			blob += value;
		}
	}

	bool PropertyValueCodec::DecodeText(const void* data, int size, std::vector<std::string>& values) {
		values.clear();
		if (data == nullptr || size < 4) {
			return false;
		}
		const unsigned char* bytes = static_cast<const unsigned char*>(data);
		if (ReadUInt32(bytes) != 0) {
			return false;
		}
		int count = 0;
		while (true) {
			std::int64_t tableBytes = static_cast<std::int64_t>(count + 1) * 4;
			if (tableBytes > size) {
				return false;
			}
			std::int64_t offset = ReadUInt32(bytes + count * 4);
			if (offset + tableBytes == size) {
				break;
			}
			if (offset + tableBytes > size) {
				return false;
			}
			++count;
		}
		for (int i = 0; i < count; ++i) {
			if (ReadUInt32(bytes + (i + 1) * 4) < ReadUInt32(bytes + i * 4)) {
				return false;
			}
		}
		const char* textStart = reinterpret_cast<const char*>(bytes) + static_cast<size_t>(count + 1) * 4;
		values.reserve(count);
		for (int i = 0; i < count; ++i) {
			unsigned int begin = ReadUInt32(bytes + i * 4);
			unsigned int end = ReadUInt32(bytes + (i + 1) * 4);
			values.emplace_back(textStart + begin, end - begin);
		}
		return true;
	}
}
