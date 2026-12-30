// UTF-8编码
#pragma once

#include <cstddef>

namespace g3dxml {
	namespace schemadata {

		/// @brief 嵌入的离线模式文件。path为相对schemas目录的路径（正斜杠）。
		struct EmbeddedFile {
			const char* path;
			const unsigned char* data;
			size_t size;
		};

		extern const EmbeddedFile files[];
		extern const int fileCount;
		/// 模式集内容哈希，用作解压目录名，内容变化时自动启用新目录。
		extern const char* const bundleHash;

	}
}
