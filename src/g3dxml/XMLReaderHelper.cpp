#include <g3dxml/XMLReaderHelper.h>
#include <libxml/xmlreader.h>
#include <fstream>
#include <sstream>
#include <cmath>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cwctype>
#include <geo3dml/Utils.h>

using namespace g3dxml;

#if defined(_WIN32)
#include <windows.h>
/**
* __xmlIOWin32UTF8ToWChar:
* @u8String:  uft-8 string
*
* Convert a string from utf-8 to wchar (WINDOWS ONLY!)
*/
static wchar_t *
__Win32UTF8ToWChar(const char *u8String) {
	wchar_t *wString = NULL;

	if (u8String) {
		int wLen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, u8String, -1, NULL, 0);
		if (wLen) {
			wString = (wchar_t*)malloc(wLen * sizeof(wchar_t));
			if (wString) {
				if (MultiByteToWideChar(CP_UTF8, 0, u8String, -1, wString, wLen) == 0) {
					free(wString);
					wString = NULL;
				}
			}
		}
	}

	return wString;
}
#endif

std::string XMLReaderHelper::DectectFileEncoding(const std::string& filePath) {
#if defined(_WIN32)
	std::ifstream f;
	wchar_t* wPath = __Win32UTF8ToWChar(filePath.c_str());
	if (wPath) {
		f.open(wPath);
		free(wPath);
		wPath = NULL;
	} else {
		f.open(filePath);
	}
#else
	std::ifstream f(filePath);
#endif
	if (f.is_open()) {
		std::string firstLine;
		while (std::getline(f, firstLine)) {
			if (!firstLine.empty()) {
				break;
			}
		}
		f.close();
		if (firstLine.empty()) {
			return "";
		}
		size_t pos = firstLine.find("encoding");
		if (pos == std::string::npos) {
			return "UTF-8";
		}
		pos += 8;
		while (pos < firstLine.size() && std::isspace(static_cast<unsigned char>(firstLine[pos]))) {
			++pos;
		}
		if (pos >= firstLine.size() || firstLine[pos] != '=') {
			return "";
		}
		++pos;
		while (pos < firstLine.size() && std::isspace(static_cast<unsigned char>(firstLine[pos]))) {
			++pos;
		}
		if (pos >= firstLine.size()) {
			return "";
		}
		char quote = firstLine[pos];
		if (quote != '"' && quote != '\'') {
			return "";
		}
		size_t endQuote = firstLine.find(quote, pos + 1);
		if (endQuote == std::string::npos) {
			return "";
		}
		return firstLine.substr(pos + 1, endQuote - pos - 1);
	} else {
		return "";
	}
}

bool XMLReaderHelper::IsUTF8(const std::string& encodingName) {
	if (geo3dml::IsiEqual(encodingName, "utf-8")) {
		return true;
	}
	if (geo3dml::IsiEqual(encodingName, "utf8")) {
		return true;
	}
	return false;
}

std::string XMLReaderHelper::FormatErrorMessageAboutEncoding(const std::string& encodingName, const std::string& filePath) {
	return std::string("Can not open the file, or encoding[") + encodingName + std::string("] of the file is not UTF-8: ") + filePath;
}

bool XMLReaderHelper::IsRelativePath(const std::string& path) {
#if defined(_WIN32)
	wchar_t* wPath = __xmlIOWin32UTF8ToWChar(path.c_str());
	if (wPath == NULL) {
		return true;
	}
	std::wstring widePath(wPath);
	xmlFree(wPath);
	if (widePath.size() >= 2 && widePath[0] == L'\\' && widePath[1] == L'\\') {
		return false;
	}
	if (widePath.size() >= 3 && std::iswalpha(widePath[0]) && widePath[1] == L':'
		&& (widePath[2] == L'\\' || widePath[2] == L'/')) {
		return false;
	}
	return true;
#else
	if (!path.empty() && path.at(0) == '/') {
		return false;
	} else {
		return true;
	}
#endif
}

