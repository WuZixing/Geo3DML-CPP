#include <gtest/gtest.h>
#include <g3dvtk/ColorMapViridis.h>
#include <g3dvtk/ColorMapPlasma.h>
#include <g3dvtk/ColorMapCoolToWarm.h>
#include <g3dvtk/MultiLineString.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/LineString.h>

TEST(G3DVTKCleanupTest, TableColorMaps) {
	g3dvtk::ColorMapViridis viridis;
	EXPECT_EQ(viridis.Name(), "Viridis");
	EXPECT_EQ(viridis.Size(), 1024);
	unsigned char r = 0, g = 0, b = 0;
	viridis.ColorAt(0, r, g, b);
	EXPECT_EQ(r, 72);
	EXPECT_EQ(g, 0);
	EXPECT_EQ(b, 84);
	unsigned char rLow = 0, gLow = 0, bLow = 0;
	unsigned char rHigh = 0, gHigh = 0, bHigh = 0;
	viridis.ColorAt(-5, rLow, gLow, bLow);
	viridis.ColorAt(5000, rHigh, gHigh, bHigh);
	EXPECT_EQ(rLow, r);
	EXPECT_EQ(gLow, g);
	EXPECT_EQ(bLow, b);
	viridis.ColorAt(1023, rHigh, gHigh, bHigh);
	EXPECT_EQ(rHigh, 243);
	EXPECT_EQ(gHigh, 233);
	EXPECT_EQ(bHigh, 28);
	double rd = 0, gd = 0, bd = 0;
	viridis.ColorAt(0, rd, gd, bd);
	EXPECT_DOUBLE_EQ(rd, 72.0 / 255.0);

	g3dvtk::ColorMapPlasma plasma;
	EXPECT_EQ(plasma.Name(), "Plasma");
	EXPECT_EQ(plasma.Size(), 1024);
	plasma.ColorAt(0, r, g, b);
	EXPECT_EQ(r, 47);
	EXPECT_EQ(g, 0);
	EXPECT_EQ(b, 135);

	g3dvtk::ColorMapCoolToWarm coolToWarm;
	EXPECT_EQ(coolToWarm.Name(), "Cool To Warm");
	EXPECT_EQ(coolToWarm.Size(), 1024);
	coolToWarm.ColorAt(0, r, g, b);
	EXPECT_EQ(r, 85);
	EXPECT_EQ(g, 72);
	EXPECT_EQ(b, 193);
}

TEST(G3DVTKCleanupTest, RandomColorDoesNotCrash) {
	g3dvtk::ColorMapViridis viridis;
	unsigned char r = 0, g = 0, b = 0;
	for (int i = 0; i < 100; ++i) {
		viridis.RandomColor(r, g, b);
	}
	double rd = 0, gd = 0, bd = 0;
	for (int i = 0; i < 100; ++i) {
		viridis.RandomColor(rd, gd, bd);
		EXPECT_GE(rd, 0.0);
		EXPECT_LE(rd, 1.0);
	}
}

TEST(G3DVTKCleanupTest, MultiLineStringRejectsNullAndDegenerate) {
	g3dvtk::MultiLineString multiLine;
	EXPECT_EQ(multiLine.AddLineString(nullptr), -1);
	geo3dml::DefaultObjectFactory factory;
	geo3dml::LineString* degenerate = factory.NewLineString();
	degenerate->AddVertex(0, 0, 0);
	EXPECT_EQ(multiLine.AddLineString(degenerate), -1);
	delete degenerate;
	EXPECT_EQ(multiLine.GetLineStringCount(), 0);
	geo3dml::LineString* valid = factory.NewLineString();
	valid->AddVertex(0, 0, 0);
	valid->AddVertex(1, 1, 1);
	EXPECT_GE(multiLine.AddLineString(valid), 0);
	delete valid;
	EXPECT_EQ(multiLine.GetLineStringCount(), 1);
	EXPECT_EQ(multiLine.GetVertexCountOfLineString(0), 2);
}