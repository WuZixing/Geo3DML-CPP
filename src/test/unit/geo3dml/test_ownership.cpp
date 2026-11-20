#include <gtest/gtest.h>
#include <type_traits>
#include <geo3dml/Feature.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/Model.h>
#include <geo3dml/Map.h>
#include <geo3dml/Layer.h>
#include <geo3dml/Project.h>
#include <geo3dml/Geometry.h>
#include <geo3dml/Style.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/SurfaceSymbolizer.h>
#include <geo3dml/PointSymbolizer.h>
#include <geo3dml/LineSymbolizer.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/Point.h>
#include <geo3dml/TIN.h>

TEST(OwnershipTest, ResourceHoldingClassesAreNotCopyable) {
	static_assert(!std::is_copy_constructible<geo3dml::Feature>::value, "Feature must not be copyable");
	static_assert(!std::is_copy_assignable<geo3dml::Feature>::value, "Feature must not be copy assignable");
	static_assert(!std::is_copy_constructible<geo3dml::FeatureClass>::value, "FeatureClass must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::Model>::value, "Model must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::Map>::value, "Map must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::Layer>::value, "Layer must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::Project>::value, "Project must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::Geometry>::value, "Geometry must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::Style>::value, "Style must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::StyleRule>::value, "StyleRule must not be copyable");
	static_assert(!std::is_copy_constructible<geo3dml::SurfaceSymbolizer>::value, "SurfaceSymbolizer must not be copyable");
	SUCCEED();
}

TEST(OwnershipTest, FeatureSetGeometryReplacesAndSelfAssigns) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Feature feature;
	geo3dml::Point* first = factory.NewPoint();
	feature.SetGeometry(first);
	EXPECT_EQ(feature.GetGeometry(), first);
	geo3dml::Point* second = factory.NewPoint();
	feature.SetGeometry(second);
	EXPECT_EQ(feature.GetGeometry(), second);
	feature.SetGeometry(second);
	EXPECT_EQ(feature.GetGeometry(), second);
	second->SetPosition(1, 2, 3);
	EXPECT_DOUBLE_EQ(second->GetX(), 1.0);
}

TEST(OwnershipTest, GeometryPropertyAliasAndUnknownTarget) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TIN* tin = factory.NewTIN();
	geo3dml::ShapeProperty* prop = factory.NewShapeProperty();
	tin->SetProperty(prop, geo3dml::ShapeProperty::Vertex);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), prop);
	tin->SetProperty(prop, geo3dml::ShapeProperty::Face);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), prop);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Face), nullptr);
	tin->SetProperty(prop, geo3dml::ShapeProperty::Vertex);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), prop);
	geo3dml::ShapeProperty* replacement = factory.NewShapeProperty();
	tin->SetProperty(replacement, geo3dml::ShapeProperty::Vertex);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), replacement);
	geo3dml::ShapeProperty* orphan = factory.NewShapeProperty();
	tin->SetProperty(orphan, geo3dml::ShapeProperty::Unknown);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Unknown), nullptr);
	tin->SetProperty(nullptr, geo3dml::ShapeProperty::Vertex);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), replacement);
	delete tin;
}

TEST(OwnershipTest, AddNullAndDuplicateAreSafe) {
	geo3dml::FeatureClass featureClass;
	featureClass.AddFeature(nullptr);
	EXPECT_EQ(featureClass.GetFeatureCount(), 0);
	geo3dml::Feature* feature = new geo3dml::Feature();
	featureClass.AddFeature(feature);
	featureClass.AddFeature(feature);
	EXPECT_EQ(featureClass.GetFeatureCount(), 1);

	geo3dml::Map map;
	map.AddLayer(nullptr);
	EXPECT_EQ(map.GetLayerCount(), 0);

	geo3dml::Model model;
	model.AddFeatureClass(nullptr);
	EXPECT_EQ(model.GetFeatureClassCount(), 0);
	model.AddFeatureRelation(nullptr);
	EXPECT_EQ(model.GetFeatureRelationCount(), 0);

	geo3dml::Layer layer;
	layer.AddStyle(nullptr);
	layer.AddActor(nullptr);
	EXPECT_EQ(layer.GetStyleCount(), 0);
	EXPECT_EQ(layer.GetActorCount(), 0);
}

TEST(OwnershipTest, RemoveAtNegativeIndexIsRejected) {
	geo3dml::Project project;
	geo3dml::Model* model = new geo3dml::Model();
	project.AddModel(model);
	EXPECT_EQ(project.RemoveModelAt(-1), nullptr);
	EXPECT_EQ(project.GetModelCount(), 1);
	EXPECT_EQ(project.RemoveModelAt(0), model);
	EXPECT_EQ(project.GetModelCount(), 0);
	delete model;

	geo3dml::Map* map = new geo3dml::Map();
	project.AddMap(map);
	EXPECT_EQ(project.RemoveMapAt(-1), nullptr);
	EXPECT_EQ(project.GetMapCount(), 1);
	EXPECT_EQ(project.RemoveMapAt(0), map);
	delete map;

	geo3dml::Model owner;
	geo3dml::FeatureRelation* relation = new geo3dml::FeatureRelation(geo3dml::FeatureRelation::RelationType::GENERAL);
	owner.AddFeatureRelation(relation);
	EXPECT_EQ(owner.RemoveFeatureRelation(-1), nullptr);
	EXPECT_EQ(owner.GetFeatureRelationCount(), 1);
	EXPECT_EQ(owner.RemoveFeatureRelation(0), relation);
	EXPECT_EQ(owner.GetFeatureRelationCount(), 0);
	delete relation;
}

TEST(OwnershipTest, GetAtOutOfRangeReturnsNull) {
	geo3dml::FeatureClass featureClass;
	EXPECT_EQ(featureClass.GetFeatureAt(-1), nullptr);
	EXPECT_EQ(featureClass.GetFeatureAt(0), nullptr);
	geo3dml::Model model;
	EXPECT_EQ(model.GetFeatureClassAt(0), nullptr);
	EXPECT_EQ(model.GetFeatureRelation(0), nullptr);
	geo3dml::Map map;
	EXPECT_EQ(map.GetLayerAt(0), nullptr);
	geo3dml::Layer layer;
	EXPECT_EQ(layer.GetStyleAt(0), nullptr);
	EXPECT_EQ(layer.GetActorAt(0), nullptr);
	geo3dml::Project project;
	EXPECT_EQ(project.GetModelAt(0), nullptr);
	EXPECT_EQ(project.GetMapAt(0), nullptr);
}

TEST(OwnershipTest, SurfaceSymbolizerSelfAssignmentKeepsObject) {
	geo3dml::SurfaceSymbolizer symbolizer;
	geo3dml::PointSymbolizer* pointSym = new geo3dml::PointSymbolizer();
	symbolizer.SetVertexSymbolizer(pointSym);
	symbolizer.SetVertexSymbolizer(symbolizer.GetVertexSymbolizer());
	EXPECT_EQ(symbolizer.GetVertexSymbolizer(), pointSym);
	pointSym->SetSize(5.0);
	EXPECT_FLOAT_EQ(pointSym->GetSize(), 5.0);
	geo3dml::LineSymbolizer* lineSym = new geo3dml::LineSymbolizer();
	symbolizer.SetFrameSymbolizer(lineSym);
	symbolizer.SetFrameSymbolizer(symbolizer.GetFrameSymbolizer());
	EXPECT_EQ(symbolizer.GetFrameSymbolizer(), lineSym);
}