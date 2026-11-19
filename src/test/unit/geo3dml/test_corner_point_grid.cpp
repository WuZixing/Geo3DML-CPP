#include <gtest/gtest.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/CornerPointGrid.h>

namespace {
	void FillPillars(geo3dml::CornerPointGrid* grid, int dimI, int dimJ) {
		for (int j = 0; j <= dimJ; ++j) {
			for (int i = 0; i <= dimI; ++i) {
				double head[3] = { static_cast<double>(i), static_cast<double>(j), 0.0 };
				double tail[3] = { static_cast<double>(i), static_cast<double>(j), 1.0 };
				grid->AddNextPillar(head, tail);
			}
		}
	}

	void ExpectPillarAt(const geo3dml::CornerPointGrid* grid, int i, int j) {
		double head[3] = { -1, -1, -1 };
		double tail[3] = { -1, -1, -1 };
		grid->GetPillarAt(i, j, head, tail);
		EXPECT_DOUBLE_EQ(head[0], i);
		EXPECT_DOUBLE_EQ(head[1], j);
		EXPECT_DOUBLE_EQ(head[2], 0.0);
		EXPECT_DOUBLE_EQ(tail[0], i);
		EXPECT_DOUBLE_EQ(tail[1], j);
		EXPECT_DOUBLE_EQ(tail[2], 1.0);
	}
}

TEST(CornerPointGridTest, Dimensions) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid(3, 4, 2);
	ASSERT_NE(grid, nullptr);
	int dimI = 0, dimJ = 0, dimK = 0;
	grid->GetDimensions(dimI, dimJ, dimK);
	EXPECT_EQ(dimI, 3);
	EXPECT_EQ(dimJ, 4);
	EXPECT_EQ(dimK, 2);
	delete grid;
}

TEST(CornerPointGridTest, InitRejectsInvalidDimensions) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid();
	ASSERT_NE(grid, nullptr);
	EXPECT_FALSE(grid->Init(0, 1, 1));
	EXPECT_FALSE(grid->Init(1, -1, 1));
	EXPECT_FALSE(grid->Init(1, 1, 0));
	EXPECT_TRUE(grid->Init(2, 2, 1));
	delete grid;
}

TEST(CornerPointGridTest, PillarIndexSmallGrid) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid(2, 2, 1);
	ASSERT_NE(grid, nullptr);
	FillPillars(grid, 2, 2);
	for (int j = 0; j <= 2; ++j) {
		for (int i = 0; i <= 2; ++i) {
			ExpectPillarAt(grid, i, j);
		}
	}
	delete grid;
}

TEST(CornerPointGridTest, PillarIndexNonSquareGrid) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid(3, 4, 2);
	ASSERT_NE(grid, nullptr);
	FillPillars(grid, 3, 4);
	for (int j = 0; j <= 4; ++j) {
		for (int i = 0; i <= 3; ++i) {
			ExpectPillarAt(grid, i, j);
		}
	}
	delete grid;
}

TEST(CornerPointGridTest, CellRoundTrip) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid(2, 2, 1);
	ASSERT_NE(grid, nullptr);
	FillPillars(grid, 2, 2);
	double corners[8][3];
	for (int c = 0; c < 8; ++c) {
		corners[c][0] = c + 0.1;
		corners[c][1] = c + 0.2;
		corners[c][2] = c + 0.3;
	}
	grid->AddNextCell(1, 1, 0,
		corners[0], corners[1], corners[2], corners[3],
		corners[4], corners[5], corners[6], corners[7], true);
	double actual[8][3] = { { 0 } };
	bool isValid = false;
	grid->GetCellAt(1, 1, 0,
		actual[0], actual[1], actual[2], actual[3],
		actual[4], actual[5], actual[6], actual[7], isValid);
	EXPECT_TRUE(isValid);
	for (int c = 0; c < 8; ++c) {
		EXPECT_DOUBLE_EQ(actual[c][0], corners[c][0]);
		EXPECT_DOUBLE_EQ(actual[c][1], corners[c][1]);
		EXPECT_DOUBLE_EQ(actual[c][2], corners[c][2]);
	}
	grid->SetCellValidation(1, 1, 0, false);
	grid->GetCellAt(1, 1, 0,
		actual[0], actual[1], actual[2], actual[3],
		actual[4], actual[5], actual[6], actual[7], isValid);
	EXPECT_FALSE(isValid);
	delete grid;
}