#include <gtest/gtest.h>
#include <geo3dml/Matrix3x3.h>
#include <geo3dml/Matrix4x4.h>

TEST(Matrix3x3Test, DefaultIsIdentity) {
	geo3dml::Matrix3x3 m;
	for (int row = 1; row <= 3; ++row) {
		for (int col = 1; col <= 3; ++col) {
			EXPECT_DOUBLE_EQ(m.Element(row, col), row == col ? 1.0 : 0.0);
		}
	}
	EXPECT_DOUBLE_EQ(m.Determinant(), 1.0);
}

TEST(Matrix3x3Test, ElementAccess) {
	geo3dml::Matrix3x3 m;
	m.Element(1, 2, 5.5).Element(3, 1, -2.0);
	EXPECT_DOUBLE_EQ(m.Element(1, 2), 5.5);
	EXPECT_DOUBLE_EQ(m.Element(3, 1), -2.0);
	EXPECT_DOUBLE_EQ(m.Element(0, 1), 0.0);
	EXPECT_DOUBLE_EQ(m.Element(1, 4), 0.0);
	m.Element(4, 4, 9.0);
	EXPECT_DOUBLE_EQ(m.Element(4, 4), 0.0);
}

TEST(Matrix3x3Test, IdentifyResets) {
	geo3dml::Matrix3x3 m;
	m.Element(1, 2, 5.5).Element(2, 3, 7.0);
	m.Identify();
	EXPECT_DOUBLE_EQ(m.Element(1, 2), 0.0);
	EXPECT_DOUBLE_EQ(m.Element(2, 3), 0.0);
	EXPECT_DOUBLE_EQ(m.Element(2, 2), 1.0);
}

TEST(Matrix3x3Test, Determinant) {
	geo3dml::Matrix3x3 m;
	m.Element(1, 1, 1).Element(1, 2, 2).Element(1, 3, 3);
	m.Element(2, 1, 4).Element(2, 2, 5).Element(2, 3, 6);
	m.Element(3, 1, 7).Element(3, 2, 8).Element(3, 3, 10);
	EXPECT_DOUBLE_EQ(m.Determinant(), -3.0);

	geo3dml::Matrix3x3 diagonal;
	diagonal.Element(1, 1, 2).Element(2, 2, 3).Element(3, 3, 4);
	EXPECT_DOUBLE_EQ(diagonal.Determinant(), 24.0);

	geo3dml::Matrix3x3 singular;
	singular.Element(1, 1, 1).Element(1, 2, 2).Element(1, 3, 3);
	singular.Element(2, 1, 2).Element(2, 2, 4).Element(2, 3, 6);
	singular.Element(3, 1, 1).Element(3, 2, 1).Element(3, 3, 1);
	EXPECT_DOUBLE_EQ(singular.Determinant(), 0.0);
}

TEST(Matrix3x3Test, CopyAndAssign) {
	geo3dml::Matrix3x3 m;
	m.Element(1, 2, 5.5).Element(3, 1, -2.0);
	geo3dml::Matrix3x3 copy(m);
	EXPECT_DOUBLE_EQ(copy.Element(1, 2), 5.5);
	EXPECT_DOUBLE_EQ(copy.Element(3, 1), -2.0);
	geo3dml::Matrix3x3 assigned;
	assigned = m;
	EXPECT_DOUBLE_EQ(assigned.Element(1, 2), 5.5);
	assigned = assigned;
	EXPECT_DOUBLE_EQ(assigned.Element(3, 1), -2.0);
}

TEST(Matrix4x4Test, Identify) {
	geo3dml::Matrix4x4 m;
	m.Identify();
	for (int row = 1; row <= 4; ++row) {
		for (int col = 1; col <= 4; ++col) {
			EXPECT_DOUBLE_EQ(m.Element(row, col), row == col ? 1.0 : 0.0);
		}
	}
	EXPECT_DOUBLE_EQ(m.Determinant(), 1.0);
}

TEST(Matrix4x4Test, ElementAccess) {
	geo3dml::Matrix4x4 m;
	m.Identify();
	m.Element(1, 4, 10.0).Element(2, 4, 20.0).Element(3, 4, 30.0);
	EXPECT_DOUBLE_EQ(m.Element(1, 4), 10.0);
	EXPECT_DOUBLE_EQ(m.Element(2, 4), 20.0);
	EXPECT_DOUBLE_EQ(m.Element(3, 4), 30.0);
	EXPECT_DOUBLE_EQ(m.Element(0, 1), 0.0);
	EXPECT_DOUBLE_EQ(m.Element(5, 1), 0.0);
}

TEST(Matrix4x4Test, Determinant) {
	geo3dml::Matrix4x4 diagonal;
	diagonal.Identify();
	diagonal.Element(1, 1, 2).Element(2, 2, 3).Element(3, 3, 4).Element(4, 4, 5);
	EXPECT_DOUBLE_EQ(diagonal.Determinant(), 120.0);

	geo3dml::Matrix4x4 block;
	block.Identify();
	block.Element(1, 1, 1).Element(1, 2, 2).Element(2, 1, 3).Element(2, 2, 4);
	block.Element(3, 3, 2).Element(4, 4, 3);
	EXPECT_DOUBLE_EQ(block.Determinant(), -12.0);

	geo3dml::Matrix4x4 translation;
	translation.Identify();
	translation.Element(1, 4, 100).Element(2, 4, -200).Element(3, 4, 300);
	EXPECT_DOUBLE_EQ(translation.Determinant(), 1.0);
}

TEST(Matrix4x4Test, CopyAndAssign) {
	geo3dml::Matrix4x4 m;
	m.Identify();
	m.Element(1, 4, 10.0);
	geo3dml::Matrix4x4 copy(m);
	EXPECT_DOUBLE_EQ(copy.Element(1, 4), 10.0);
	geo3dml::Matrix4x4 assigned;
	assigned = m;
	EXPECT_DOUBLE_EQ(assigned.Element(1, 4), 10.0);
	assigned = assigned;
	EXPECT_DOUBLE_EQ(assigned.Element(1, 4), 10.0);
}