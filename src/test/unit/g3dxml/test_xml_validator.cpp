// UTF-8编码
#include <g3dxml/XMLValidator.h>
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

	namespace fs = std::filesystem;

	std::string WriteFixture(const std::string& name, const std::string& content) {
		fs::path p = fs::path(testing::TempDir()) / name;
		std::ofstream out(p, std::ios::binary | std::ios::trunc);
		out << content;
		out.close();
		return p.string();
	}

	bool HasCode(const std::vector<g3dxml::ValidationIssue>& issues, const std::string& code) {
		for (const auto& issue : issues) {
			if (issue.code == code) {
				return true;
			}
		}
		return false;
	}

	int CountSeverity(const std::vector<g3dxml::ValidationIssue>& issues, g3dxml::IssueSeverity severity) {
		int n = 0;
		for (const auto& issue : issues) {
			if (issue.severity == severity) {
				++n;
			}
		}
		return n;
	}

	const char* kModel20 =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n"
		"  <Name>test model</Name>\n"
		"  <Type>3DModel</Type>\n"
		"</Geo3DModel>\n";

	const char* kModel10 =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns=\"http://www.cgs.gov.cn/geo3dml\">\n"
		"  <Name>test model</Name>\n"
		"  <Type>3DModel</Type>\n"
		"</Geo3DModel>\n";

	const char* kModel2x =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x\" ID=\"m1\">\n"
		"  <Name>test model</Name>\n"
		"  <Type>3DModel</Type>\n"
		"</Geo3DModel>\n";

	const char* kMixedProject =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject xmlns=\"http://www.cgs.gov.cn/geo3dml\">\n"
		"  <Name>mixed</Name>\n"
		"  <Models>\n"
		"    <Model>\n"
		"      <Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n"
		"        <Name>m</Name>\n"
		"        <Type>3DModel</Type>\n"
		"      </Geo3DModel>\n"
		"    </Model>\n"
		"  </Models>\n"
		"</Geo3DProject>\n";

	const char* kHttpsModel =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns=\"https://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n"
		"  <Name>test model</Name>\n"
		"  <Type>3DModel</Type>\n"
		"</Geo3DModel>\n";

}

TEST(XMLValidator, NamespaceVersionMapping) {
	EXPECT_EQ(g3dxml::SchemaVersionFromNamespace("http://www.cgs.gov.cn/geo3dml"), g3dxml::Schema_1_0);
	EXPECT_EQ(g3dxml::SchemaVersionFromNamespace("https://www.cgs.gov.cn/geo3dml"), g3dxml::Schema_1_0);
	EXPECT_EQ(g3dxml::SchemaVersionFromNamespace("http://www.iheg.cgs.gov.cn/Standard/geo3dml"), g3dxml::Schema_2_0);
	EXPECT_EQ(g3dxml::SchemaVersionFromNamespace("https://www.iheg.cgs.gov.cn/Standard/geo3dml"), g3dxml::Schema_2_0);
	EXPECT_EQ(g3dxml::SchemaVersionFromNamespace("http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x"), g3dxml::Schema_2_x);
	EXPECT_EQ(g3dxml::SchemaVersionFromNamespace("http://example.com/geo3dml"), g3dxml::Schema_Unknown);
	EXPECT_TRUE(g3dxml::IsGeo3DMLNamespace("https://www.iheg.cgs.gov.cn/Standard/geo3dml"));
	EXPECT_FALSE(g3dxml::IsGeo3DMLNamespace("http://www.opengis.net/gml/3.2"));
}

TEST(XMLValidator, ValidModel20) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_model20.xml", kModel20);
	EXPECT_TRUE(validator.Validate(file));
	EXPECT_TRUE(validator.IsOK());
	EXPECT_EQ(validator.RootVersion(), g3dxml::Schema_2_0);
	EXPECT_EQ(validator.RootElement(), "Geo3DModel");
	EXPECT_TRUE(validator.Issues().empty());
}