bool XMLReaderHelper::TextNode(xmlTextReaderPtr reader, const std::string& element, std::string& str) {
	str = "";
	if (xmlTextReaderIsEmptyElement(reader)) {
		return true;
	}
	int depth = 0;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		int nodeType = xmlTextReaderNodeType(reader);
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT) {
			if (depth == 0) {
				if (localName != NULL && geo3dml::IsiEqual(localName, element)) {
					return true;
				}
				str = FormatErrorMessageWithPosition(reader, "unexpected end element " + std::string(localName == NULL ? "" : localName));
				return false;
			}
			--depth;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (!xmlTextReaderIsEmptyElement(reader)) {
				++depth;
			}
		} else if (nodeType == XML_READER_TYPE_TEXT || nodeType == XML_READER_TYPE_CDATA || nodeType == XML_READER_TYPE_SIGNIFICANT_WHITESPACE) {
			const xmlChar* v = xmlTextReaderConstValue(reader);
			if (v != NULL) {
				str += (const char*)v;
			}
		} else if (nodeType == XML_READER_TYPE_ENTITY_REFERENCE) {
			xmlChar* v = xmlTextReaderValue(reader);
			if (v != NULL) {
				str += (const char*)v;
				xmlFree(v);
			}
		}
		status = xmlTextReaderRead(reader);
	}
	str = FormatErrorMessageWithPosition(reader, "missing end element of " + element);
	return false;
}

std::string XMLReaderHelper::AttributeGMLID(xmlTextReaderPtr reader) {
	return Attribute(reader, "gml:id");
}

std::string XMLReaderHelper::Attribute(xmlTextReaderPtr reader, const std::string& attribute) {
	std::string attri;
	xmlChar* v = xmlTextReaderGetAttribute(reader, (const xmlChar*)attribute.c_str());
	if (v != NULL) {
		attri = (const char*)v;
		xmlFree(v);
	}
	return attri;
}

std::string XMLReaderHelper::AttributeIdInHref(xmlTextReaderPtr reader) {
	xmlChar* href = xmlTextReaderGetAttribute(reader, (const xmlChar*)"href");
	if (href == NULL) {
		href = xmlTextReaderGetAttribute(reader, (const xmlChar*)"xlink:href");
	}
	if (href != NULL) {
		std::string id((const char*)href);
		id = id.substr(id.find_last_of('#') + 1);
		xmlFree(href);
		return id;
	} else {
		return std::string();
	}
}

std::string XMLReaderHelper::FormatErrorMessageWithPosition(xmlTextReaderPtr reader, const std::string& message) {
	std::ostringstream ostr;
	ostr << "line " << xmlTextReaderGetParserLineNumber(reader) << ", column " << xmlTextReaderGetParserColumnNumber(reader) << ": " << message;
	return ostr.str();
}

bool XMLReaderHelper::ParseInteger(const std::string& text, int& value) {
	std::vector<int> values;
	if (!ParseIntegerList(text, 1, values)) {
		return false;
	}
	value = values[0];
	return true;
}

bool XMLReaderHelper::ParseDouble(const std::string& text, double& value) {
	std::vector<double> values;
	if (!ParseDoubleList(text, 1, values)) {
		return false;
	}
	value = values[0];
	return true;
}

bool XMLReaderHelper::ParseIntegerList(const std::string& text, int expectedCount, std::vector<int>& values) {
	values.clear();
	const char* cursor = text.c_str();
	char* end = nullptr;
	while (*cursor != '\0') {
		while (std::isspace(static_cast<unsigned char>(*cursor))) {
			++cursor;
		}
		if (*cursor == '\0') {
			break;
		}
		errno = 0;
		long long v = std::strtoll(cursor, &end, 10);
		if (end == cursor || errno == ERANGE || v < INT_MIN || v > INT_MAX) {
			return false;
		}
		values.push_back(static_cast<int>(v));
		cursor = end;
	}
	if (values.empty()) {
		return false;
	}
	if (expectedCount >= 0 && values.size() != static_cast<size_t>(expectedCount)) {
		return false;
	}
	return true;
}

bool XMLReaderHelper::ParseDoubleList(const std::string& text, int expectedCount, std::vector<double>& values) {
	values.clear();
	const char* cursor = text.c_str();
	char* end = nullptr;
	while (*cursor != '\0') {
		while (std::isspace(static_cast<unsigned char>(*cursor))) {
			++cursor;
		}
		if (*cursor == '\0') {
			break;
		}
		errno = 0;
		double v = std::strtod(cursor, &end);
		if (end == cursor || errno == ERANGE || !std::isfinite(v)) {
			return false;
		}
		values.push_back(v);
		cursor = end;
	}
	if (values.empty()) {
		return false;
	}
	if (expectedCount >= 0 && values.size() != static_cast<size_t>(expectedCount)) {
		return false;
	}
	return true;
}
