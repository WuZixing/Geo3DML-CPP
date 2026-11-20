#include <gtest/gtest.h>
#include <g3dvtk/ColorMap.h>
#include <g3dvtk/ContinuousAttributeColorTransfer.h>
#include <g3dvtk/DiscreteAttributeColorTransfer.h>
#include <memory>

TEST(G3DVTKColorTest, DefaultMapBasics) {
	std::unique_ptr<g3dvtk::ColorMap> colorMap(g3dvtk::ColorMap::NewDefaultMap());
	ASSERT_NE(colorMap, nullptr);
	ASSERT_GT(colorMap->Size(), 1);
	EXPECT_FALSE(colorMap->Name().empty());
	unsigned char r0 = 0, g0 = 0, b0 = 0;
	unsigned char rLast = 0, gLast = 0, bLast = 0;
	colorMap->ColorAt(0, r0, g0, b0);
	colorMap->ColorAt(colorMap->Size() - 1, rLast, gLast, bLast);
	unsigned char rUnder = 0, gUnder = 0, bUnder = 0;
	unsigned char rOver = 0, gOver = 0, bOver = 0;
	colorMap->ColorAt(-1, rUnder, gUnder, bUnder);
	colorMap->ColorAt(colorMap->Size(), rOver, gOver, bOver);
	EXPECT_EQ(rUnder, r0);
	EXPECT_EQ(gUnder, g0);
	EXPECT_EQ(bUnder, b0);
	EXPECT_EQ(rOver, rLast);
	EXPECT_EQ(gOver, gLast);
	EXPECT_EQ(bOver, bLast);
}

TEST(G3DVTKColorTest, ContinuousTransferEndpoints) {
	std::unique_ptr<g3dvtk::ColorMap> colorMap(g3dvtk::ColorMap::NewDefaultMap());
	g3dvtk::ContinuousAttributeColorTransfer transfer;
	transfer.SetAttributeRange(0, 10);
	unsigned char rMin = 0, gMin = 0, bMin = 0;
	unsigned char rMax = 0, gMax = 0, bMax = 0;
	transfer.PickUpColor(0, rMin, gMin, bMin);
	transfer.PickUpColor(10, rMax, gMax, bMax);
	unsigned char r0 = 0, g0 = 0, b0 = 0;
	unsigned char rLast = 0, gLast = 0, bLast = 0;
	colorMap->ColorAt(0, r0, g0, b0);
	colorMap->ColorAt(colorMap->Size() - 1, rLast, gLast, bLast);
	EXPECT_EQ(rMin, r0);
	EXPECT_EQ(gMin, g0);
	EXPECT_EQ(bMin, b0);
	EXPECT_EQ(rMax, rLast);
	EXPECT_EQ(gMax, gLast);
	EXPECT_EQ(bMax, bLast);
	double rd = 0, gd = 0, bd = 0;
	transfer.PickUpColor(0, rd, gd, bd);
	EXPECT_NEAR(rd, r0 / 255.0, 1e-6);
}

TEST(G3DVTKColorTest, DiscreteTransferRequiresCompile) {
	g3dvtk::DiscreteAttributeColorTransfer transfer;
	transfer.InsertAttribute("a");
	transfer.InsertAttribute("b");
	transfer.InsertAttribute("c");
	unsigned char r = 0, g = 0, b = 0;
	EXPECT_FALSE(transfer.PickUpColor("a", r, g, b));
	transfer.Compile();
	EXPECT_TRUE(transfer.PickUpColor("a", r, g, b));
	unsigned char rA = r, gA = g, bA = b;
	EXPECT_TRUE(transfer.PickUpColor("c", r, g, b));
	EXPECT_TRUE(rA != r || gA != g || bA != b);
	EXPECT_FALSE(transfer.PickUpColor("unknown", r, g, b));
}

TEST(G3DVTKColorTest, DiscreteTransferIntegerAttributes) {
	g3dvtk::DiscreteAttributeColorTransfer transfer;
	transfer.InsertAttribute(1);
	transfer.InsertAttribute(2);
	transfer.Compile();
	unsigned char r1 = 0, g1 = 0, b1 = 0;
	unsigned char r2 = 0, g2 = 0, b2 = 0;
	EXPECT_TRUE(transfer.PickUpColor(1, r1, g1, b1));
	EXPECT_TRUE(transfer.PickUpColor(2, r2, g2, b2));
	EXPECT_TRUE(r1 != r2 || g1 != g2 || b1 != b2);
	EXPECT_FALSE(transfer.PickUpColor(3, r1, g1, b1));
	double rd = 0, gd = 0, bd = 0;
	EXPECT_TRUE(transfer.PickUpColor(1, rd, gd, bd));
	EXPECT_NEAR(rd, r1 / 255.0, 1e-6);
}