// UTF-8编码
#pragma once

#if defined(_WIN32)

#include <windows.h>
#include <cstdlib>

namespace g3dxml {

	/// @brief 将UTF-8编码的路径字符串转换为Win32宽字符路径。
	/// @param u8String UTF-8编码的路径字符串。
	/// @return 转换成功返回宽字符路径，由调用方用std::free释放；失败返回nullptr。
	inline wchar_t* Win32UTF8ToWChar(const char* u8String) {
		if (u8String == nullptr) {
			return nullptr;
		}
		int wLen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, u8String, -1, nullptr, 0);
		if (wLen == 0) {
			return nullptr;
		}
		wchar_t* wString = static_cast<wchar_t*>(std::malloc(wLen * sizeof(wchar_t)));
		if (wString == nullptr) {
			return nullptr;
		}
		if (MultiByteToWideChar(CP_UTF8, 0, u8String, -1, wString, wLen) == 0) {
			std::free(wString);
			return nullptr;
		}
		return wString;
	}
}

#endif
