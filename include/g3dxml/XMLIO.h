// UTF-8编码
#pragma once

#include <string>

namespace g3dxml {

	/// Versions of Geo3DML XML schema.
	enum SchemaVersion {
		Schema_Unknown,
		Schema_1_0,		///< v1.0，即中国地质调查局标准。
		Schema_2_0,		///< v2.0，即中国地理信息协会标准。
		Schema_2_x,		///< v2.x
	};
	std::string SchemaVersionToString(SchemaVersion v);
	SchemaVersion StringToSchemaVersion(const std::string& s);
	/// @brief Geo3DML标准的XML命名空间URI。
	std::string Geo3DMLNamespaceURI(SchemaVersion v);

	class XMLIO {
	public:
		XMLIO();
		virtual ~XMLIO();

		bool IsOK() const;
		std::string Error() const;

		/// @brief 转义XML文本内容中的特殊字符（&、<、>）。
		static std::string EscapeXMLText(const std::string& text);
		/// @brief 转义XML属性值中的特殊字符（&、<、>、双引号、单引号）。
		static std::string EscapeXMLAttribute(const std::string& value);

	protected:
		void SetStatus(bool isOK, const std::string& message = "");

	private:
		bool isOK_;
		std::string errorMessage_;
	};
}
