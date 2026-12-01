// UTF-8编码
#pragma once

#include <string>

namespace g3dsqlite {

	/// @brief Base64编解码（Geo3DML标准附录C代码表：[A-Z][a-z][0-9]+/=）。
	/// 用于XML base64Binary嵌入流与WKB字节流之间的桥接。
	class Base64 {
	public:
		static std::string Encode(const void* data, int size);
		/// @brief 解码Base64字符串。忽略空白字符；非法字符或非法填充时返回false。
		static bool Decode(const std::string& text, std::string& bytes);
	};
}
