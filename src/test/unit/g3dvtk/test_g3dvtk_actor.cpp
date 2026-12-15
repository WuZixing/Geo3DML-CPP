#include <gtest/gtest.h>
#include <g3dvtk/Actor.h>
#include <g3dvtk/ObjectFactory.h>
#include <g3dvtk/CuboidVolume.h>
#include <g3dvtk/TIN.h>
#include <g3dvtk/MultiTIN.h>
#include <g3dvtk/Point.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/PBRMaterial.h>
#include <geo3dml/Texture.h>
#include <geo3dml/ImageDataURI.h>
#include <vtkActor.h>
#include <vtkProperty.h>
#include <vtkTexture.h>
#include "../TestEnv.h"
#include <fstream>

namespace {
	geo3dml::CuboidVolume* BuildCuboid(g3dvtk::ObjectFactory& factory) {
		geo3dml::CuboidVolume* volume = factory.NewCuboidVolume();
		for (int i = 0; i < 8; ++i) {
			volume->AppendVertex(i % 2, (i / 2) % 2, i / 4);
		}
		volume->AppendCuboid(0, 1, 2, 3, 4, 5, 6, 7);
		return volume;
	}

	geo3dml::TIN* BuildTIN(g3dvtk::ObjectFactory& factory) {
		geo3dml::TIN* tin = factory.NewTIN();
		tin->AppendVertex(0, 0, 0);
		tin->AppendVertex(1, 0, 0);
		tin->AppendVertex(0, 1, 0);
		tin->AppendTriangle(0, 1, 2);
		return tin;
	}
}

TEST(G3DVTKActorTest, VolumeActorUsesSurfaceSymbolizer) {
	g3dvtk::ObjectFactory factory;
	geo3dml::CuboidVolume* volume = BuildCuboid(factory);
	geo3dml::SurfaceSymbolizer symbolizer;
	geo3dml::PBRMaterial material;
	material.SetBaseColor(geo3dml::Color(1.0, 0.0, 0.0, 0.5));
	symbolizer.SetFrontMaterial(material);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, volume, &symbolizer);
	vtkActor* vtkActorInstance = vtkActor::SafeDownCast(actor.GetVTKProp());
	ASSERT_NE(vtkActorInstance, nullptr);
	vtkProperty* property = vtkActorInstance->GetProperty();
	double* color = property->GetColor();
	EXPECT_NEAR(color[0], 1.0, 0.005);
	EXPECT_NEAR(color[1], 0.0, 0.005);
	EXPECT_NEAR(color[2], 0.0, 0.005);
	EXPECT_NEAR(property->GetOpacity(), 0.5, 0.005);
	delete volume;
}

TEST(G3DVTKActorTest, VolumeActorWithoutSymbolizerStillBuilds) {
	g3dvtk::ObjectFactory factory;
	geo3dml::CuboidVolume* volume = BuildCuboid(factory);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, volume, nullptr);
	EXPECT_NE(actor.GetVTKProp(), nullptr);
	delete volume;
}

TEST(G3DVTKActorTest, TexturedMaterialKeepsPBRParameters) {
	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = BuildTIN(factory);
	geo3dml::SurfaceSymbolizer symbolizer;
	geo3dml::PBRMaterial material;
	material.SetBaseColor(geo3dml::Color(0.25, 0.5, 0.75, 0.5));
	material.SetMetallic(0.2);
	material.SetRoughness(0.8);
	geo3dml::Texture texture;
	texture.SetImageURI((g3dtest::DataDir() / "example-1" / "example.png").string());
	material.SetBaseTexture(texture);
	symbolizer.SetFrontMaterial(material);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, tin, &symbolizer);
	vtkActor* vtkActorInstance = vtkActor::SafeDownCast(actor.GetVTKProp());
	ASSERT_NE(vtkActorInstance, nullptr);
	vtkProperty* property = vtkActorInstance->GetProperty();
	double* color = property->GetColor();
	EXPECT_NEAR(color[0], 0.25, 0.005);
	EXPECT_NEAR(color[1], 0.5, 0.005);
	EXPECT_NEAR(color[2], 0.75, 0.005);
	EXPECT_NEAR(property->GetOpacity(), 0.5, 0.005);
	EXPECT_NEAR(property->GetMetallic(), 0.2, 1e-6);
	EXPECT_NEAR(property->GetRoughness(), 0.8, 1e-6);
	EXPECT_NE(property->GetTexture("texture0"), nullptr);
	delete tin;
}

TEST(G3DVTKActorTest, MissingTextureFallsBackToColor) {
	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = BuildTIN(factory);
	geo3dml::SurfaceSymbolizer symbolizer;
	geo3dml::PBRMaterial material;
	material.SetBaseColor(geo3dml::Color(0.0, 1.0, 0.0, 1.0));
	geo3dml::Texture texture;
	texture.SetImageURI((g3dtest::TempOutputDir() / "no-such-texture.png").string());
	material.SetBaseTexture(texture);
	symbolizer.SetFrontMaterial(material);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, tin, &symbolizer);
	vtkActor* vtkActorInstance = vtkActor::SafeDownCast(actor.GetVTKProp());
	ASSERT_NE(vtkActorInstance, nullptr);
	vtkProperty* property = vtkActorInstance->GetProperty();
	double* color = property->GetColor();
	EXPECT_NEAR(color[1], 1.0, 0.005);
	EXPECT_EQ(property->GetTexture("texture0"), nullptr);
	delete tin;
}

