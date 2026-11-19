#include <gtest/gtest.h>
#include <geo3dml/Utils.h>
#include <geo3dml/Color.h>

TEST(UtilsTest, IsiEqual) {
	EXPECT_TRUE(geo3dml::IsiEqual("ABC", "abc"));
	EXPECT_TRUE(geo3dml::IsiEqual("Geo3DModel", "geo3dmodel"));
	EXPECT_TRUE(geo3dml::IsiEqual("", ""));
	EXPECT_FALSE(geo3dml::IsiEqual("abc", "abd"));
	EXPECT_FALSE(geo3dml::IsiEqual("abc", "ab"));
}

TEST(UtilsTest, IsTrue) {
	EXPECT_TRUE(geo3dml::IsTrue("1"));
	EXPECT_TRUE(geo3dml::IsTrue("true"));
	EXPECT_TRUE(geo3dml::IsTrue("TRUE"));
	EXPECT_TRUE(geo3dml::IsTrue("yes"));
	EXPECT_TRUE(geo3dml::IsTrue("t"));
	EXPECT_TRUE(geo3dml::IsTrue("y"));
	EXPECT_FALSE(geo3dml::IsTrue("0"));
	EXPECT_FALSE(geo3dml::IsTrue("false"));
	EXPECT_FALSE(geo3dml::IsTrue("no"));
	EXPECT_FALSE(geo3dml::IsTrue(""));
}

TEST(UtilsTest, IsZero) {
	EXPECT_TRUE(geo3dml::IsZero(0.0));
	EXPECT_FALSE(geo3dml::IsZero(1.0));
	EXPECT_FALSE(geo3dml::IsZero(-1.0));
}

TEST(ColorTest, UnsignedCharConstruction) {
	geo3dml::Color color(static_cast<unsigned char>(10), static_cast<unsigned char>(20),
		static_cast<unsigned char>(30), static_cast<unsigned char>(40));
	EXPECT_EQ(color.r(), 10);
	EXPECT_EQ(color.g(), 20);
	EXPECT_EQ(color.b(), 30);
	EXPECT_EQ(color.a(), 40);
	EXPECT_DOUBLE_EQ(color.R(), 10.0 / 255.0);
	EXPECT_DOUBLE_EQ(color.G(), 20.0 / 255.0);
	EXPECT_DOUBLE_EQ(color.B(), 30.0 / 255.0);
	EXPECT_DOUBLE_EQ(color.A(), 40.0 / 255.0);
}

TEST(ColorTest, DoubleConstruction) {
	geo3dml::Color color(0.5, 0.25, 0.125, 1.0);
	EXPECT_EQ(color.r(), 128);
	EXPECT_EQ(color.g(), 64);
	EXPECT_EQ(color.b(), 32);
	EXPECT_EQ(color.a(), 255);
	EXPECT_DOUBLE_EQ(color.R(), 128.0 / 255.0);
	geo3dml::Color white(1.0, 1.0, 1.0);
	EXPECT_EQ(white.r(), 255);
	EXPECT_EQ(white.g(), 255);
	EXPECT_EQ(white.b(), 255);
	EXPECT_EQ(white.a(), 255);
}

TEST(ColorTest, UnsignedCharSetters) {
	geo3dml::Color color;
	color.SetR(static_cast<unsigned char>(255)).SetG(static_cast<unsigned char>(128))
		.SetB(static_cast<unsigned char>(0)).SetA(static_cast<unsigned char>(64));
	EXPECT_EQ(color.r(), 255);
	EXPECT_EQ(color.g(), 128);
	EXPECT_EQ(color.b(), 0);
	EXPECT_EQ(color.a(), 64);
}

TEST(ColorTest, DoubleSettersInRange) {
	geo3dml::Color color;
	color.SetR(1.0).SetG(0.0).SetB(0.5).SetA(1.0);
	EXPECT_EQ(color.r(), 255);
	EXPECT_EQ(color.g(), 0);
	EXPECT_EQ(color.b(), 128);
	EXPECT_EQ(color.a(), 255);
}

TEST(ColorTest, DoubleSettersClampOutOfRange) {
	geo3dml::Color color;
	color.SetR(2.0).SetG(-0.5).SetB(1.5).SetA(-1.0);
	EXPECT_EQ(color.r(), 255);
	EXPECT_EQ(color.g(), 0);
	EXPECT_EQ(color.b(), 255);
	EXPECT_EQ(color.a(), 0);
}

TEST(ColorTest, HighComponentsPackWithoutOverflow) {
	geo3dml::Color color(static_cast<unsigned char>(255), static_cast<unsigned char>(255),
		static_cast<unsigned char>(255), static_cast<unsigned char>(255));
	EXPECT_EQ(color.r(), 255);
	EXPECT_EQ(color.g(), 255);
	EXPECT_EQ(color.b(), 255);
	EXPECT_EQ(color.a(), 255);
	color.SetR(static_cast<unsigned char>(128)).SetG(static_cast<unsigned char>(1));
	EXPECT_EQ(color.r(), 128);
	EXPECT_EQ(color.g(), 1);
	EXPECT_EQ(color.b(), 255);
	EXPECT_EQ(color.a(), 255);
}