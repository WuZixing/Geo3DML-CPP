#include <gtest/gtest.h>
#include <g3dxml/XMLLayerWriter.h>
#include <g3dxml/XMLMaterialReader.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Layer.h>
#include <geo3dml/FeatureTypeStyle.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/PBRMaterial.h>
#include <geo3dml/Texture.h>
#include <libxml/xmlreader.h>
#include <sstream>

namespace {
	constexpr double kColorTolerance = 0.5 / 255.0 + 1e-6;

	geo3dml::Layer* BuildLayerWithMaterial(const geo3dml::PBRMaterial& material) {
		geo3dml::DefaultObjectFactory factory;
		geo3dml::Layer* layer = factory.NewLayer();
		layer->SetName("material-layer");
		geo3dml::FeatureTypeStyle* style = factory.NewFeatureTypeStyle();
		style->SetName("material-style");
		geo3dml::StyleRule* rule = new geo3dml::StyleRule();
		geo3dml::SurfaceSymbolizer* symbolizer = factory.NewSurfaceSymbolizer();
		symbolizer->SetFrontMaterial(material);
		rule->SetSymbolizer(symbolizer);
		style->AddRule(rule);
		layer->AddStyle(style);
		return layer;
	}

	std::string WriteLayerXml(geo3dml::Layer* layer, g3dxml::SchemaVersion v) {
		std::ostringstream output;
		g3dxml::XMLLayerWriter writer;
		EXPECT_TRUE(writer.Write(layer, output, v)) << writer.Error();
		return output.str();
	}

	bool ReadMaterialFromLayerXml(const std::string& layerXml, const std::string& materialTag, geo3dml::PBRMaterial& material) {
		std::string doc = "<root xmlns:gml=\"http://www.opengis.net/gml/3.2\" xmlns:se=\"http://www.opengis.net/se\""
			" xmlns:ogc=\"http://www.opengis.net/ogc\" xmlns:xlink=\"http://www.w3.org/1999/xlink\">"
			+ layerXml + "</root>";
		xmlTextReaderPtr reader = xmlReaderForDoc(reinterpret_cast<const xmlChar*>(doc.c_str()), nullptr, "UTF-8", 0);
		if (reader == nullptr) {
			return false;
		}
		bool found = false;
		while (xmlTextReaderRead(reader) == 1) {
			if (xmlTextReaderNodeType(reader) == XML_READER_TYPE_ELEMENT
				&& materialTag == reinterpret_cast<const char*>(xmlTextReaderConstLocalName(reader))) {
				found = true;
				break;
			}
		}
		if (!found) {
			xmlFreeTextReader(reader);
			return false;
		}
		g3dxml::XMLMaterialReader materialReader;
		bool ok = materialReader.ReadMaterial(reader, materialTag, material) && materialReader.IsOK();
		xmlFreeTextReader(reader);
		return ok;
	}
}

TEST(MaterialRoundTripTest, V10Transparency) {
	geo3dml::PBRMaterial material;
	material.SetBaseColor(geo3dml::Color(0.2, 0.4, 0.6, 0.25));
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::string xml = WriteLayerXml(layer, g3dxml::Schema_1_0);
	delete layer;
	geo3dml::PBRMaterial reloaded;
	ASSERT_TRUE(ReadMaterialFromLayerXml(xml, "Material", reloaded));
	EXPECT_NEAR(reloaded.GetBaseColor().R(), 0.2, kColorTolerance);
	EXPECT_NEAR(reloaded.GetBaseColor().G(), 0.4, kColorTolerance);
	EXPECT_NEAR(reloaded.GetBaseColor().B(), 0.6, kColorTolerance);
	EXPECT_NEAR(reloaded.GetBaseColor().A(), 0.25, kColorTolerance);
}

TEST(MaterialRoundTripTest, GBSymbolFillColor) {
	geo3dml::GBSymbol symbol;
	symbol.SetCode("GB123");
	symbol.SetStrokeColor(geo3dml::Color(0.1, 0.2, 0.3));
	symbol.SetFillColor(geo3dml::Color(0.7, 0.8, 0.9));
	geo3dml::Texture texture;
	texture.SetGBSymbol(symbol);
	geo3dml::PBRMaterial material;
	material.SetBaseTexture(texture);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::string xml = WriteLayerXml(layer, g3dxml::Schema_2_0);
	delete layer;
	geo3dml::PBRMaterial reloaded;
	ASSERT_TRUE(ReadMaterialFromLayerXml(xml, "PBRMaterial", reloaded));
	ASSERT_TRUE(reloaded.GetBaseTexture().IsValid());
	const geo3dml::GBSymbol& reloadedSymbol = reloaded.GetBaseTexture().GetGBSymbol();
	EXPECT_EQ(reloadedSymbol.GetCode(), "GB123");
	EXPECT_NEAR(reloadedSymbol.GetStrokeColor().R(), 0.1, kColorTolerance);
	EXPECT_NEAR(reloadedSymbol.GetStrokeColor().G(), 0.2, kColorTolerance);
	EXPECT_NEAR(reloadedSymbol.GetStrokeColor().B(), 0.3, kColorTolerance);
	EXPECT_NEAR(reloadedSymbol.GetFillColor().R(), 0.7, kColorTolerance);
	EXPECT_NEAR(reloadedSymbol.GetFillColor().G(), 0.8, kColorTolerance);
	EXPECT_NEAR(reloadedSymbol.GetFillColor().B(), 0.9, kColorTolerance);
}

TEST(MaterialRoundTripTest, PBRBaseColorAndScalars) {
	geo3dml::PBRMaterial material;
	material.SetBaseColor(geo3dml::Color(0.3, 0.5, 0.7, 0.5));
	material.SetMetallic(0.25);
	material.SetRoughness(0.75);
	geo3dml::Layer* layer = BuildLayerWithMaterial(material);
	std::string xml = WriteLayerXml(layer, g3dxml::Schema_2_0);
	delete layer;
	geo3dml::PBRMaterial reloaded;
	ASSERT_TRUE(ReadMaterialFromLayerXml(xml, "PBRMaterial", reloaded));
	EXPECT_NEAR(reloaded.GetBaseColor().R(), 0.3, kColorTolerance);
	EXPECT_NEAR(reloaded.GetBaseColor().G(), 0.5, kColorTolerance);
	EXPECT_NEAR(reloaded.GetBaseColor().B(), 0.7, kColorTolerance);
	EXPECT_NEAR(reloaded.GetBaseColor().A(), 0.5, kColorTolerance);
	EXPECT_NEAR(reloaded.GetMetallic(), 0.25, 1e-6);
	EXPECT_NEAR(reloaded.GetRoughness(), 0.75, 1e-6);
}