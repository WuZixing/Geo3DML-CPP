#include <gtest/gtest.h>
#include <g3dxml/XMLReader.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Project.h>
#include <geo3dml/Model.h>
#include "../TestEnv.h"

TEST(XMLReaderTest, MissingFileFailsWithError) {
	g3dxml::XMLReader reader;
	std::filesystem::path file = g3dtest::TempOutputDir() / "reader-no-such-file.xml";
	geo3dml::Object* object = reader.LoadXMLFile(file.string());
	EXPECT_EQ(object, nullptr);
	EXPECT_FALSE(reader.IsOK());
	EXPECT_FALSE(reader.Error().empty());
}

TEST(XMLReaderTest, EmptyFileFailsWithoutHanging) {
	std::string file = g3dtest::WriteTempFile("reader-empty.xml", "");
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile(file);
	EXPECT_EQ(object, nullptr);
	EXPECT_FALSE(reader.IsOK());
	EXPECT_FALSE(reader.Error().empty());
}

TEST(XMLReaderTest, BlankFileFailsWithoutHanging) {
	std::string file = g3dtest::WriteTempFile("reader-blank.xml", "\n\n");
	g3dxml::XMLReader reader;
	geo3dml::Object* object = reader.LoadXMLFile(file);
	EXPECT_EQ(object, nullptr);
	EXPECT_FALSE(reader.IsOK());
}

TEST(XMLReaderTest, LoadExampleProject) {
	g3dxml::XMLReader reader;
	std::filesystem::path file = g3dtest::Example1Dir() / "project.xml";
	geo3dml::Object* object = reader.LoadXMLFile(file.string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(object);
	ASSERT_NE(project, nullptr);
	EXPECT_EQ(project->GetName(), "示例项目");
	ASSERT_EQ(project->GetModelCount(), 4);
	EXPECT_EQ(project->GetMapCount(), 3);
	EXPECT_EQ(project->GetModelAt(0)->GetName(), "钻孔_ZK0");
	EXPECT_EQ(project->GetModelAt(0)->GetType(), geo3dml::Model::Drill);
	EXPECT_EQ(project->GetModelAt(1)->GetName(), "剖面_m1");
	EXPECT_EQ(project->GetModelAt(1)->GetType(), geo3dml::Model::Section);
	delete object;
}

TEST(XMLReaderTest, LoadExampleModels) {
	const char* modelFiles[] = { "model_drill.xml", "model_section.xml", "model_Volume_1.xml", "model_Volume_2.xml" };
	for (const char* modelFile : modelFiles) {
		g3dxml::XMLReader reader;
		std::filesystem::path file = g3dtest::Example1Dir() / modelFile;
		geo3dml::Object* object = reader.LoadXMLFile(file.string());
		ASSERT_TRUE(reader.IsOK()) << modelFile << ": " << reader.Error();
		ASSERT_NE(object, nullptr) << modelFile;
		geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object);
		ASSERT_NE(model, nullptr) << modelFile;
		EXPECT_GT(model->GetFeatureClassCount(), 0) << modelFile;
		EXPECT_GT(model->GetFeatureClassAt(0)->GetFeatureCount(), 0) << modelFile;
		delete object;
	}
}

TEST(XMLReaderTest, RepeatedLoadsWithSameReader) {
	g3dxml::XMLReader reader;
	std::filesystem::path file = g3dtest::Example1Dir() / "model_drill.xml";
	for (int i = 0; i < 3; ++i) {
		geo3dml::Object* object = reader.LoadXMLFile(file.string());
		ASSERT_TRUE(reader.IsOK()) << "load round " << i << ": " << reader.Error();
		ASSERT_NE(object, nullptr) << "load round " << i;
		delete object;
	}
}

TEST(XMLReaderTest, LoadWithExplicitFactory) {
	geo3dml::DefaultObjectFactory factory;
	g3dxml::XMLReader reader(&factory);
	std::filesystem::path file = g3dtest::Example1Dir() / "model_drill.xml";
	geo3dml::Object* object = reader.LoadXMLFile(file.string());
	ASSERT_TRUE(reader.IsOK()) << reader.Error();
	ASSERT_NE(object, nullptr);
	delete object;
}