TEST(XMLValidator, ValidModel10) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_model10.xml", kModel10);
	EXPECT_TRUE(validator.Validate(file));
	EXPECT_EQ(validator.RootVersion(), g3dxml::Schema_1_0);
	EXPECT_TRUE(validator.Issues().empty());
}

TEST(XMLValidator, ValidModel2x) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_model2x.xml", kModel2x);
	EXPECT_TRUE(validator.Validate(file));
	EXPECT_EQ(validator.RootVersion(), g3dxml::Schema_2_x);
	EXPECT_TRUE(validator.Issues().empty());
}

TEST(XMLValidator, Example1ProjectExpandsIncludes) {
	g3dxml::XMLValidator validator;
	std::string file = std::string(TEST_DATA_DIR) + "/example-1/project.xml";
	validator.Validate(file);
	EXPECT_EQ(validator.RootVersion(), g3dxml::Schema_2_0);
	EXPECT_EQ(validator.RootElement(), "Geo3DProject");
	EXPECT_TRUE(HasCode(validator.Issues(), "SCHEMA"));
	bool attributedToComponent = false;
	for (const auto& issue : validator.Issues()) {
		if (issue.code == "SCHEMA" && issue.file != file) {
			attributedToComponent = true;
		}
	}
	EXPECT_TRUE(attributedToComponent);
}

TEST(XMLValidator, XIncludeExpansionAndAttribution) {
	WriteFixture("validator_inc_model.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n"
		"  <Type>3DModel</Type>\n"
		"</Geo3DModel>\n");
	std::string project = WriteFixture("validator_inc_project.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" xmlns:xi=\"http://www.w3.org/2001/XInclude\">\n"
		"  <Name>p</Name>\n"
		"  <Models>\n"
		"    <Model>\n"
		"      <xi:include href=\"validator_inc_model.xml\"/>\n"
		"    </Model>\n"
		"  </Models>\n"
		"</Geo3DProject>\n");
	g3dxml::XMLValidator validator;
	EXPECT_FALSE(validator.Validate(project));
	EXPECT_TRUE(HasCode(validator.Issues(), "SCHEMA"));
	bool attributed = false;
	for (const auto& issue : validator.Issues()) {
		if (issue.code == "SCHEMA" && issue.file.find("validator_inc_model.xml") != std::string::npos) {
			attributed = true;
		}
	}
	EXPECT_TRUE(attributed);
}

TEST(XMLValidator, NonAsciiHrefInclude) {
	const std::string modelContent =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n"
		"  <Type>3DModel</Type>\n"
		"</Geo3DModel>\n";
	fs::path modelPath = fs::path(testing::TempDir()) / fs::u8path("validator_中文模型.xml");
	{
		std::ofstream out(modelPath, std::ios::binary | std::ios::trunc);
		out << modelContent;
	}
	const std::string rawHrefProject = WriteFixture("validator_raw_href_project.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" xmlns:xi=\"http://www.w3.org/2001/XInclude\">\n"
		"  <Name>p</Name>\n"
		"  <Models>\n"
		"    <Model>\n"
		"      <xi:include href=\"validator_中文模型.xml\"/>\n"
		"    </Model>\n"
		"  </Models>\n"
		"</Geo3DProject>\n");
	const std::string encodedHrefProject = WriteFixture("validator_encoded_href_project.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" xmlns:xi=\"http://www.w3.org/2001/XInclude\">\n"
		"  <Name>p</Name>\n"
		"  <Models>\n"
		"    <Model>\n"
		"      <xi:include href=\"validator_%E4%B8%AD%E6%96%87%E6%A8%A1%E5%9E%8B.xml\"/>\n"
		"    </Model>\n"
		"  </Models>\n"
		"</Geo3DProject>\n");
	const std::string projects[] = { rawHrefProject, encodedHrefProject };
	for (const auto& project : projects) {
		g3dxml::XMLValidator validator;
		EXPECT_FALSE(validator.Validate(project)) << project;
		EXPECT_FALSE(HasCode(validator.Issues(), "INCLUDE")) << project;
		EXPECT_TRUE(HasCode(validator.Issues(), "SCHEMA")) << project;
		bool attributed = false;
		for (const auto& issue : validator.Issues()) {
			if (issue.code == "SCHEMA" && issue.file.find("validator_中文模型.xml") != std::string::npos) {
				attributed = true;
			}
		}
		EXPECT_TRUE(attributed) << project;
	}
}

