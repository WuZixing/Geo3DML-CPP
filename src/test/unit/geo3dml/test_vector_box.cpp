#include <gtest/gtest.h>
#include <geo3dml/Vector3D.h>
#include <geo3dml/Point3D.h>
#include <geo3dml/Box3D.h>

TEST(Vector3DTest, ConstructionAndAccess) {
	geo3dml::Vector3D zero;
	EXPECT_DOUBLE_EQ(zero.X(), 0.0);
	EXPECT_DOUBLE_EQ(zero.Y(), 0.0);
	EXPECT_DOUBLE_EQ(zero.Z(), 0.0);
	geo3dml::Vector3D v(1.5, -2.5, 3.5);
	EXPECT_DOUBLE_EQ(v.X(), 1.5);
	EXPECT_DOUBLE_EQ(v.Y(), -2.5);
	EXPECT_DOUBLE_EQ(v.Z(), 3.5);
	v.X(10).Y(20).Z(30);
	EXPECT_DOUBLE_EQ(v.X(), 10.0);
	EXPECT_DOUBLE_EQ(v.Y(), 20.0);
	EXPECT_DOUBLE_EQ(v.Z(), 30.0);
}

TEST(Vector3DTest, Length) {
	geo3dml::Vector3D v(3, 4, 0);
	EXPECT_DOUBLE_EQ(v.LengthSquared(), 25.0);
	EXPECT_DOUBLE_EQ(v.Length(), 5.0);
	geo3dml::Vector3D zero;
	EXPECT_DOUBLE_EQ(zero.Length(), 0.0);
}

TEST(Vector3DTest, UnitVector) {
	geo3dml::Vector3D v(0, 0, 5);
	geo3dml::Vector3D unit = v.UnitVector();
	EXPECT_DOUBLE_EQ(unit.X(), 0.0);
	EXPECT_DOUBLE_EQ(unit.Y(), 0.0);
	EXPECT_DOUBLE_EQ(unit.Z(), 1.0);
	geo3dml::Vector3D diagonal(3, 4, 0);
	geo3dml::Vector3D diagonalUnit = diagonal.UnitVector();
	EXPECT_DOUBLE_EQ(diagonalUnit.X(), 0.6);
	EXPECT_DOUBLE_EQ(diagonalUnit.Y(), 0.8);
	EXPECT_DOUBLE_EQ(diagonalUnit.Z(), 0.0);
	EXPECT_DOUBLE_EQ(diagonalUnit.Length(), 1.0);
}

TEST(Vector3DTest, CopyAndAssign) {
	geo3dml::Vector3D v(1, 2, 3);
	geo3dml::Vector3D copy(v);
	EXPECT_DOUBLE_EQ(copy.X(), 1.0);
	geo3dml::Vector3D assigned;
	assigned = v;
	EXPECT_DOUBLE_EQ(assigned.Z(), 3.0);
	assigned = assigned;
	EXPECT_DOUBLE_EQ(assigned.Y(), 2.0);
}

TEST(Point3DTest, PlusVector) {
	geo3dml::Point3D pt(1, 2, 3);
	geo3dml::Vector3D v(10, 20, 30);
	geo3dml::Point3D moved = pt + v;
	EXPECT_DOUBLE_EQ(moved.x, 11.0);
	EXPECT_DOUBLE_EQ(moved.y, 22.0);
	EXPECT_DOUBLE_EQ(moved.z, 33.0);
}

TEST(Box3DTest, DefaultIsEmpty) {
	geo3dml::Box3D box;
	EXPECT_TRUE(box.IsEmpty());
	EXPECT_FALSE(box.IsValid());
}

TEST(Box3DTest, ExtendWithPoint) {
	geo3dml::Box3D box;
	box.ExtendWith(geo3dml::Point3D(1, 2, 3));
	EXPECT_FALSE(box.IsEmpty());
	EXPECT_DOUBLE_EQ(box.min.x, 1.0);
	EXPECT_DOUBLE_EQ(box.max.z, 3.0);
	box.ExtendWith(geo3dml::Point3D(-1, 5, 0));
	EXPECT_DOUBLE_EQ(box.min.x, -1.0);
	EXPECT_DOUBLE_EQ(box.min.y, 2.0);
	EXPECT_DOUBLE_EQ(box.min.z, 0.0);
	EXPECT_DOUBLE_EQ(box.max.x, 1.0);
	EXPECT_DOUBLE_EQ(box.max.y, 5.0);
	EXPECT_DOUBLE_EQ(box.max.z, 3.0);
	geo3dml::Point3D extent = box.Extent();
	EXPECT_DOUBLE_EQ(extent.x, 2.0);
	EXPECT_DOUBLE_EQ(extent.y, 3.0);
	EXPECT_DOUBLE_EQ(extent.z, 3.0);
}

TEST(Box3DTest, UnionWith) {
	geo3dml::Box3D a(geo3dml::Point3D(0, 0, 0), geo3dml::Point3D(1, 1, 1));
	geo3dml::Box3D b(geo3dml::Point3D(-1, 2, -2), geo3dml::Point3D(3, 4, 5));
	a.UnionWith(b);
	EXPECT_DOUBLE_EQ(a.min.x, -1.0);
	EXPECT_DOUBLE_EQ(a.min.y, 0.0);
	EXPECT_DOUBLE_EQ(a.min.z, -2.0);
	EXPECT_DOUBLE_EQ(a.max.x, 3.0);
	EXPECT_DOUBLE_EQ(a.max.y, 4.0);
	EXPECT_DOUBLE_EQ(a.max.z, 5.0);
	geo3dml::Box3D empty;
	a.UnionWith(empty);
	EXPECT_DOUBLE_EQ(a.min.x, -1.0);
	empty.UnionWith(b);
	EXPECT_DOUBLE_EQ(empty.min.x, -1.0);
	EXPECT_DOUBLE_EQ(empty.max.z, 5.0);
}