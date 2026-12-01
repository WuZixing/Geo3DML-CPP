// UTF-8编码
#pragma once

#include <string>

namespace g3dsqlite {

	/// @brief BLOB的zlib（RFC 1950）压缩与解压。容器级包装，非几何编码的一部分。
	class BlobCompression {
	public:
		static bool Compress(const void* data, int size, std::string& compressed);
		static bool Decompress(const void* data, int size, std::string& raw);
	};
}
