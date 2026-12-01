// UTF-8编码
#pragma once

#include <string>
#include <vector>

namespace g3dsqlite {

	/// @brief 属性场值数组的列式编码（小端，见扩展规范8.1）。
	/// f64：float64[count]；i32：int32[count]；u8：uint8[count]；
	/// text：uint32 offsets[count+1] + UTF-8字节串。
	class PropertyValueCodec {
	public:
		static void EncodeDouble(const std::vector<double>& values, std::string& blob);
		static bool DecodeDouble(const void* data, int size, std::vector<double>& values);
		static void EncodeInt(const std::vector<int>& values, std::string& blob);
		static bool DecodeInt(const void* data, int size, std::vector<int>& values);
		static void EncodeBool(const std::vector<bool>& values, std::string& blob);
		static bool DecodeBool(const void* data, int size, std::vector<bool>& values);
		static void EncodeText(const std::vector<std::string>& values, std::string& blob);
		static bool DecodeText(const void* data, int size, std::vector<std::string>& values);
	};
}
