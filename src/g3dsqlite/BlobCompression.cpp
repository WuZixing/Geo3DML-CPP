#include "BlobCompression.h"

#include <zlib.h>
#include <cstring>
#include <vector>

namespace g3dsqlite {

	bool BlobCompression::Compress(const void* data, int size, std::string& compressed) {
		compressed.clear();
		if (size < 0 || (data == nullptr && size > 0)) {
			return false;
		}
		uLongf bound = compressBound(static_cast<uLong>(size));
		compressed.resize(bound);
		uLongf compressedSize = bound;
		int result = compress2(reinterpret_cast<Bytef*>(compressed.data()), &compressedSize,
			static_cast<const Bytef*>(data), static_cast<uLong>(size), Z_DEFAULT_COMPRESSION);
		if (result != Z_OK) {
			compressed.clear();
			return false;
		}
		compressed.resize(compressedSize);
		return true;
	}

	bool BlobCompression::Decompress(const void* data, int size, std::string& raw) {
		raw.clear();
		if (data == nullptr || size <= 0) {
			return false;
		}
		z_stream stream;
		std::memset(&stream, 0, sizeof(stream));
		if (inflateInit(&stream) != Z_OK) {
			return false;
		}
		stream.next_in = static_cast<Bytef*>(const_cast<void*>(data));
		stream.avail_in = static_cast<uInt>(size);
		std::vector<char> buffer(64 * 1024);
		int result = Z_OK;
		do {
			stream.next_out = reinterpret_cast<Bytef*>(buffer.data());
			stream.avail_out = static_cast<uInt>(buffer.size());
			result = inflate(&stream, Z_NO_FLUSH);
			if (result != Z_OK && result != Z_STREAM_END && result != Z_BUF_ERROR) {
				inflateEnd(&stream);
				return false;
			}
			size_t produced = buffer.size() - stream.avail_out;
			raw.append(buffer.data(), produced);
			if (result == Z_BUF_ERROR && produced == 0) {
				inflateEnd(&stream);
				return false;
			}
		} while (result != Z_STREAM_END);
		inflateEnd(&stream);
		return true;
	}
}
