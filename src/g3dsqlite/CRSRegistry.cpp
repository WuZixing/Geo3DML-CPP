#include "CRSRegistry.h"
#include "BuiltinCRSData.h"

#include <geo3dml/Utils.h>
#include <algorithm>
#include <charconv>

namespace g3dsqlite {

	namespace {

		const char* const CRSSourceSchemaSQL = R"SQL(
CREATE TABLE IF NOT EXISTS g3d_crs_source (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  srs_id INTEGER NOT NULL REFERENCES gpkg_spatial_ref_sys(srs_id),
  geo3dml_crs_id TEXT,
  geo3dml_crs_param TEXT,
  vertical_category TEXT,
  vertical_value TEXT
);
CREATE INDEX IF NOT EXISTS idx_g3d_crs_source_srs_id ON g3d_crs_source (srs_id);
)SQL";

		constexpr int LocalSrsIdBase = 1000000;

		std::string Trim(const std::string& text) {
			size_t begin = text.find_first_not_of(" \t\r\n");
			if (begin == std::string::npos) {
				return std::string();
			}
			size_t end = text.find_last_not_of(" \t\r\n");
			return text.substr(begin, end - begin + 1);
		}

		std::string ToLower(const std::string& text) {
			std::string lowered = text;
			std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
				return static_cast<char>((c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c);
			});
			return lowered;
		}

		bool ParseStrictInteger(const std::string& text, int& value) {
			if (text.empty()) {
				return false;
			}
			auto result = std::from_chars(text.data(), text.data() + text.size(), value);
			return result.ec == std::errc() && result.ptr == text.data() + text.size();
		}

		std::string EscapeWKTString(const std::string& text) {
			std::string escaped;
			for (char c : text) {
				if (c == '"') {
					escaped += "\"\"";
				} else {
					escaped += c;
				}
			}
			return escaped;
		}

		bool QueryInt(SQLiteConnection& connection, const std::string& sql, int& value) {
			SQLiteStatement statement;
			if (!connection.Prepare(sql, statement) || statement.Step() != StepResult::Row) {
				return false;
			}
			value = statement.ColumnInt(0);
			return true;
		}

		bool BindTextOrNull(SQLiteStatement& statement, int index, const std::string& value) {
			return value.empty() ? statement.BindNull(index) : statement.BindText(index, value);
		}

		std::string ColumnTextOrEmpty(const SQLiteStatement& statement, int index) {
			return statement.IsColumnNull(index) ? std::string() : statement.ColumnText(index);
		}

		bool FindEntry(const builtin_crs::CRSEntry* entries, int count, int epsgCode, std::string& name, CRSWKT& wkt) {
			for (int i = 0; i < count; ++i) {
				if (entries[i].epsgCode == epsgCode) {
					name = entries[i].name;
					wkt.wkt1 = entries[i].wkt1;
					wkt.wkt2 = entries[i].wkt2;
					return true;
				}
			}
			return false;
		}

		bool MatchAlias(const std::string& name, int& epsgCode) {
			for (int i = 0; i < builtin_crs::AliasCount; ++i) {
				if (geo3dml::IsiEqual(name, builtin_crs::Aliases[i].alias)) {
					epsgCode = builtin_crs::Aliases[i].epsgCode;
					return true;
				}
			}
			return false;
		}

		bool MatchEntryName(const builtin_crs::CRSEntry* entries, int count, const std::string& name, int& epsgCode) {
			for (int i = 0; i < count; ++i) {
				if (geo3dml::IsiEqual(name, entries[i].name)) {
					epsgCode = entries[i].epsgCode;
					return true;
				}
			}
			return false;
		}

	}

	CRSRegistry::CRSRegistry(Container& container) : container_(container) {
	}

	bool CRSRegistry::EnsureSchema() {
		SetStatus(true);
		if (!container_.Connection().Execute(CRSSourceSchemaSQL)) {
			SetStatus(false, "创建g3d_crs_source表失败：" + container_.Connection().Error());
			return false;
		}
		if (!container_.IsExtensionRegistered("g3d_crs_source", "", Container::ExtensionName)) {
			if (!container_.RegisterExtension("g3d_crs_source", "", Container::ExtensionName, "read-write", Container::ExtensionDefinitionURI)) {
				SetStatus(false, "登记g3d_crs_source扩展失败：" + container_.Error());
				return false;
			}
		}
		return true;
	}

	void CRSRegistry::SetExplicitWKT(const std::string& crsIdentifier, const CRSWKT& wkt) {
		explicitWKT_[Trim(crsIdentifier)] = wkt;
	}

	bool CRSRegistry::ParseEPSGCode(const std::string& text, int& epsgCode) {
		std::string trimmed = ToLower(Trim(text));
		if (trimmed.empty()) {
			return false;
		}
		const std::string epsgPrefix = "epsg:";
		const std::string urnPrefix = "urn:ogc:def:crs:epsg:";
		const std::string httpPrefix = "http://www.opengis.net/def/crs/epsg/";
		const std::string httpsPrefix = "https://www.opengis.net/def/crs/epsg/";
		std::string codeText;
		if (trimmed.compare(0, epsgPrefix.size(), epsgPrefix) == 0) {
			codeText = trimmed.substr(epsgPrefix.size());
		} else if (trimmed.compare(0, urnPrefix.size(), urnPrefix) == 0) {
			size_t lastColon = trimmed.rfind(':');
			codeText = trimmed.substr(lastColon + 1);
		} else if (trimmed.compare(0, httpPrefix.size(), httpPrefix) == 0) {
			codeText = trimmed.substr(httpPrefix.size());
			size_t lastSlash = codeText.rfind('/');
			if (lastSlash == std::string::npos) {
				return false;
			}
			codeText = codeText.substr(lastSlash + 1);
		} else if (trimmed.compare(0, httpsPrefix.size(), httpsPrefix) == 0) {
			codeText = trimmed.substr(httpsPrefix.size());
			size_t lastSlash = codeText.rfind('/');
			if (lastSlash == std::string::npos) {
				return false;
			}
			codeText = codeText.substr(lastSlash + 1);
		} else {
			return false;
		}
		return ParseStrictInteger(codeText, epsgCode) && epsgCode > 0;
	}

	bool CRSRegistry::FindHorizontalCRS(int epsgCode, std::string& name, CRSWKT& wkt) {
		return FindEntry(builtin_crs::HorizontalCRS, builtin_crs::HorizontalCRSCount, epsgCode, name, wkt);
	}

	bool CRSRegistry::FindVerticalCRS(int epsgCode, std::string& name, CRSWKT& wkt) {
		return FindEntry(builtin_crs::VerticalCRS, builtin_crs::VerticalCRSCount, epsgCode, name, wkt);
	}

	bool CRSRegistry::ResolveHorizontalCRS(const std::string& crsId, const std::string& crsParam, ResolvedCRS& resolved) {
		std::string id = Trim(crsId);
		int epsgCode = 0;
		bool hasEPSGCode = ParseEPSGCode(id, epsgCode);
		if (!hasEPSGCode && geo3dml::IsiEqual(id, "EPSG")) {
			hasEPSGCode = ParseStrictInteger(Trim(crsParam), epsgCode) && epsgCode > 0;
		}
		if (hasEPSGCode) {
			std::string epsgKey = "EPSG:" + std::to_string(epsgCode);
			auto explicitIt = explicitWKT_.find(id);
			if (explicitIt == explicitWKT_.end()) {
				explicitIt = explicitWKT_.find(epsgKey);
			}
			if (explicitIt != explicitWKT_.end()) {
				resolved.srsId = epsgCode;
				resolved.organization = "EPSG";
				resolved.organizationCoordsysId = epsgCode;
				resolved.name = epsgKey;
				resolved.wkt = explicitIt->second;
				return true;
			}
			if (FindHorizontalCRS(epsgCode, resolved.name, resolved.wkt)) {
				resolved.srsId = epsgCode;
				resolved.organization = "EPSG";
				resolved.organizationCoordsysId = epsgCode;
				return true;
			}
			SetStatus(false, "内置WKT库未覆盖EPSG代码" + std::to_string(epsgCode) + "，可通过SetExplicitWKT提供WKT");
			return false;
		}
		auto explicitIt = explicitWKT_.find(id);
		if (!id.empty() && explicitIt != explicitWKT_.end()) {
			if (!AllocateLocalSrsId(resolved.srsId)) {
				return false;
			}
			resolved.organization = "Geo3DML";
			resolved.organizationCoordsysId = resolved.srsId;
			resolved.name = id;
			resolved.wkt = explicitIt->second;
			return true;
		}
		int matchedCode = 0;
		bool matched = !id.empty()
			&& (MatchEntryName(builtin_crs::HorizontalCRS, builtin_crs::HorizontalCRSCount, id, matchedCode) || MatchAlias(id, matchedCode));
		if (matched && FindHorizontalCRS(matchedCode, resolved.name, resolved.wkt)) {
			resolved.srsId = matchedCode;
			resolved.organization = "EPSG";
			resolved.organizationCoordsysId = matchedCode;
			return true;
		}
		if (!id.empty()) {
			if (!AllocateLocalSrsId(resolved.srsId)) {
				return false;
			}
			resolved.organization = "Geo3DML";
			resolved.organizationCoordsysId = resolved.srsId;
			resolved.name = id;
			std::string escapedName = EscapeWKTString(id);
			resolved.wkt.wkt1 = "LOCAL_CS[\"" + escapedName + "\",LOCAL_DATUM[\"" + escapedName + "\",10000],UNIT[\"metre\",1,AUTHORITY[\"EPSG\",\"9001\"]],AXIS[\"X\",EAST],AXIS[\"Y\",NORTH],AXIS[\"Z\",UP]]";
			resolved.wkt.wkt2 = "ENGCRS[\"" + escapedName + "\",EDATUM[\"" + escapedName + "\"],CS[Cartesian,3],AXIS[\"x (X)\",east,LENGTHUNIT[\"metre\",1]],AXIS[\"y (Y)\",north,LENGTHUNIT[\"metre\",1]],AXIS[\"z (Z)\",up,LENGTHUNIT[\"metre\",1]]]";
			return true;
		}
		SetStatus(false, "模型元数据缺少坐标参照系标识，且无显式WKT来源");
		return false;
	}

	bool CRSRegistry::ResolveVerticalCRS(const std::string& verticalValue, std::string& name, CRSWKT& wkt) {
		std::string value = Trim(verticalValue);
		if (value.empty()) {
			return false;
		}
		int epsgCode = 0;
		if (ParseEPSGCode(value, epsgCode) && FindVerticalCRS(epsgCode, name, wkt)) {
			return true;
		}
		if (MatchEntryName(builtin_crs::VerticalCRS, builtin_crs::VerticalCRSCount, value, epsgCode)
			|| MatchAlias(value, epsgCode)) {
			return FindVerticalCRS(epsgCode, name, wkt);
		}
		return false;
	}

	bool CRSRegistry::AllocateLocalSrsId(int& srsId) {
		int maxId = LocalSrsIdBase - 1;
		if (!QueryInt(container_.Connection(), "SELECT COALESCE(MAX(srs_id), 999999) FROM gpkg_spatial_ref_sys WHERE srs_id >= 1000000;", maxId)) {
			SetStatus(false, "查询自定义srs_id失败：" + container_.Connection().Error());
			return false;
		}
		srsId = maxId + 1;
		return true;
	}

	bool CRSRegistry::WriteCRSRow(const ResolvedCRS& resolved, const CRSWKT& effectiveWKT, const std::string& srsName, bool isCompound) {
		SQLiteConnection& connection = container_.Connection();
		int existing = 0;
		if (!QueryInt(connection, "SELECT COUNT(*) FROM gpkg_spatial_ref_sys WHERE srs_id = " + std::to_string(resolved.srsId) + ";", existing)) {
			SetStatus(false, "查询坐标参照系行失败：" + connection.Error());
			return false;
		}
		if (existing == 0) {
			SQLiteStatement statement;
			if (!connection.Prepare("INSERT INTO gpkg_spatial_ref_sys (srs_name, srs_id, organization, organization_coordsys_id, definition, description, definition_12_063) VALUES (?, ?, ?, ?, ?, ?, ?);", statement)) {
				SetStatus(false, "预编译坐标参照系插入语句失败：" + connection.Error());
				return false;
			}
			bool bound = statement.BindText(1, srsName)
				&& statement.BindInt(2, resolved.srsId)
				&& statement.BindText(3, resolved.organization)
				&& statement.BindInt(4, resolved.organizationCoordsysId)
				&& statement.BindText(5, effectiveWKT.wkt1)
				&& statement.BindNull(6)
				&& statement.BindText(7, effectiveWKT.wkt2);
			if (!bound || statement.Step() != StepResult::Done) {
				SetStatus(false, "写入坐标参照系失败：" + statement.Error());
				return false;
			}
			return true;
		}
		if (isCompound) {
			SQLiteStatement statement;
			if (!connection.Prepare("UPDATE gpkg_spatial_ref_sys SET srs_name = ?, definition = ?, definition_12_063 = ? WHERE srs_id = ?;", statement)) {
				SetStatus(false, "预编译坐标参照系更新语句失败：" + connection.Error());
				return false;
			}
			bool bound = statement.BindText(1, srsName)
				&& statement.BindText(2, effectiveWKT.wkt1)
				&& statement.BindText(3, effectiveWKT.wkt2)
				&& statement.BindInt(4, resolved.srsId);
			if (!bound || statement.Step() != StepResult::Done) {
				SetStatus(false, "更新复合坐标参照系失败：" + statement.Error());
				return false;
			}
		}
		return true;
	}

	bool CRSRegistry::CheckSourceConflict(int srsId, const geo3dml::ModelMetadata& metadata, bool& exists) {
		exists = false;
		SQLiteStatement statement;
		if (!container_.Connection().Prepare("SELECT geo3dml_crs_id, geo3dml_crs_param, vertical_category, vertical_value FROM g3d_crs_source WHERE srs_id = ?;", statement)) {
			SetStatus(false, "预编译g3d_crs_source查询语句失败：" + container_.Connection().Error());
			return false;
		}
		if (!statement.BindInt(1, srsId)) {
			SetStatus(false, "绑定g3d_crs_source查询参数失败：" + statement.Error());
			return false;
		}
		StepResult step = statement.Step();
		while (step == StepResult::Row) {
			std::string crsId = ColumnTextOrEmpty(statement, 0);
			std::string crsParam = ColumnTextOrEmpty(statement, 1);
			std::string verticalCategory = ColumnTextOrEmpty(statement, 2);
			std::string verticalValue = ColumnTextOrEmpty(statement, 3);
			if (crsId == metadata.GetCoordRefSysID() && crsParam == metadata.GetCoordRefSysParam()
				&& verticalCategory == metadata.GetVerticalRefSysCategory() && verticalValue == metadata.GetVerticalRefSysValue()) {
				exists = true;
				return true;
			}
			if (crsId != metadata.GetCoordRefSysID() || crsParam != metadata.GetCoordRefSysParam()) {
				SetStatus(false, "同一srs_id（" + std::to_string(srsId) + "）的水平CRS原始字符串冲突，以首次写入为准");
				return false;
			}
			step = statement.Step();
		}
		if (step != StepResult::Done) {
			SetStatus(false, "查询g3d_crs_source失败：" + statement.Error());
			return false;
		}
		return true;
	}

	bool CRSRegistry::RegisterModelCRS(const geo3dml::ModelMetadata& metadata, int& srsId) {
		SetStatus(true);
		if (!EnsureSchema()) {
			return false;
		}
		if (Trim(metadata.GetCoordRefSysID()).empty() && Trim(metadata.GetCoordRefSysParam()).empty()) {
			srsId = -1;
			bool sourceExists = false;
			if (!CheckSourceConflict(srsId, metadata, sourceExists)) {
				return false;
			}
			if (!sourceExists) {
				SQLiteStatement statement;
				if (!container_.Connection().Prepare("INSERT INTO g3d_crs_source (srs_id, geo3dml_crs_id, geo3dml_crs_param, vertical_category, vertical_value) VALUES (?, ?, ?, ?, ?);", statement)) {
					SetStatus(false, "预编译g3d_crs_source插入语句失败：" + container_.Connection().Error());
					return false;
				}
				bool bound = statement.BindInt(1, srsId)
					&& BindTextOrNull(statement, 2, metadata.GetCoordRefSysID())
					&& BindTextOrNull(statement, 3, metadata.GetCoordRefSysParam())
					&& BindTextOrNull(statement, 4, metadata.GetVerticalRefSysCategory())
					&& BindTextOrNull(statement, 5, metadata.GetVerticalRefSysValue());
				if (!bound || statement.Step() != StepResult::Done) {
					SetStatus(false, "写入g3d_crs_source失败：" + statement.Error());
					return false;
				}
			}
			return true;
		}
		ResolvedCRS resolved;
		if (!ResolveHorizontalCRS(metadata.GetCoordRefSysID(), metadata.GetCoordRefSysParam(), resolved)) {
			return false;
		}
		CRSWKT effectiveWKT = resolved.wkt;
		std::string srsName = resolved.name;
		std::string verticalName;
		CRSWKT verticalWKT;
		bool isCompound = ResolveVerticalCRS(metadata.GetVerticalRefSysValue(), verticalName, verticalWKT);
		if (isCompound) {
			std::string compoundName = EscapeWKTString(resolved.name + " + " + verticalName);
			effectiveWKT.wkt1 = "COMPD_CS[\"" + compoundName + "\"," + resolved.wkt.wkt1 + "," + verticalWKT.wkt1 + "]";
			effectiveWKT.wkt2 = "COMPOUNDCRS[\"" + compoundName + "\"," + resolved.wkt.wkt2 + "," + verticalWKT.wkt2 + "]";
			srsName = resolved.name + " + " + verticalName;
		}
		bool sourceExists = false;
		if (!CheckSourceConflict(resolved.srsId, metadata, sourceExists)) {
			return false;
		}
		if (!sourceExists) {
			if (!WriteCRSRow(resolved, effectiveWKT, srsName, isCompound)) {
				return false;
			}
			SQLiteStatement statement;
			if (!container_.Connection().Prepare("INSERT INTO g3d_crs_source (srs_id, geo3dml_crs_id, geo3dml_crs_param, vertical_category, vertical_value) VALUES (?, ?, ?, ?, ?);", statement)) {
				SetStatus(false, "预编译g3d_crs_source插入语句失败：" + container_.Connection().Error());
				return false;
			}
			bool bound = statement.BindInt(1, resolved.srsId)
				&& BindTextOrNull(statement, 2, metadata.GetCoordRefSysID())
				&& BindTextOrNull(statement, 3, metadata.GetCoordRefSysParam())
				&& BindTextOrNull(statement, 4, metadata.GetVerticalRefSysCategory())
				&& BindTextOrNull(statement, 5, metadata.GetVerticalRefSysValue());
			if (!bound || statement.Step() != StepResult::Done) {
				SetStatus(false, "写入g3d_crs_source失败：" + statement.Error());
				return false;
			}
		}
		srsId = resolved.srsId;
		return true;
	}

	bool CRSRegistry::IsOK() const {
		return isOK_;
	}

	std::string CRSRegistry::Error() const {
		return errorMessage_;
	}

	void CRSRegistry::SetStatus(bool isOK, const std::string& message) {
		isOK_ = isOK;
		errorMessage_ = message;
	}
}