TEST(XMLValidator, MissingNonAsciiHrefInclude) {
	std::string project = WriteFixture("validator_missing_chinese_href.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" xmlns:xi=\"http://www.w3.org/2001/XInclude\">\n"
		"  <Name>p</Name>\n"
		"  <Models>\n"
		"    <Model>\n"
		"      <xi:include href=\"validator_不存在的文件.xml\"/>\n"
		"    </Model>\n"
		"  </Models>\n"
		"</Geo3DProject>\n");
	g3dxml::XMLValidator validator;
	EXPECT_FALSE(validator.Validate(project));
	EXPECT_TRUE(HasCode(validator.Issues(), "INCLUDE"));
}

TEST(XMLValidator, Example1CleanComponents) {
	const char* components[] = { "model_drill.xml", "map_drill.xml" };
	for (const char* name : components) {
		g3dxml::XMLValidator validator;
		std::string file = std::string(TEST_DATA_DIR) + "/example-1/" + name;
		bool ok = validator.Validate(file);
		for (const auto& issue : validator.Issues()) {
			ADD_FAILURE() << name << ": " << issue.code << " @" << issue.line << " " << issue.message;
		}
		EXPECT_TRUE(ok) << name;
	}
}

TEST(XMLValidator, Example1KnownDataFindings) {
	const char* components[] = {
		"model_section.xml", "model_Volume_1.xml", "model_Volume_2.xml", "map_section.xml", "map_stratum.xml"
	};
	for (const char* name : components) {
		g3dxml::XMLValidator validator;
		std::string file = std::string(TEST_DATA_DIR) + "/example-1/" + name;
		validator.Validate(file);
		EXPECT_FALSE(validator.IsOK()) << name;
		EXPECT_TRUE(HasCode(validator.Issues(), "SCHEMA")) << name;
		bool hasPosition = false;
		for (const auto& issue : validator.Issues()) {
			if (issue.code == "SCHEMA" && issue.line > 0) {
				hasPosition = true;
			}
		}
		EXPECT_TRUE(hasPosition) << name;
	}
}

TEST(XMLValidator, MalformedXml) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_malformed.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n<Name>unclosed\n");
	EXPECT_FALSE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "PARSE"));
	EXPECT_FALSE(validator.Error().empty());
	EXPECT_GT(validator.Issues().front().line, 0);
}

TEST(XMLValidator, MissingRequiredElement) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_missing_name.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n  <Type>3DModel</Type>\n</Geo3DModel>\n");
	EXPECT_FALSE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "SCHEMA"));
}

