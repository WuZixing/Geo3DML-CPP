// UTF-8编码
#include <g3dxml/XMLIO.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

std::string g3dxml::SchemaVersionToString(SchemaVersion v) {
	switch (v) {
	case Schema_1_0:
		return "1.0";
	case Schema_2_0:
		return "2.0";
	default:
		return "2.x";
	}
}

SchemaVersion g3dxml::StringToSchemaVersion(const std::string& s) {
	if (geo3dml::IsiEqual(s, "1.0")) {
		return Schema_1_0;
	} else if (geo3dml::IsiEqual(s, "2.0")) {
		return Schema_2_0;
	} else if (geo3dml::IsiEqual(s, "2.x")) {
		return Schema_2_x;
	} else {
		return Schema_Unknown;
	}
}

std::string g3dxml::Geo3DMLNamespaceURI(SchemaVersion v) {
	switch (v) {
	case Schema_1_0:
		return "http://www.cgs.gov.cn/geo3dml";
	case Schema_2_0:
		return "http://www.iheg.cgs.gov.cn/Standard/geo3dml";
	default:
        // Schema_2_x
		return "http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x";
	}
}

XMLIO::XMLIO() {
	isOK_ = true;
}

XMLIO::~XMLIO() {

}

bool XMLIO::IsOK() const {
	return isOK_;
}

std::string XMLIO::Error() const {
	return errorMessage_;
}

void XMLIO::SetStatus(bool isOK, const std::string& message) {
	isOK_ = isOK;
	errorMessage_ = message;
}

std::string XMLIO::EscapeXMLText(const std::string& text) {
	std::string escaped;
	escaped.reserve(text.size());
	for (char c : text) {
		switch (c) {
		case '&':
			escaped += "&amp;";
			break;
		case '<':
			escaped += "&lt;";
			break;
		case '>':
			escaped += "&gt;";
			break;
		default:
			escaped += c;
			break;
		}
	}
	return escaped;
}

std::string XMLIO::EscapeXMLAttribute(const std::string& value) {
	std::string escaped;
	escaped.reserve(value.size());
	for (char c : value) {
		switch (c) {
		case '&':
			escaped += "&amp;";
			break;
		case '<':
			escaped += "&lt;";
			break;
		case '>':
			escaped += "&gt;";
			break;
		case '"':
			escaped += "&quot;";
			break;
		case '\'':
			escaped += "&apos;";
			break;
		default:
			escaped += c;
			break;
		}
	}
	return escaped;
}
