#include <gtest/gtest.h>
#include <type_traits>
#include <geo3dml/Actor.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/PointSymbolizer.h>
#include <geo3dml/Matrix3x3.h>
#include <geo3dml/Matrix4x4.h>
#include <geo3dml/Vector3D.h>
#include <geo3dml/Light.h>
#include <geo3dml/FeatureRelation.h>
#include <geo3dml/FeatureTypeStyle.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/Map.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/ShapeProperty.h>
#include <geo3dml/StyleRuleEqualTo.h>
#include <geo3dml/Color.h>
#include <geo3dml/PBRMaterial.h>
#include <geo3dml/RectifiedGrid.h>
#include <g3dxml/XMLReaderHelper.h>
#include "../TestEnv.h"

TEST(CleanupTest, MakeSymbolizerAlias) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Actor* actor = factory.NewActor();
	ASSERT_NE(actor, nullptr);
	geo3dml::PointSymbolizer* symbolizer = new geo3dml::PointSymbolizer();
	actor->BindGeometry(nullptr, nullptr, symbolizer);
	geo3dml::Symbolizer* clone = actor->MakeSymbolizer();
	ASSERT_NE(clone, nullptr);
	delete clone;
	geo3dml::Symbolizer* legacyClone = actor->MakeSymbozier();
	ASSERT_NE(legacyClone, nullptr);
	delete legacyClone;
	delete symbolizer;
	delete actor;
}

TEST(CleanupTest, MatrixIdentityAndMoveSemantics) {
	static_assert(std::is_move_constructible<geo3dml::Matrix3x3>::value, "Matrix3x3 should be movable");
	static_assert(std::is_move_constructible<geo3dml::Matrix4x4>::value, "Matrix4x4 should be movable");
	static_assert(std::is_move_constructible<geo3dml::Vector3D>::value, "Vector3D should be movable");
	geo3dml::Matrix3x3 m3;
	m3.Element(1, 2, 5.0);
	m3.Identity();
	EXPECT_DOUBLE_EQ(m3.Element(1, 2), 0.0);
	EXPECT_DOUBLE_EQ(m3.Element(2, 2), 1.0);
	m3.Element(1, 2, 5.0);
	m3.Identify();
	EXPECT_DOUBLE_EQ(m3.Element(1, 2), 0.0);
	geo3dml::Matrix4x4 m4;
	m4.Element(1, 4, 9.0);
	m4.Identity();
	EXPECT_DOUBLE_EQ(m4.Element(1, 4), 0.0);
	EXPECT_DOUBLE_EQ(m4.Element(4, 4), 1.0);
	geo3dml::Matrix3x3 moved(std::move(m3));
	EXPECT_DOUBLE_EQ(moved.Element(3, 3), 1.0);
}

TEST(CleanupTest, DetectFileEncodingAlias) {
	std::string file = g3dtest::WriteTempFile("cleanup-encoding.xml",
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<root/>\n");
	EXPECT_EQ(g3dxml::XMLReaderHelper::DetectFileEncoding(file), "UTF-8");
	EXPECT_EQ(g3dxml::XMLReaderHelper::DectectFileEncoding(file), "UTF-8");
}

TEST(CleanupTest, ConstGetters) {
	const geo3dml::Light light;
	double x = -1, y = -1, z = -1;
	light.GetPosition(x, y, z);
	EXPECT_DOUBLE_EQ(x, 0.0);
	light.GetFocalPosition(x, y, z);
	EXPECT_DOUBLE_EQ(x, 0.0);

	geo3dml::FeatureRelation relation(geo3dml::FeatureRelation::RelationType::CONTACT);
	relation.AddTargetFeatureId("target-id");
	const geo3dml::FeatureRelation& constRelation = relation;
	EXPECT_EQ(constRelation.GetTargetFeatureId(0), "target-id");

	geo3dml::FeatureTypeStyle style;
	style.AddRule(new geo3dml::StyleRule());
	const geo3dml::Style& constStyle = style;
	ASSERT_NE(constStyle.GetRuleAt(0), nullptr);
	EXPECT_EQ(constStyle.GetRuleAt(1), nullptr);
}

TEST(CleanupTest, ConstRefGetters) {
	geo3dml::Map map;
	map.SetName("map-name");
	map.SetDescription("map-desc");
	map.SetParentProject("project-id");
	const geo3dml::Map& constMap = map;
	EXPECT_EQ(constMap.GetName(), "map-name");
	EXPECT_EQ(constMap.GetDescription(), "map-desc");
	EXPECT_EQ(constMap.GetParentProject(), "project-id");

	geo3dml::FeatureClass featureClass;
	featureClass.SetName("class-name");
	featureClass.SetParentModel("model-id");
	const geo3dml::FeatureClass& constClass = featureClass;
	EXPECT_EQ(constClass.GetName(), "class-name");
	EXPECT_EQ(constClass.GetParentModel(), "model-id");

	geo3dml::DefaultObjectFactory factory;
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	property->Name("property-name");
	property->Target("shape-id", geo3dml::ShapeProperty::Vertex);
	const geo3dml::ShapeProperty& constProperty = *property;
	EXPECT_EQ(constProperty.Name(), "property-name");
	EXPECT_EQ(constProperty.TargetShape(), "shape-id");
	delete property;

	geo3dml::StyleRuleEqualTo rule("field-name", "value-literal");
	const geo3dml::StyleRuleEqualTo& constRule = rule;
	EXPECT_EQ(constRule.GetFieldName(), "field-name");
	EXPECT_EQ(constRule.GetValueLiteral(), "value-literal");
}

TEST(CleanupTest, ColorIntConstructor) {
	geo3dml::Color white(255, 255, 255);
	EXPECT_EQ(white.r(), 255);
	EXPECT_EQ(white.g(), 255);
	EXPECT_EQ(white.b(), 255);
	EXPECT_EQ(white.a(), 255);
	geo3dml::Color clamped(300, -5, 128);
	EXPECT_EQ(clamped.r(), 255);
	EXPECT_EQ(clamped.g(), 0);
	EXPECT_EQ(clamped.b(), 128);
	geo3dml::Color small(1, 2, 3, 4);
	EXPECT_EQ(small.r(), 1);
	EXPECT_EQ(small.g(), 2);
	EXPECT_EQ(small.b(), 3);
	EXPECT_EQ(small.a(), 4);
}

TEST(CleanupTest, PBRMaterialDefaultIsOpaqueWhite) {
	geo3dml::PBRMaterial material;
	EXPECT_DOUBLE_EQ(material.GetBaseColor().R(), 1.0);
	EXPECT_DOUBLE_EQ(material.GetBaseColor().G(), 1.0);
	EXPECT_DOUBLE_EQ(material.GetBaseColor().B(), 1.0);
	EXPECT_DOUBLE_EQ(material.GetBaseColor().A(), 1.0);
}

TEST(CleanupTest, RectifiedGridTransformIsStableAcrossCalls) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(
		geo3dml::Point3D(10, 20, 30), 1.0, 2.0, 3.0, 2, 3, 4);
	ASSERT_NE(grid, nullptr);
	geo3dml::Matrix4x4 first = grid->ComputeTransformMatrix();
	geo3dml::Matrix4x4 second = grid->ComputeTransformMatrix();
	for (int row = 1; row <= 4; ++row) {
		for (int col = 1; col <= 4; ++col) {
			EXPECT_DOUBLE_EQ(first.Element(row, col), second.Element(row, col));
		}
	}
	EXPECT_DOUBLE_EQ(second.Element(1, 4), 10.0);
	delete grid;
}