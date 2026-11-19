#include <gtest/gtest.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/RectifiedGrid.h>

TEST(RectifiedGridTest, AxisAlignedTransform) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(
		geo3dml::Point3D(10, 20, 30), 1.0, 2.0, 3.0, 2, 3, 4);
	ASSERT_NE(grid, nullptr);
	geo3dml::Matrix4x4 t = grid->ComputeTransformMatrix();
	EXPECT_DOUBLE_EQ(t.Element(1, 1), 1.0);
	EXPECT_DOUBLE_EQ(t.Element(2, 2), 2.0);
	EXPECT_DOUBLE_EQ(t.Element(3, 3), 3.0);
	EXPECT_DOUBLE_EQ(t.Element(4, 4), 1.0);
	EXPECT_DOUBLE_EQ(t.Element(1, 2), 0.0);
	EXPECT_DOUBLE_EQ(t.Element(2, 1), 0.0);
	EXPECT_DOUBLE_EQ(t.Element(1, 4), 10.0);
	EXPECT_DOUBLE_EQ(t.Element(2, 4), 20.0);
	EXPECT_DOUBLE_EQ(t.Element(3, 4), 30.0);
	delete grid;
}

TEST(RectifiedGridTest, RotatedTransform) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(
		geo3dml::Point3D(1, 2, 3),
		geo3dml::Vector3D(0, 2, 0), geo3dml::Vector3D(-3, 0, 0), geo3dml::Vector3D(0, 0, 4),
		1, 1, 1);
	ASSERT_NE(grid, nullptr);
	geo3dml::Matrix4x4 t = grid->ComputeTransformMatrix();
	EXPECT_DOUBLE_EQ(t.Element(1, 1), 0.0);
	EXPECT_DOUBLE_EQ(t.Element(2, 1), 2.0);
	EXPECT_DOUBLE_EQ(t.Element(3, 1), 0.0);
	EXPECT_DOUBLE_EQ(t.Element(1, 2), -3.0);
	EXPECT_DOUBLE_EQ(t.Element(2, 2), 0.0);
	EXPECT_DOUBLE_EQ(t.Element(3, 3), 4.0);
	EXPECT_DOUBLE_EQ(t.Element(1, 4), 1.0);
	EXPECT_DOUBLE_EQ(t.Element(2, 4), 2.0);
	EXPECT_DOUBLE_EQ(t.Element(3, 4), 3.0);
	EXPECT_DOUBLE_EQ(t.Element(4, 4), 1.0);
	delete grid;
}

TEST(RectifiedGridTest, NonZeroLowCornerShiftsTranslation) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(
		geo3dml::Point3D(10, 20, 30), 1.0, 2.0, 3.0, 3, 3, 3, 1, 1, 1);
	ASSERT_NE(grid, nullptr);
	geo3dml::Matrix4x4 t = grid->ComputeTransformMatrix();
	EXPECT_DOUBLE_EQ(t.Element(1, 4), 11.0);
	EXPECT_DOUBLE_EQ(t.Element(2, 4), 22.0);
	EXPECT_DOUBLE_EQ(t.Element(3, 4), 33.0);
	int lowI = 0, lowJ = 0, lowK = 0, highI = 0, highJ = 0, highK = 0;
	grid->GetCellRange(lowI, lowJ, lowK, highI, highJ, highK);
	EXPECT_EQ(lowI, 1);
	EXPECT_EQ(lowJ, 1);
	EXPECT_EQ(lowK, 1);
	EXPECT_EQ(highI, 3);
	EXPECT_EQ(highJ, 3);
	EXPECT_EQ(highK, 3);
	delete grid;
}

TEST(RectifiedGridTest, AxisAlignedBoundingRectangle) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(
		geo3dml::Point3D(10, 20, 30), 1.0, 2.0, 3.0, 2, 3, 4);
	ASSERT_NE(grid, nullptr);
	geo3dml::Box3D box = grid->GetMinimumBoundingRectangle();
	EXPECT_TRUE(box.IsValid());
	EXPECT_DOUBLE_EQ(box.min.x, 10.0);
	EXPECT_DOUBLE_EQ(box.min.y, 20.0);
	EXPECT_DOUBLE_EQ(box.min.z, 30.0);
	EXPECT_DOUBLE_EQ(box.max.x, 13.0);
	EXPECT_DOUBLE_EQ(box.max.y, 28.0);
	EXPECT_DOUBLE_EQ(box.max.z, 45.0);
	delete grid;
}

TEST(RectifiedGridTest, Accessors) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Point3D origin(1, 2, 3);
	geo3dml::Vector3D vecI(2, 0, 0), vecJ(0, 3, 0), vecK(0, 0, 4);
	geo3dml::RectifiedGrid* grid = factory.NewRectifiedGrid(origin, vecI, vecJ, vecK, 1, 2, 3);
	ASSERT_NE(grid, nullptr);
	EXPECT_DOUBLE_EQ(grid->Origin().x, 1.0);
	EXPECT_DOUBLE_EQ(grid->Origin().y, 2.0);
	EXPECT_DOUBLE_EQ(grid->Origin().z, 3.0);
	EXPECT_DOUBLE_EQ(grid->AxisI().X(), 2.0);
	EXPECT_DOUBLE_EQ(grid->AxisJ().Y(), 3.0);
	EXPECT_DOUBLE_EQ(grid->AxisK().Z(), 4.0);
	delete grid;
}