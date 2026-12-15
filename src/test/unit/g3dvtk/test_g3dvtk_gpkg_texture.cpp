#include <gtest/gtest.h>
#include <g3dvtk/Actor.h>
#include <g3dvtk/ObjectFactory.h>
#include <g3dsqlite/Reader.h>
#include <geo3dml/Layer.h>
#include <geo3dml/Map.h>
#include <geo3dml/Project.h>
#include <vtkActor.h>
#include <vtkProperty.h>
#include <vtkTexture.h>
#include "../TestEnv.h"
#include <filesystem>
#include <memory>
#include <string>

TEST(G3DVTKGeoPackageTextureTest, EmbeddedTextureBecomesVTKTexture) {
	std::string gpkgPath = (g3dtest::DataDir() / "example-1.gpkg").string();
	ASSERT_TRUE(std::filesystem::exists(gpkgPath));
	g3dvtk::ObjectFactory factory;
	g3dsqlite::Reader reader(&factory);
	std::unique_ptr<geo3dml::Object> object(reader.LoadFile(gpkgPath, true));
	ASSERT_NE(object, nullptr) << reader.Error();
	geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(object.get());
	ASSERT_NE(project, nullptr);
	int texturedActorCount = 0;
	for (int m = 0; m < project->GetMapCount(); ++m) {
		geo3dml::Map* map = project->GetMapAt(m);
		for (int l = 0; l < map->GetLayerCount(); ++l) {
			geo3dml::Layer* layer = map->GetLayerAt(l);
			for (int a = 0; a < layer->GetActorCount(); ++a) {
				g3dvtk::Actor* actor = dynamic_cast<g3dvtk::Actor*>(layer->GetActorAt(a));
				if (actor == nullptr) {
					continue;
				}
				vtkActor* vtkActorInstance = vtkActor::SafeDownCast(actor->GetVTKProp());
				if (vtkActorInstance == nullptr) {
					continue;
				}
				if (vtkActorInstance->GetProperty()->GetTexture("texture0") != nullptr) {
					++texturedActorCount;
				}
			}
		}
	}
	EXPECT_GT(texturedActorCount, 0);
}
