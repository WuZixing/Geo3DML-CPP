#include <gtest/gtest.h>
#include <g3dxml/XMLReaderHelper.h>
#include "../TestEnv.h"

TEST(EncodingTest, DetectUTF8Declaration) {
	std::string file = g3dtest::WriteTempFile("encoding-utf8.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<root/>\n");
	EXPECT_EQ(g3dxml::XMLReaderHelper::DectectFileEncoding(file), "UTF-8");
}

TEST(EncodingTest, EmptyFileReturnsEmptyEncoding) {
	std::string file = g3dtest::WriteTempFile("encoding-empty.xml", "");
	EXPECT_EQ(g3dxml::XMLReaderHelper::DectectFileEncoding(file), "");
}

TEST(EncodingTest, BlankFileReturnsEmptyEncoding) {
	std::string file = g3dtest::WriteTempFile("encoding-blank.xml", "\n\n\n");
	EXPECT_EQ(g3dxml::XMLReaderHelper::DectectFileEncoding(file), "");
}

TEST(EncodingTest, MissingFileReturnsEmptyEncoding) {
	std::filesystem::path file = g3dtest::TempOutputDir() / "encoding-no-such-file.xml";
	EXPECT_EQ(g3dxml::XMLReaderHelper::DectectFileEncoding(file.string()), "");
}

TEST(EncodingTest, LeadingBlankLinesAreSkipped) {
	std::string file = g3dtest::WriteTempFile("encoding-leading-blank.xml",
		"\n\n<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<root/>\n");
	EXPECT_EQ(g3dxml::XMLReaderHelper::DectectFileEncoding(file), "UTF-8");
}

TEST(EncodingTest, IsUTF8) {
	EXPECT_TRUE(g3dxml::XMLReaderHelper::IsUTF8("UTF-8"));
	EXPECT_TRUE(g3dxml::XMLReaderHelper::IsUTF8("utf-8"));
	EXPECT_TRUE(g3dxml::XMLReaderHelper::IsUTF8("utf8"));
	EXPECT_FALSE(g3dxml::XMLReaderHelper::IsUTF8("GBK"));
	EXPECT_FALSE(g3dxml::XMLReaderHelper::IsUTF8(""));
}

TEST(EncodingTest, ErrorMessageContainsFilePath) {
	std::string message = g3dxml::XMLReaderHelper::FormatErrorMessageAboutEncoding("GBK", "some-file.xml");
	EXPECT_NE(message.find("some-file.xml"), std::string::npos);
	EXPECT_NE(message.find("GBK"), std::string::npos);
}