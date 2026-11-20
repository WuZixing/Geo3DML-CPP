// UTF-8编码
#pragma once

#include <string>
#include <vector>
#include <geo3dml/ObjectFactory.h>

/// libxml2 读取器类型的前置声明，避免在公共头中暴露 libxml/xmlreader.h。
/// 实现文件需自行包含 libxml/xmlreader.h 以获得完整定义。
typedef struct _xmlTextReader xmlTextReader;
typedef xmlTextReader* xmlTextReaderPtr;

namespace g3dxml {

	class XMLReaderHelper {
	public:
		/// Detect file's encoding.
		static std::string DetectFileEncoding(const std::string& filePath);
		/// @deprecated 拼写错误，请使用DetectFileEncoding。
		static std::string DectectFileEncoding(const std::string& filePath);
		static bool IsUTF8(const std::string& encodingName);
		static std::string FormatErrorMessageAboutEncoding(const std::string& encodingName, const std::string& filePath);

		/// Check whether a path is relative.
		static bool IsRelativePath(const std::string& path);

		/// Get an element's text value.
		/// @param reader the XML reader.
		/// @param element name of the element to be parsed.
		/// @param[out] str Output the text value of the element if no error happended, otherwise it will store the error message.
		/// @return Return true if parsing succeeded without any error, otherwise false.
		static bool TextNode(xmlTextReaderPtr reader, const std::string& element, std::string& str);

		/// @brief 读取XML标签的gml:id属性值。
		/// @param reader XML文件读取工具。
		/// @return 标签中的gml:id属性值。
		static std::string AttributeGMLID(xmlTextReaderPtr reader);
		/// @brief 读取XML标签的某属性值。
		/// @param reader XML文件读取工具。
		/// @param attribute XML标签的属性名字。
		/// @return 标签中的属性值。
		static std::string Attribute(xmlTextReaderPtr reader, const std::string& attribute);
		/// @brief 从XML标签的 xlink:href 属性中提取ID值。
		/// @param reader XML文件读取工具。
		/// @return ID属性值。
		static std::string AttributeIdInHref(xmlTextReaderPtr reader);

		static std::string FormatErrorMessageWithPosition(xmlTextReaderPtr reader, const std::string& message);

		/// @brief 严格解析单个整数。要求整个字符串为一个合法整数，不允许尾随垃圾字符，拒绝溢出。
		/// @param text 待解析的字符串。
		/// @param[out] value 解析结果。
		/// @return 解析成功返回true，否则返回false。
		static bool ParseInteger(const std::string& text, int& value);
		/// @brief 严格解析单个浮点数。要求整个字符串为一个合法有限浮点数，不允许尾随垃圾字符，拒绝溢出与非有限值。
		static bool ParseDouble(const std::string& text, double& value);
		/// @brief 严格解析以空白分隔的整数列表。
		/// @param text 待解析的字符串。
		/// @param expectedCount 期望的整数个数。传入负数表示不限制个数。
		/// @param[out] values 解析结果。
		/// @return 解析成功且个数符合期望时返回true，否则返回false。空列表视为失败。
		static bool ParseIntegerList(const std::string& text, int expectedCount, std::vector<int>& values);
		/// @brief 严格解析以空白分隔的浮点数列表。规则同ParseIntegerList。
		static bool ParseDoubleList(const std::string& text, int expectedCount, std::vector<double>& values);
	};
}
