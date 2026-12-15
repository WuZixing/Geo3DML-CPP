#include <gtest/gtest.h>
#include <g3dxml/XMLLayerWriter.h>
#include <geo3dml/ImageDataURI.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Layer.h>
#include <geo3dml/FeatureTypeStyle.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/PBRMaterial.h>
#include <geo3dml/Texture.h>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {
	geo3dml::Layer* BuildLayerWithMaterial(const geo3dml::PBRMaterial& material) {
		geo3dml::DefaultObjectFactory factory;
		geo3dml::Layer* layer = factory.NewLayer();
		layer->SetName("texture-layer");
		geo3dml::FeatureTypeStyle* style = factory.NewFeatureTypeStyle();
		style->SetName("texture-style");
		geo3dml::StyleRule* rule = new geo3dml::StyleRule();
		geo3dml::SurfaceSymbolizer* symbolizer = factory.NewSurfaceSymbolizer();
		symbolizer->SetFrontMaterial(material);
		rule->SetSymbolizer(symbolizer);
		style->AddRule(rule);
		layer->AddStyle(style);
		return layer;
	}

	std::filesystem::path MakeTempImage(const std::string& name, const std::string& bytes) {
		std::filesystem::path dir = std::filesystem::temp_directory_path() / "g3dxml-layer-writer-test";
		std::filesystem::create_directories(dir);
		std::filesystem::path file = dir / name;
		std::ofstream out(file, std::ios::binary | std::ios::trunc);
		out << bytes;
		out.close();
		return file;
	}
}

TEST(XMLLayerWriterTest, LocalImageEmbeddedAsDataURI) {
	std::filesystem::path image = MakeTempImage("base.png", "\x89PNG\r\n\x1a\nbase-image-bytes");
	geo3dml::PBRMaterial material;
	geo3dml::Texture baseTexture;
	baseTexture.SetImageURI(image.string());
	baseTexture.SetImageMime("image/png");
	material.SetBaseTexture(baseTexture);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	std::string xml = output.str();
	EXPECT_NE(xml.find("<BaseTexture>"), std::string::npos);
	EXPECT_NE(xml.find("data:image/png;base64,"), std::string::npos);
	EXPECT_EQ(xml.find(image.string()), std::string::npos);
	delete layer;
	std::filesystem::remove(image);
}

TEST(XMLLayerWriterTest, Schema10LocalImageEmbeddedAsDataURI) {
	std::filesystem::path image = MakeTempImage("base10.png", "\x89PNG\r\n\x1a\nbase10-image-bytes");
	geo3dml::PBRMaterial material;
	geo3dml::Texture baseTexture;
	baseTexture.SetImageURI(image.string());
	baseTexture.SetImageMime("image/png");
	material.SetBaseTexture(baseTexture);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_1_0)) << writer.Error();
	std::string xml = output.str();
	EXPECT_NE(xml.find("<ImageURI>data:image/png;base64,"), std::string::npos);
	EXPECT_EQ(xml.find(image.string()), std::string::npos);
	delete layer;
	std::filesystem::remove(image);
}

TEST(XMLLayerWriterTest, RemoteURLKeptVerbatim) {
	geo3dml::PBRMaterial material;
	geo3dml::Texture texture;
	texture.SetImageURI("https://example.com/textures/rock.png");
	material.SetBaseTexture(texture);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	EXPECT_NE(output.str().find("https://example.com/textures/rock.png"), std::string::npos);
	delete layer;
}

TEST(XMLLayerWriterTest, DataURIPassedThrough) {
	std::string dataURI = geo3dml::ImageDataURI::Build("image/png", "abc");
	geo3dml::PBRMaterial material;
	geo3dml::Texture texture;
	texture.SetImageURI(dataURI);
	material.SetBaseTexture(texture);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	EXPECT_NE(output.str().find(dataURI), std::string::npos);
	delete layer;
}

TEST(XMLLayerWriterTest, MissingLocalImageFails) {
	geo3dml::PBRMaterial material;
	geo3dml::Texture texture;
	texture.SetImageURI((std::filesystem::temp_directory_path() / "g3dxml-no-such-texture.png").string());
	material.SetBaseTexture(texture);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	EXPECT_FALSE(writer.Write(layer, output, g3dxml::Schema_2_0));
	EXPECT_FALSE(writer.Error().empty());
	delete layer;
}

TEST(XMLLayerWriterTest, ValidNormalAndOcclusionTexturesAreWritten) {
	geo3dml::PBRMaterial material;
	geo3dml::Texture normalTexture;
	normalTexture.SetImageURI("https://example.com/normal.png");
	material.SetNormalTexture(normalTexture);
	geo3dml::Texture occlusionTexture;
	occlusionTexture.SetImageURI("https://example.com/occlusion.png");
	material.SetOcclusionTexture(occlusionTexture);

	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	std::string xml = output.str();
	EXPECT_NE(xml.find("<NormalTexture>"), std::string::npos);
	EXPECT_NE(xml.find("https://example.com/normal.png"), std::string::npos);
	EXPECT_NE(xml.find("<OcclusionTexture>"), std::string::npos);
	EXPECT_NE(xml.find("https://example.com/occlusion.png"), std::string::npos);
	delete layer;
}

TEST(XMLLayerWriterTest, InvalidTexturesAreNotWritten) {
	geo3dml::PBRMaterial material;
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	std::string xml = output.str();
	EXPECT_EQ(xml.find("<NormalTexture>"), std::string::npos);
	EXPECT_EQ(xml.find("<OcclusionTexture>"), std::string::npos);
	delete layer;
}
