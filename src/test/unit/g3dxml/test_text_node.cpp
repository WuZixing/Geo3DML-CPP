#include <gtest/gtest.h>
#include <g3dxml/XMLReaderHelper.h>
#include <libxml/xmlreader.h>

namespace {
	xmlTextReaderPtr ReaderForXml(const std::string& xml) {
		return xmlReaderForDoc(reinterpret_cast<const xmlChar*>(xml.c_str()), nullptr, "UTF-8", 0);
	}

	bool MoveToElement(xmlTextReaderPtr reader, const std::string& name) {
		while (xmlTextReaderRead(reader) == 1) {
			if (xmlTextReaderNodeType(reader) == XML_READER_TYPE_ELEMENT
				&& name == reinterpret_cast<const char*>(xmlTextReaderConstLocalName(reader))) {
				return true;
			}
		}
		return false;
	}
}

TEST(TextNodeTest, EmptyElementDoesNotConsumeSiblings) {
	xmlTextReaderPtr reader = ReaderForXml("<root><Description/><Name>after</Name></root>");
	ASSERT_NE(reader, nullptr);
	ASSERT_TRUE(MoveToElement(reader, "Description"));
	std::string text = "untouched";
	EXPECT_TRUE(g3dxml::XMLReaderHelper::TextNode(reader, "Description", text));
	EXPECT_EQ(text, "");
	EXPECT_TRUE(MoveToElement(reader, "Name"));
	EXPECT_TRUE(g3dxml::XMLReaderHelper::TextNode(reader, "Name", text));
	EXPECT_EQ(text, "after");
	xmlFreeTextReader(reader);
}

TEST(TextNodeTest, CDataContent) {
	xmlTextReaderPtr reader = ReaderForXml("<root><Vertex><![CDATA[1 2 3]]></Vertex></root>");
	ASSERT_NE(reader, nullptr);
	ASSERT_TRUE(MoveToElement(reader, "Vertex"));
	std::string text;
	EXPECT_TRUE(g3dxml::XMLReaderHelper::TextNode(reader, "Vertex", text));
	EXPECT_EQ(text, "1 2 3");
	xmlFreeTextReader(reader);
}

TEST(TextNodeTest, EntityReferenceIsExpanded) {
	xmlTextReaderPtr reader = ReaderForXml("<root><Name>a&amp;b</Name></root>");
	ASSERT_NE(reader, nullptr);
	ASSERT_TRUE(MoveToElement(reader, "Name"));
	std::string text;
	EXPECT_TRUE(g3dxml::XMLReaderHelper::TextNode(reader, "Name", text));
	EXPECT_EQ(text, "a&b");
	xmlFreeTextReader(reader);
}

TEST(TextNodeTest, TextSegmentsAreAppended) {
	xmlTextReaderPtr reader = ReaderForXml("<root><Note>x<Em>y</Em>z</Note></root>");
	ASSERT_NE(reader, nullptr);
	ASSERT_TRUE(MoveToElement(reader, "Note"));
	std::string text;
	EXPECT_TRUE(g3dxml::XMLReaderHelper::TextNode(reader, "Note", text));
	EXPECT_EQ(text, "xyz");
	xmlFreeTextReader(reader);
}

TEST(TextNodeTest, NestedSameNameElement) {
	xmlTextReaderPtr reader = ReaderForXml("<root><a><a>inner</a>tail</a></root>");
	ASSERT_NE(reader, nullptr);
	ASSERT_TRUE(MoveToElement(reader, "a"));
	std::string text;
	EXPECT_TRUE(g3dxml::XMLReaderHelper::TextNode(reader, "a", text));
	EXPECT_EQ(text, "innertail");
	EXPECT_EQ(xmlTextReaderRead(reader), 1);
	EXPECT_EQ(xmlTextReaderNodeType(reader), XML_READER_TYPE_END_ELEMENT);
	EXPECT_STREQ(reinterpret_cast<const char*>(xmlTextReaderConstLocalName(reader)), "root");
	xmlFreeTextReader(reader);
}

TEST(TextNodeTest, PlainText) {
	xmlTextReaderPtr reader = ReaderForXml("<root><Name>简单文本</Name></root>");
	ASSERT_NE(reader, nullptr);
	ASSERT_TRUE(MoveToElement(reader, "Name"));
	std::string text;
	EXPECT_TRUE(g3dxml::XMLReaderHelper::TextNode(reader, "Name", text));
	EXPECT_EQ(text, "简单文本");
	xmlFreeTextReader(reader);
}