#include <gtest/gtest.h>

#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/FeatureTypeStyle.h>
#include <geo3dml/StyleRuleEqualTo.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/PointSymbolizer.h>
#include <geo3dml/LineSymbolizer.h>
#include <g3dxml/XMLStyleIO.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "Container.h"
#include "HierarchyStore.h"
#include "StyleStore.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	geo3dml::FeatureTypeStyle* MakeTestStyle(geo3dml::ObjectFactory* factory, const std::string& id) {
		geo3dml::FeatureTypeStyle* style = new geo3dml::FeatureTypeStyle();
		style->SetID(id);
		style->SetName("测试样式");
		geo3dml::StyleRuleEqualTo* rule = new geo3dml::StyleRuleEqualTo("lithology", "砂岩");
		geo3dml::SurfaceSymbolizer* surfaceSym = new geo3dml::SurfaceSymbolizer();
		geo3dml::PBRMaterial material;
		material.SetBaseColor(geo3dml::Color(255, 128, 64, 255));
		material.SetEmissiveColor(geo3dml::Color(1, 2, 3, 4));
		material.SetMetallic(0.25);
		material.SetRoughness(0.75);
		material.SetIndexOfRefraction(1.5);
		surfaceSym->SetFrontMaterial(material);
		rule->SetSymbolizer(surfaceSym);
		style->AddRule(rule);
		return style;
	}

	class StyleStoreTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
			ASSERT_TRUE(container_.Create(filePath_)) << container_.Error();
		}

		void TearDown() override {
			container_.Close();
			std::filesystem::remove(filePath_);
		}

		int QueryInt(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnInt(0);
		}

		std::string QueryText(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnText(0);
		}

		std::string filePath_;
		g3dsqlite::Container container_;
		geo3dml::DefaultObjectFactory factory_;
	};

	TEST(XMLStyleIOTest, FragmentRoundTrip) {
		geo3dml::DefaultObjectFactory factory;
		std::unique_ptr<geo3dml::FeatureTypeStyle> style(MakeTestStyle(&factory, "style-rt"));
		g3dxml::XMLStyleIO styleIO;
		std::string fragment;
		ASSERT_TRUE(styleIO.WriteStyleFragment(style.get(), g3dxml::Schema_2_x, fragment)) << styleIO.Error();
		EXPECT_EQ(fragment.substr(0, 13), "<Style xmlns=");
		std::unique_ptr<geo3dml::Style> restored(styleIO.ReadStyleFragment(fragment, &factory));
		ASSERT_NE(restored, nullptr) << styleIO.Error();
		EXPECT_EQ(restored->GetID(), "style-rt");
		EXPECT_EQ(restored->GetName(), "测试样式");
		ASSERT_EQ(restored->GetRuleCount(), 1);
		geo3dml::StyleRuleEqualTo* rule = dynamic_cast<geo3dml::StyleRuleEqualTo*>(restored->GetRuleAt(0));
		ASSERT_NE(rule, nullptr);
		EXPECT_EQ(rule->GetFieldName(), "lithology");
		EXPECT_EQ(rule->GetValueLiteral(), "砂岩");
		geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(rule->GetSymbolizer());
		ASSERT_NE(surfaceSym, nullptr);
		const geo3dml::PBRMaterial& material = surfaceSym->GetFrontMaterial();
		EXPECT_EQ(material.GetBaseColor().r(), 255);
		EXPECT_EQ(material.GetBaseColor().g(), 128);
		EXPECT_EQ(material.GetBaseColor().b(), 64);
		EXPECT_DOUBLE_EQ(material.GetMetallic(), 0.25);
		EXPECT_DOUBLE_EQ(material.GetRoughness(), 0.75);
		EXPECT_DOUBLE_EQ(material.GetIndexOfRefraction(), 1.5);
		EXPECT_EQ(material.GetEmissiveColor().r(), 1);
		EXPECT_EQ(material.GetEmissiveColor().a(), 255);
	}

	TEST_F(StyleStoreTest, EnsureSchemaRegistersContentsAndRTE) {
		g3dsqlite::StyleStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_contents WHERE table_name IN ('g3d_style', 'g3d_texture') AND data_type = 'attributes';"), 2);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkgext_relations WHERE base_table_name = 'g3d_style' AND related_table_name = 'g3d_texture' AND relation_name = 'media' AND mapping_table_name = 'g3d_style_texture';"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE extension_name = 'related_tables' AND table_name IN ('gpkgext_relations', 'g3d_style_texture');"), 2);
		EXPECT_EQ(QueryText("SELECT mime_type FROM gpkg_data_columns WHERE table_name = 'g3d_style' AND column_name = 'style_xml';"), "application/xml");
		EXPECT_TRUE(store.EnsureSchema());
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkgext_relations;"), 1);
	}

	TEST_F(StyleStoreTest, ImageTextureEmbeddedAndURIRewritten) {
		std::filesystem::path textureDir = g3dtest::TempOutputDir() / "style-textures";
		std::filesystem::create_directories(textureDir);
		std::filesystem::path imagePath = textureDir / "rock.png";
		{
			std::ofstream imageFile(imagePath, std::ios::binary | std::ios::trunc);
			imageFile << "\x89PNG\r\n\x1a\nfake-image-bytes";
		}
		g3dsqlite::StyleStore store(container_);
		std::unique_ptr<geo3dml::FeatureTypeStyle> style(MakeTestStyle(&factory_, "style-tex"));
		geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(style->GetRuleAt(0)->GetSymbolizer());
		geo3dml::PBRMaterial material = surfaceSym->GetFrontMaterial();
		geo3dml::Texture texture;
		texture.SetImageURI("rock.png");
		texture.SetImageMime("image/png");
		texture.SetWrapMode(geo3dml::Texture::WrapMode::Repeat);
		material.SetBaseTexture(texture);
		surfaceSym->SetFrontMaterial(material);

		std::int64_t styleRowId = 0;
		ASSERT_TRUE(store.WriteStyle(style.get(), g3dxml::Schema_2_x, textureDir.string(), styleRowId)) << store.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_texture WHERE content_type = 'image/png';"), 1);
		EXPECT_EQ(QueryText("SELECT original_uri FROM g3d_texture;"), "rock.png");
		EXPECT_EQ(QueryText("SELECT wrap_mode FROM g3d_texture;"), "Repeat");
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_style_texture WHERE base_id = " + std::to_string(styleRowId) + ";"), 1);
		std::string styleXml;
		ASSERT_TRUE(store.ReadStyleXML(styleRowId, styleXml)) << store.Error();
		EXPECT_NE(styleXml.find("gpkg-texture:"), std::string::npos);
		EXPECT_EQ(styleXml.find("rock.png"), std::string::npos);

		std::unique_ptr<geo3dml::Style> restored(store.ReadStyle(styleRowId, &factory_));
		ASSERT_NE(restored, nullptr) << store.Error();
		geo3dml::SurfaceSymbolizer* restoredSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(restored->GetRuleAt(0)->GetSymbolizer());
		ASSERT_NE(restoredSym, nullptr);
		const geo3dml::Texture& restoredTexture = restoredSym->GetFrontMaterial().GetBaseTexture();
		EXPECT_EQ(restoredTexture.GetImageURI().substr(0, 13), "gpkg-texture:");
		std::string textureG3dId = restoredTexture.GetImageURI().substr(13);
		g3dsqlite::TextureRecord record;
		ASSERT_TRUE(store.ReadTextureByG3dId(textureG3dId, record)) << store.Error();
		EXPECT_EQ(record.data, "\x89PNG\r\n\x1a\nfake-image-bytes");
		EXPECT_EQ(record.contentType, "image/png");

		std::filesystem::path exportDir = g3dtest::TempOutputDir() / "style-export";
		std::vector<g3dsqlite::TextureExportInfo> exports;
		ASSERT_TRUE(store.ExportTextures(exportDir.string(), exports)) << store.Error();
		ASSERT_EQ(exports.size(), 1u);
		EXPECT_EQ(exports[0].fileName, "rock.png");
		EXPECT_TRUE(std::filesystem::exists(exportDir / "rock.png"));
		std::filesystem::remove_all(textureDir);
		std::filesystem::remove_all(exportDir);
	}

	TEST_F(StyleStoreTest, MissingTextureImageFails) {
		g3dsqlite::StyleStore store(container_);
		std::unique_ptr<geo3dml::FeatureTypeStyle> style(MakeTestStyle(&factory_, "style-missing"));
		geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(style->GetRuleAt(0)->GetSymbolizer());
		geo3dml::PBRMaterial material = surfaceSym->GetFrontMaterial();
		geo3dml::Texture texture;
		texture.SetImageURI("no-such-image.png");
		material.SetBaseTexture(texture);
		surfaceSym->SetFrontMaterial(material);
		std::int64_t styleRowId = 0;
		EXPECT_FALSE(store.WriteStyle(style.get(), g3dxml::Schema_2_x, g3dtest::TempOutputDir().string(), styleRowId));
		EXPECT_FALSE(store.Error().empty());
	}

	TEST_F(StyleStoreTest, GBSymbolTextureStored) {
		g3dsqlite::StyleStore store(container_);
		std::unique_ptr<geo3dml::FeatureTypeStyle> style(MakeTestStyle(&factory_, "style-gb"));
		geo3dml::SurfaceSymbolizer* surfaceSym = dynamic_cast<geo3dml::SurfaceSymbolizer*>(style->GetRuleAt(0)->GetSymbolizer());
		geo3dml::PBRMaterial material = surfaceSym->GetFrontMaterial();
		geo3dml::Texture texture;
		geo3dml::GBSymbol symbol;
		symbol.SetCode("0101");
		symbol.SetStrokeColor(geo3dml::Color(0, 0, 0, 255));
		symbol.SetFillColor(geo3dml::Color(255, 255, 0, 255));
		texture.SetGBSymbol(symbol);
		material.SetBaseTexture(texture);
		surfaceSym->SetFrontMaterial(material);
		std::int64_t styleRowId = 0;
		ASSERT_TRUE(store.WriteStyle(style.get(), g3dxml::Schema_2_x, "", styleRowId)) << store.Error();
		EXPECT_EQ(QueryText("SELECT content_type FROM g3d_texture;"), "application/x-gb-symbol");
		EXPECT_EQ(QueryText("SELECT gb_code FROM g3d_texture;"), "0101");
		EXPECT_EQ(QueryText("SELECT gb_fill_color FROM g3d_texture;"), "#FFFF00FF");
		EXPECT_EQ(QueryInt("SELECT length(data) FROM g3d_texture;"), 0);
	}

	TEST_F(StyleStoreTest, SceneStyleAndLightsRoundTrip) {
		g3dsqlite::HierarchyStore hierarchy(container_);
		ASSERT_TRUE(hierarchy.EnsureSchema()) << hierarchy.Error();
		geo3dml::Project project;
		project.SetID("project-scene");
		std::int64_t projectRowId = 0;
		std::int64_t projectMetadataId = 0;
		ASSERT_TRUE(hierarchy.WriteProject(project, g3dxml::Schema_2_x, projectRowId, projectMetadataId)) << hierarchy.Error();

		geo3dml::SceneStyle sceneStyle;
		sceneStyle.SetBackgroundColor(geo3dml::Color(10, 20, 30, 255));
		geo3dml::Light light;
		light.Switch(true);
		light.SetType(geo3dml::Light::Light_PointLight);
		light.SetPosition(1, 2, 3);
		light.SetFocalPosition(4, 5, 6);
		light.SetIntensity(0.8);
		light.SetAmbientColor(geo3dml::Color(11, 12, 13, 255));
		light.SetDiffuseColor(geo3dml::Color(21, 22, 23, 255));
		light.SetSpecularColor(geo3dml::Color(31, 32, 33, 255));
		sceneStyle.AddLight(light);
		geo3dml::Light headLight;
		headLight.SetType(geo3dml::Light::Light_Head);
		headLight.Switch(false);
		sceneStyle.AddLight(headLight);

		g3dsqlite::StyleStore store(container_);
		ASSERT_TRUE(store.WriteSceneStyle("project-scene", sceneStyle)) << store.Error();
		EXPECT_EQ(QueryText("SELECT background_color FROM g3d_scene_style;"), "#0A141EFF");
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM g3d_light;"), 2);

		geo3dml::SceneStyle restored;
		ASSERT_TRUE(store.ReadSceneStyle("project-scene", restored)) << store.Error();
		EXPECT_EQ(restored.GetBackgroundColor().r(), 10);
		EXPECT_EQ(restored.GetBackgroundColor().g(), 20);
		EXPECT_EQ(restored.GetBackgroundColor().b(), 30);
		ASSERT_EQ(restored.GetLightCount(), 2);
		geo3dml::Light restoredLight = restored.GetLightAt(0);
		EXPECT_EQ(restoredLight.GetType(), geo3dml::Light::Light_PointLight);
		EXPECT_TRUE(restoredLight.IsOn());
		double x = 0, y = 0, z = 0;
		restoredLight.GetPosition(x, y, z);
		EXPECT_DOUBLE_EQ(x, 1);
		EXPECT_DOUBLE_EQ(z, 3);
		restoredLight.GetFocalPosition(x, y, z);
		EXPECT_DOUBLE_EQ(y, 5);
		EXPECT_DOUBLE_EQ(restoredLight.GetIntensity(), 0.8);
		EXPECT_EQ(restoredLight.GetAmbientColor().r(), 11);
		EXPECT_EQ(restoredLight.GetDiffuseColor().g(), 22);
		EXPECT_EQ(restoredLight.GetSpecularColor().b(), 33);
		EXPECT_FALSE(restored.GetLightAt(1).IsOn());
		EXPECT_EQ(restored.GetLightAt(1).GetType(), geo3dml::Light::Light_Head);
	}

	TEST_F(StyleStoreTest, LayerStyleBindingOrder) {
		g3dsqlite::HierarchyStore hierarchy(container_);
		ASSERT_TRUE(hierarchy.EnsureSchema()) << hierarchy.Error();
		geo3dml::Model model;
		model.SetID("model-ls");
		std::int64_t modelRowId = 0;
		ASSERT_TRUE(hierarchy.WriteModel(model, "", 0, 4326, g3dxml::Schema_2_x, 0, modelRowId)) << hierarchy.Error();
		geo3dml::Map map;
		map.SetID("map-ls");
		std::int64_t mapRowId = 0;
		ASSERT_TRUE(hierarchy.WriteMap(map, "", 0, mapRowId)) << hierarchy.Error();
		geo3dml::Layer layer;
		layer.SetID("layer-ls");
		std::int64_t layerRowId = 0;
		ASSERT_TRUE(hierarchy.WriteLayer(layer, "map-ls", 0, layerRowId)) << hierarchy.Error();

		g3dsqlite::StyleStore store(container_);
		std::unique_ptr<geo3dml::FeatureTypeStyle> style1(MakeTestStyle(&factory_, "style-ls-1"));
		std::unique_ptr<geo3dml::FeatureTypeStyle> style2(MakeTestStyle(&factory_, "style-ls-2"));
		std::int64_t styleRow1 = 0;
		std::int64_t styleRow2 = 0;
		ASSERT_TRUE(store.WriteStyle(style1.get(), g3dxml::Schema_2_x, "", styleRow1)) << store.Error();
		ASSERT_TRUE(store.WriteStyle(style2.get(), g3dxml::Schema_2_x, "", styleRow2)) << store.Error();
		ASSERT_TRUE(store.BindLayerStyle("layer-ls", "style-ls-2", 0)) << store.Error();
		ASSERT_TRUE(store.BindLayerStyle("layer-ls", "style-ls-1", 1)) << store.Error();
		std::vector<g3dsqlite::LayerStyleRecord> records;
		ASSERT_TRUE(store.ListLayerStyles("layer-ls", records)) << store.Error();
		ASSERT_EQ(records.size(), 2u);
		EXPECT_EQ(records[0].styleG3dId, "style-ls-2");
		EXPECT_EQ(records[1].styleG3dId, "style-ls-1");
	}
}
