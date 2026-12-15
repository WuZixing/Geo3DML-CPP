// UTF-8编码
#include <geo3dml/ImageDataURI.h>
#include <geo3dml/Base64.h>
#include <filesystem>
#include <fstream>

namespace geo3dml {

	namespace {

		char LowerAscii(char c) {
			return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
		}

		bool StartsWithIgnoreCase(const std::string& text, const char* prefix) {
			for (size_t i = 0; prefix[i] != '\0'; ++i) {
				if (i >= text.size() || LowerAscii(text[i]) != LowerAscii(prefix[i])) {
					return false;
				}
			}
			return true;
		}

		bool IsSchemeChar(char c) {
			return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
		}

		std::string LowerString(const std::string& text) {
			std::string lowered = text;
			for (char& c : lowered) {
				c = LowerAscii(c);
			}
			return lowered;
		}

	}

	bool ImageDataURI::IsRemote(const std::string& uri) {
		return StartsWithIgnoreCase(uri, "http://") || StartsWithIgnoreCase(uri, "https://");
	}

	bool ImageDataURI::IsDataURI(const std::string& uri) {
		return StartsWithIgnoreCase(uri, "data:");
	}
	
	bool ImageDataURI::IsG3dGpkgTexture(const std::string& uri) {
		return StartsWithIgnoreCase(uri, GetG3dGpkgTextureSchemeName().c_str());
	}

	std::string ImageDataURI::GetG3dGpkgTextureSchemeName() {
		return "gpkg-texture:";
	}

	bool ImageDataURI::HasOnlineScheme(const std::string& uri) {
		if (uri.empty()) {
			return false;
		}
        // gpkg-texture 是 GeoPackage 扩展中用于纹理的scheme，也视为透传的路径。
		return IsRemote(uri) || IsDataURI(uri) || IsG3dGpkgTexture(uri);
	}

	std::string ImageDataURI::MimeTypeFromExtension(const std::string& path) {
		std::string extension = LowerString(std::filesystem::path(path).extension().string());
		if (extension == ".png") return "image/png";
		if (extension == ".jpg" || extension == ".jpeg") return "image/jpeg";
		if (extension == ".gif") return "image/gif";
		if (extension == ".bmp") return "image/bmp";
		if (extension == ".tif" || extension == ".tiff") return "image/tiff";
		return "application/octet-stream";
	}

	std::string ImageDataURI::ExtensionFromMimeType(const std::string& mime) {
		std::string lowered = LowerString(mime);
		if (lowered == "image/png") return ".png";
		if (lowered == "image/jpeg" || lowered == "image/jpg") return ".jpg";
		if (lowered == "image/gif") return ".gif";
		if (lowered == "image/bmp") return ".bmp";
		if (lowered == "image/tiff") return ".tif";
		return ".bin";
	}

	std::string ImageDataURI::Build(const std::string& mime, const std::string& bytes) {
		std::string mediaType = mime.empty() ? "application/octet-stream" : mime;
		return "data:" + mediaType + ";base64," + Base64::Encode(bytes.data(), static_cast<int>(bytes.size()));
	}

	bool ImageDataURI::Parse(const std::string& uri, std::string& mime, std::string& bytes) {
		mime.clear();
		bytes.clear();
		if (!IsDataURI(uri)) {
			return false;
		}
		size_t commaPos = uri.find(',');
		if (commaPos == std::string::npos) {
			return false;
		}
		std::string header = LowerString(uri.substr(5, commaPos - 5));
		if (header.find(";base64") == std::string::npos) {
			return false;
		}
		size_t semicolonPos = header.find(';');
		mime = header.substr(0, semicolonPos);
		return Base64::Decode(uri.substr(commaPos + 1), bytes);
	}

	bool ImageDataURI::FromLocalFile(const std::string& path, const std::string& mime, std::string& dataURI, std::string& error) {
		std::ifstream imageFile(path, std::ios::binary);
		if (!imageFile.is_open()) {
			error = "纹理图片读取失败：" + path;
			return false;
		}
		std::string bytes((std::istreambuf_iterator<char>(imageFile)), std::istreambuf_iterator<char>());
		std::string mediaType = mime.empty() ? MimeTypeFromExtension(path) : mime;
		dataURI = Build(mediaType, bytes);
		return true;
	}

}
