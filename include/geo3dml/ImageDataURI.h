// UTF-8编码
#pragma once

#include <string>

namespace geo3dml {

	/// @brief 图片data URI（RFC 2397）的构造、解析与URI分类。
	/// 本地图片文件内嵌为data URI；网络URL与已内嵌的data URI原样透传。
	class ImageDataURI {
	public:
		/// @brief 是否为网络图片URL（http/https，不区分大小写）。
		static bool IsRemote(const std::string& uri);
		/// @brief 是否为data URI（不区分大小写）。
		static bool IsDataURI(const std::string& uri);
		/// @brief 是否带URI scheme（如data:、http:、gpkg-texture:），据此区别于相对文件路径与Windows盘符路径。
		static bool HasScheme(const std::string& uri);
		/// @brief 按文件扩展名推断图片MIME类型；未知扩展名返回application/octet-stream。
		static std::string MimeTypeFromExtension(const std::string& path);
		/// @brief 按图片MIME类型推断文件扩展名（含点，如.png）；未知类型返回.bin。
		static std::string ExtensionFromMimeType(const std::string& mime);
		/// @brief 构造data URI：data:&lt;mime&gt;;base64,&lt;Base64(bytes)&gt;。mime为空时用application/octet-stream。
		static std::string Build(const std::string& mime, const std::string& bytes);
		/// @brief 解析base64编码的data URI，输出MIME与解码字节。非data URI、非base64或格式非法时返回false。
		static bool Parse(const std::string& uri, std::string& mime, std::string& bytes);
		/// @brief 读取本地图片文件并构造data URI。mime为空时按扩展名推断。读取失败返回false并给出error。
		static bool FromLocalFile(const std::string& path, const std::string& mime, std::string& dataURI, std::string& error);
	};
}