TEST(G3DVTKActorTest, RebindClearsPreviousProp) {
	g3dvtk::ObjectFactory factory;
	geo3dml::Point* point = factory.NewPoint();
	point->SetPosition(0, 0, 0);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, point, nullptr);
	ASSERT_NE(actor.GetVTKProp(), nullptr);
	EXPECT_TRUE(actor.IsVisible());
	actor.BindGeometry(nullptr, nullptr, nullptr);
	EXPECT_EQ(actor.GetVTKProp(), nullptr);
	EXPECT_FALSE(actor.IsVisible());
	delete point;
}

TEST(G3DVTKActorTest, MakeSymbolizerCoversVolumesAndMultiTIN) {
	g3dvtk::ObjectFactory factory;
	geo3dml::CuboidVolume* volume = BuildCuboid(factory);
	g3dvtk::Actor volumeActor;
	volumeActor.BindGeometry(nullptr, volume, nullptr);
	geo3dml::Symbolizer* volumeSym = volumeActor.MakeSymbolizer();
	ASSERT_NE(volumeSym, nullptr);
	EXPECT_NE(dynamic_cast<geo3dml::SurfaceSymbolizer*>(volumeSym), nullptr);
	delete volumeSym;
	delete volume;

	geo3dml::MultiTIN* multiTIN = factory.NewMultiTIN();
	geo3dml::TIN* tin = BuildTIN(factory);
	multiTIN->AddTIN(tin);
	delete tin;
	g3dvtk::Actor multiTINActor;
	multiTINActor.BindGeometry(nullptr, multiTIN, nullptr);
	geo3dml::Symbolizer* multiTINSym = multiTINActor.MakeSymbolizer();
	ASSERT_NE(multiTINSym, nullptr);
	EXPECT_NE(dynamic_cast<geo3dml::SurfaceSymbolizer*>(multiTINSym), nullptr);
	delete multiTINSym;
	delete multiTIN;
}

TEST(G3DVTKActorTest, DataURITextureBecomesVTKTexture) {
	std::filesystem::path imagePath = g3dtest::DataDir() / "example-1" / "example.png";
	std::ifstream imageFile(imagePath, std::ios::binary);
	ASSERT_TRUE(imageFile.is_open());
	std::string bytes((std::istreambuf_iterator<char>(imageFile)), std::istreambuf_iterator<char>());
	std::string dataURI = geo3dml::ImageDataURI::Build("image/png", bytes);

	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = BuildTIN(factory);
	geo3dml::SurfaceSymbolizer symbolizer;
	geo3dml::PBRMaterial material;
	geo3dml::Texture texture;
	texture.SetImageURI(dataURI);
	material.SetBaseTexture(texture);
	symbolizer.SetFrontMaterial(material);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, tin, &symbolizer);
	vtkActor* vtkActorInstance = vtkActor::SafeDownCast(actor.GetVTKProp());
	ASSERT_NE(vtkActorInstance, nullptr);
	EXPECT_NE(vtkActorInstance->GetProperty()->GetTexture("texture0"), nullptr);
	delete tin;
}

TEST(G3DVTKActorTest, CorruptDataURIFallsBackToColor) {
	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = BuildTIN(factory);
	geo3dml::SurfaceSymbolizer symbolizer;
	geo3dml::PBRMaterial material;
	material.SetBaseColor(geo3dml::Color(0.0, 1.0, 0.0, 1.0));
	geo3dml::Texture texture;
	texture.SetImageURI("data:image/png;base64,!!!not-base64!!!");
	material.SetBaseTexture(texture);
	symbolizer.SetFrontMaterial(material);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, tin, &symbolizer);
	vtkActor* vtkActorInstance = vtkActor::SafeDownCast(actor.GetVTKProp());
	ASSERT_NE(vtkActorInstance, nullptr);
	vtkProperty* property = vtkActorInstance->GetProperty();
	EXPECT_NEAR(property->GetColor()[1], 1.0, 0.005);
	EXPECT_EQ(property->GetTexture("texture0"), nullptr);
	delete tin;
}

TEST(G3DVTKActorTest, NetworkURLFallsBackToColor) {
	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = BuildTIN(factory);
	geo3dml::SurfaceSymbolizer symbolizer;
	geo3dml::PBRMaterial material;
	material.SetBaseColor(geo3dml::Color(0.0, 1.0, 0.0, 1.0));
	geo3dml::Texture texture;
	texture.SetImageURI("https://example.com/textures/rock.png");
	material.SetBaseTexture(texture);
	symbolizer.SetFrontMaterial(material);
	g3dvtk::Actor actor;
	actor.BindGeometry(nullptr, tin, &symbolizer);
	vtkActor* vtkActorInstance = vtkActor::SafeDownCast(actor.GetVTKProp());
	ASSERT_NE(vtkActorInstance, nullptr);
	vtkProperty* property = vtkActorInstance->GetProperty();
	EXPECT_NEAR(property->GetColor()[1], 1.0, 0.005);
	EXPECT_EQ(property->GetTexture("texture0"), nullptr);
	delete tin;
}