TEST(XMLValidator, ProjectMetadataOmitsProjectInfo) {
	const std::string gmdRequired =
		"    <gmd:contact/>\n"
		"    <gmd:dateStamp><gco:Date>2026-01-01</gco:Date></gmd:dateStamp>\n"
		"    <gmd:identificationInfo>\n"
		"      <gmd:MD_DataIdentification>\n"
		"        <gmd:citation>\n"
		"          <gmd:CI_Citation>\n"
		"            <gmd:title><gco:CharacterString>t</gco:CharacterString></gmd:title>\n"
		"            <gmd:date>\n"
		"              <gmd:CI_Date>\n"
		"                <gmd:date><gco:Date>2026-01-01</gco:Date></gmd:date>\n"
		"                <gmd:dateType>\n"
		"                  <gmd:CI_DateTypeCode codeList=\"http://www.isotc211.org/2005/resources/Codelist/gmxCodelists.xml#CI_DateTypeCode\" codeListValue=\"revision\">revision</gmd:CI_DateTypeCode>\n"
		"                </gmd:dateType>\n"
		"              </gmd:CI_Date>\n"
		"            </gmd:date>\n"
		"          </gmd:CI_Citation>\n"
		"        </gmd:citation>\n"
		"        <gmd:abstract><gco:CharacterString>a</gco:CharacterString></gmd:abstract>\n"
		"        <gmd:language><gco:CharacterString>eng</gco:CharacterString></gmd:language>\n"
		"      </gmd:MD_DataIdentification>\n"
		"    </gmd:identificationInfo>\n";
	const char* namespaces[] = {
		"http://www.iheg.cgs.gov.cn/Standard/geo3dml",
		"http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x"
	};
	const char* fixtureNames[] = {
		"validator_project_no_projectinfo_20.xml",
		"validator_project_no_projectinfo_2x.xml"
	};
	for (int i = 0; i < 2; ++i) {
		std::string project = std::string(
			"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
			"<Geo3DProject xmlns=\"") + namespaces[i] +
			"\" xmlns:gmd=\"http://www.isotc211.org/2005/gmd\""
			" xmlns:gco=\"http://www.isotc211.org/2005/gco\">\n"
			"  <Name>p</Name>\n"
			"  <Metadata>\n" + gmdRequired +
			"    <Description>d</Description>\n"
			"  </Metadata>\n"
			"</Geo3DProject>\n";
		std::string file = WriteFixture(fixtureNames[i], project);
		g3dxml::XMLValidator validator;
		EXPECT_TRUE(validator.Validate(file)) << namespaces[i];
		EXPECT_TRUE(validator.IsOK()) << namespaces[i];
		EXPECT_TRUE(validator.Issues().empty()) << namespaces[i];
	}
}

TEST(XMLValidator, InvalidEnumValue) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_bad_type.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n  <Name>m</Name>\n  <Type>NotAType</Type>\n</Geo3DModel>\n");
	EXPECT_FALSE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "SCHEMA"));
}

TEST(XMLValidator, MixedVersionsDefault) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_mixed.xml", kMixedProject);
	EXPECT_TRUE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_MIX"));
	EXPECT_EQ(CountSeverity(validator.Issues(), g3dxml::IssueSeverity::Warning), 1);
	EXPECT_EQ(CountSeverity(validator.Issues(), g3dxml::IssueSeverity::Error), 0);
}

TEST(XMLValidator, MixedVersionsStrict) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_mixed_strict.xml", kMixedProject);
	g3dxml::ValidationOptions options;
	options.strict = true;
	EXPECT_FALSE(validator.Validate(file, options));
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_MIX"));
	EXPECT_GT(CountSeverity(validator.Issues(), g3dxml::IssueSeverity::Error), 0);
}

TEST(XMLValidator, HttpsVariantDefault) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_https.xml", kHttpsModel);
	EXPECT_TRUE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_VARIANT"));
	EXPECT_EQ(CountSeverity(validator.Issues(), g3dxml::IssueSeverity::Error), 0);
}

TEST(XMLValidator, HttpsVariantStrict) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_https_strict.xml", kHttpsModel);
	g3dxml::ValidationOptions options;
	options.strict = true;
	EXPECT_FALSE(validator.Validate(file, options));
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_VARIANT"));
}

TEST(XMLValidator, UnknownNamespace) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_unknown_ns.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Geo3DModel xmlns=\"http://example.com/geo3dml\">\n  <Name>m</Name>\n</Geo3DModel>\n");
	EXPECT_TRUE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_UNKNOWN"));
	EXPECT_EQ(validator.RootVersion(), g3dxml::Schema_Unknown);
}

