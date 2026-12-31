// UTF-8编码
#pragma once

#include <g3dxml/XMLIO.h>
#include <string>
#include <vector>

namespace g3dxml {

	/// @brief 校验问题的严重级别。
	enum class IssueSeverity {
		Error,		///< 错误：文件无效。
		Warning,	///< 警告：可疑但可读取。
		Info		///< 提示：改进建议或说明。
	};

	/// @brief 单条校验问题。message/suggestion/rawMessage为英文，应用层按code本地化。
	struct ValidationIssue {
		IssueSeverity severity = IssueSeverity::Error;
		/// 机器可读错误码：PARSE、ENCODING、ROOT、INCLUDE、SCHEMA、SCHEMA_MISSING、
		/// NS_MIX、NS_VARIANT、NS_UNKNOWN、NS_SEGMENT。
		std::string code;
		std::string file;			///< 问题所属文件（XInclude展开内容归属源文件）。
		int line = 0;				///< 行号，0表示未知。
		int column = 0;				///< 列号，0表示未知。
		std::string elementPath;	///< 相关元素的XPath式路径，可空。
		std::string message;		///< 原因描述。
		std::string suggestion;		///< 修改建议，可空。
		std::string rawMessage;		///< 解析器原始报文。
	};

	/// @brief 校验选项。
	struct ValidationOptions {
		/// 严格模式：按根元素版本对全文校验，混合命名空间与https变体判错误。
		bool strict = false;
		/// 是否执行XSD模式校验（L2）。false时仅做良构性、编码、根元素与命名空间检查（L1），
		/// 不编译/使用模式集，供快速检查深度或单文件良构性检查使用。缺省true。
		bool schema = true;
	};

	/// @brief Geo3DML XML文档校验器：良构性（L1）与XSD模式（L2）。
	/// 模式集编译期嵌入、离线使用，支持1.0/2.0/2.x。缺省模式识别http/https命名空间变体，
	/// 对文件内混合版本命名空间按子树分段校验；严格模式按根版本整篇校验。
	/// XInclude在模式校验前展开，href中的非ASCII字符（如中文文件名）自动百分号编码，
	/// 校验的是展开后的逻辑文档。
	/// 收集全部问题不短路（致命解析错误除外）。非线程安全（单实例串行使用）；
	/// 模式编译结果进程内缓存，多线程可共用缓存。
	class XMLValidator {
	public:
		XMLValidator();
		~XMLValidator();

		/// @brief 校验单个XML文档。根元素须为Geo3DProject、Geo3DModel或Geo3DMap。
		/// @param file UTF-8编码的文件路径。
		/// @return 无Error级问题时返回true。
		bool Validate(const std::string& file, const ValidationOptions& options = ValidationOptions());

		const std::vector<ValidationIssue>& Issues() const;
		bool IsOK() const;
		/// @brief 致命错误信息（解析失败等），无则为空。
		std::string Error() const;

		/// @brief 根元素命名空间对应的版本（规范化后），未知为Schema_Unknown。
		SchemaVersion RootVersion() const;
		/// @brief 根元素实际命名空间URI。
		std::string RootNamespace() const;
		/// @brief 根元素局部名。
		std::string RootElement() const;

	private:
		std::vector<ValidationIssue> issues_;
		std::string fatal_;
		SchemaVersion rootVersion_ = Schema_Unknown;
		std::string rootNamespace_;
		std::string rootElement_;
	};

	/// @brief 命名空间URI（http或https变体）映射到模式版本，未知返回Schema_Unknown。
	SchemaVersion SchemaVersionFromNamespace(const std::string& uri);
	/// @brief 是否为已知版本的Geo3DML命名空间（http或https变体）。
	bool IsGeo3DMLNamespace(const std::string& uri);

}
