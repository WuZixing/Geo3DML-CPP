#include <gtest/gtest.h>
#include <g3dvtk/ObjectFactory.h>
#include <g3dvtk/TIN.h>
#include <g3dvtk/CuboidVolume.h>
#include <g3dvtk/ShapeProperty.h>

TEST(G3DVTKShapePropertyTest, VertexDoublePropertyRoundTrip) {
	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = factory.NewTIN();
	tin->AppendVertex(0, 0, 0);
	tin->AppendVertex(1, 0, 0);
	tin->AppendVertex(0, 1, 0);
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field field;
	field.Name("elevation").DataType(geo3dml::Field::Double);
	property->CheckOrAddFieldAndFillDefaultValues(field, 3, 0.0);
	property->DoubleValue("elevation", 0, 1.5);
	property->DoubleValue("elevation", 1, -2.25);
	property->DoubleValue("elevation", 2, 3.75);
	tin->SetProperty(property, geo3dml::ShapeProperty::Vertex);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), property);
	ASSERT_EQ(property->GetFieldCount(), 1);
	EXPECT_DOUBLE_EQ(property->DoubleValue("elevation", 0), 1.5);
	EXPECT_DOUBLE_EQ(property->DoubleValue("elevation", 1), -2.25);
	EXPECT_DOUBLE_EQ(property->DoubleValue("elevation", 2), 3.75);
	delete tin;
}

TEST(G3DVTKShapePropertyTest, SelfAssignmentKeepsValues) {
	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = factory.NewTIN();
	tin->AppendVertex(0, 0, 0);
	tin->AppendVertex(1, 0, 0);
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field field;
	field.Name("code").DataType(geo3dml::Field::Integer);
	property->CheckOrAddFieldAndFillDefaultValues(field, 2, 0);
	property->IntValue("code", 0, 7);
	property->IntValue("code", 1, 42);
	tin->SetProperty(property, geo3dml::ShapeProperty::Vertex);
	tin->SetProperty(property, geo3dml::ShapeProperty::Vertex);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), property);
	EXPECT_EQ(property->IntValue("code", 0), 7);
	EXPECT_EQ(property->IntValue("code", 1), 42);
	delete tin;
}

TEST(G3DVTKShapePropertyTest, ReplaceProperty) {
	g3dvtk::ObjectFactory factory;
	geo3dml::TIN* tin = factory.NewTIN();
	tin->AppendVertex(0, 0, 0);
	geo3dml::ShapeProperty* first = factory.NewShapeProperty();
	geo3dml::Field field;
	field.Name("v").DataType(geo3dml::Field::Double);
	first->CheckOrAddFieldAndFillDefaultValues(field, 1, 0.0);
	first->DoubleValue("v", 0, 1.0);
	tin->SetProperty(first, geo3dml::ShapeProperty::Vertex);
	geo3dml::ShapeProperty* second = factory.NewShapeProperty();
	second->CheckOrAddFieldAndFillDefaultValues(field, 1, 0.0);
	second->DoubleValue("v", 0, 2.0);
	tin->SetProperty(second, geo3dml::ShapeProperty::Vertex);
	EXPECT_EQ(tin->GetProperty(geo3dml::ShapeProperty::Vertex), second);
	EXPECT_DOUBLE_EQ(second->DoubleValue("v", 0), 2.0);
	delete tin;
}

TEST(G3DVTKShapePropertyTest, VoxelPropertyOnCuboid) {
	g3dvtk::ObjectFactory factory;
	geo3dml::CuboidVolume* volume = factory.NewCuboidVolume();
	for (int i = 0; i < 8; ++i) {
		volume->AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	volume->AppendCuboid(0, 1, 2, 3, 4, 5, 6, 7);
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field field;
	field.Name("porosity").DataType(geo3dml::Field::Double);
	property->CheckOrAddFieldAndFillDefaultValues(field, 1, 0.0);
	property->DoubleValue("porosity", 0, 0.125);
	volume->SetProperty(property, geo3dml::ShapeProperty::Voxel);
	EXPECT_EQ(volume->GetProperty(geo3dml::ShapeProperty::Voxel), property);
	EXPECT_DOUBLE_EQ(property->DoubleValue("porosity", 0), 0.125);
	delete volume;
}