TEST(XMLValidator, NonGeo3DMLRoot) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_foreign_root.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Foo xmlns=\"http://example.com/foo\"/>\n");
	EXPECT_FALSE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "ROOT"));
}

TEST(XMLValidator, NonUtf8Encoding) {
	g3dxml::XMLValidator validator;
	std::string content =
		"<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>\n"
		"<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n"
		"  <Name>caf\xE9</Name>\n"
		"  <Type>3DModel</Type>\n"
		"</Geo3DModel>\n";
	std::string file = WriteFixture("validator_latin1.xml", content);
	EXPECT_FALSE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "ENCODING"));
}

TEST(XMLValidator, MissingInclude) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_missing_include.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" xmlns:xi=\"http://www.w3.org/2001/XInclude\">\n"
		"  <Name>p</Name>\n"
		"  <Models>\n"
		"    <Model>\n"
		"      <xi:include href=\"validator_no_such_file.xml\"/>\n"
		"    </Model>\n"
		"  </Models>\n"
		"</Geo3DProject>\n");
	EXPECT_FALSE(validator.Validate(file));
	EXPECT_TRUE(HasCode(validator.Issues(), "INCLUDE"));
}

TEST(XMLValidator, NonGlobalSegmentRoot) {
	g3dxml::XMLValidator validator;
	std::string file = WriteFixture("validator_non_global_segment.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<Geo3DProject xmlns=\"http://www.cgs.gov.cn/geo3dml\">\n"
		"  <Name>p</Name>\n"
		"  <Models>\n"
		"    <Model>\n"
		"      <Vertices xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\"/>\n"
		"    </Model>\n"
		"  </Models>\n"
		"</Geo3DProject>\n");
	validator.Validate(file);
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_SEGMENT"));
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_MIX"));
}

TEST(XMLValidator, SchemaOptionSkipsValidation) {
	std::string file = WriteFixture("validator_schema_option.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n  <Type>3DModel</Type>\n</Geo3DModel>\n");
	g3dxml::ValidationOptions withSchema;
	withSchema.schema = true;
	g3dxml::XMLValidator validator;
	EXPECT_FALSE(validator.Validate(file, withSchema));
	EXPECT_TRUE(HasCode(validator.Issues(), "SCHEMA"));

	g3dxml::ValidationOptions noSchema;
	noSchema.schema = false;
	EXPECT_TRUE(validator.Validate(file, noSchema));
	EXPECT_TRUE(validator.IsOK());
	EXPECT_FALSE(HasCode(validator.Issues(), "SCHEMA"));
	EXPECT_EQ(validator.RootVersion(), g3dxml::Schema_2_0);
}

TEST(XMLValidator, SchemaOptionKeepsNamespaceWarnings) {
	std::string file = WriteFixture("validator_schema_option_mixed.xml", kMixedProject);
	g3dxml::ValidationOptions noSchema;
	noSchema.schema = false;
	g3dxml::XMLValidator validator;
	EXPECT_TRUE(validator.Validate(file, noSchema));
	EXPECT_TRUE(HasCode(validator.Issues(), "NS_MIX"));
	EXPECT_FALSE(HasCode(validator.Issues(), "SCHEMA"));
	EXPECT_EQ(CountSeverity(validator.Issues(), g3dxml::IssueSeverity::Error), 0);
}

TEST(XMLValidator, SchemaOptionKeepsWellFormedness) {
	std::string file = WriteFixture("validator_schema_option_malformed.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Geo3DModel xmlns=\"http://www.iheg.cgs.gov.cn/Standard/geo3dml\" ID=\"m1\">\n<Name>unclosed\n");
	g3dxml::ValidationOptions noSchema;
	noSchema.schema = false;
	g3dxml::XMLValidator validator;
	EXPECT_FALSE(validator.Validate(file, noSchema));
	EXPECT_TRUE(HasCode(validator.Issues(), "PARSE"));
	EXPECT_FALSE(validator.Error().empty());
}
