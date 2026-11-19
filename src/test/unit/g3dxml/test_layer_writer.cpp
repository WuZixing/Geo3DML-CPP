#include <gtest/gtest.h>
#include <g3dxml/XMLLayerWriter.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Layer.h>
#include <geo3dml/FeatureTypeStyle.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/PBRMaterial.h>
#include <geo3dml/Texture.h>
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
}

TEST(XMLLayerWriterTest, ValidNormalAndOcclusionTexturesAreWritten) {
	geo3dml::PBRMaterial material;
	geo3dml::Texture normalTexture;
	normalTexture.SetImageURI("normal.png");
	material.SetNormalTexture(normalTexture);
	geo3dml::Texture occlusionTexture;
	occlusionTexture.SetImageURI("occlusion.png");
	material.SetOcclusionTexture(occlusionTexture);

	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	std::string xml = output.str();
	EXPECT_NE(xml.find("<NormalTexture>"), std::string::npos);
	EXPECT_NE(xml.find("normal.png"), std::string::npos);
	EXPECT_NE(xml.find("<OcclusionTexture>"), std::string::npos);
	EXPECT_NE(xml.find("occlusion.png"), std::string::npos);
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

TEST(XMLLayerWriterTest, BaseTextureIsWritten) {
	geo3dml::PBRMaterial material;
	geo3dml::Texture baseTexture;
	baseTexture.SetImageURI("base.png");
	material.SetBaseTexture(baseTexture);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::ostringstream output;
	g3dxml::XMLLayerWriter writer;
	ASSERT_TRUE(writer.Write(layer, output, g3dxml::Schema_2_0)) << writer.Error();
	std::string xml = output.str();
	EXPECT_NE(xml.find("<BaseTexture>"), std::string::npos);
	EXPECT_NE(xml.find("base.png"), std::string::npos);
	delete layer;
}