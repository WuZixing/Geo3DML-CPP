#include <gtest/gtest.h>
#include <g3dvtk/ObjectFactory.h>
#include <g3dvtk/TIN.h>
#include <g3dvtk/MultiTIN.h>
#include <g3dvtk/CuboidVolume.h>
#include <g3dvtk/TetrahedronVolume.h>
#include <g3dvtk/TriangularPrismVolume.h>
#include <g3dvtk/TruncatedRegularGrid.h>
#include <g3dvtk/CornerPointGrid.h>
#include <g3dvtk/Annotation.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <vtkPolyData.h>
#include <vtkUnstructuredGrid.h>

TEST(G3DVTKGeometryTest, TINConstructionAndInvalidIndices) {
	g3dvtk::TIN tin;
	tin.AppendVertex(0, 0, 0);
	tin.AppendVertex(1, 0, 0);
	tin.AppendVertex(0, 1, 0);
	tin.AppendVertex(1, 1, 0.5);
	tin.AppendTriangle(0, 1, 2);
	tin.AppendTriangle(1, 3, 2);
	EXPECT_EQ(tin.GetVertexCount(), 4);
	EXPECT_EQ(tin.GetTriangleCount(), 2);
	ASSERT_NE(tin.GetPolyData(), nullptr);
	EXPECT_EQ(tin.GetPolyData()->GetNumberOfPoints(), 4);
	EXPECT_EQ(tin.GetPolyData()->GetNumberOfPolys(), 2);
	int v1 = -1, v2 = -1, v3 = -1;
	tin.GetTriangleAt(0, v1, v2, v3);
	EXPECT_EQ(v1, 0);
	EXPECT_EQ(v2, 1);
	EXPECT_EQ(v3, 2);
	tin.AppendTriangle(0, 1, 99);
	tin.AppendTriangle(-1, 0, 1);
	EXPECT_EQ(tin.GetTriangleCount(), 2);
	tin.GetTriangleAt(5, v1, v2, v3);
	EXPECT_EQ(v1, 0);
}

TEST(G3DVTKGeometryTest, MultiTINSkipsInvalidTriangles) {
	geo3dml::DefaultObjectFactory defaultFactory;
	geo3dml::TIN* source = defaultFactory.NewTIN();
	source->AppendVertex(0, 0, 0);
	source->AppendVertex(1, 0, 0);
	source->AppendVertex(0, 1, 0);
	source->AppendTriangle(0, 1, 2);
	source->AppendTriangle(0, 1, 5);
	g3dvtk::MultiTIN multiTIN;
	int index = multiTIN.AddTIN(source);
	delete source;
	ASSERT_EQ(index, 0);
	EXPECT_EQ(multiTIN.GetTINCount(), 1);
	EXPECT_EQ(multiTIN.GetVertexCountOfTIN(0), 3);
	EXPECT_EQ(multiTIN.GetTriangleCountOfTIN(0), 1);
	int v1 = -1, v2 = -1, v3 = -1;
	multiTIN.GetTriangleOfTIN(0, 0, v1, v2, v3);
	EXPECT_EQ(v1, 0);
	EXPECT_EQ(v2, 1);
	EXPECT_EQ(v3, 2);
	EXPECT_EQ(multiTIN.GetVertexCountOfTIN(5), 0);
	EXPECT_EQ(multiTIN.GetTriangleCountOfTIN(-1), 0);
}

TEST(G3DVTKGeometryTest, CuboidValidation) {
	g3dvtk::CuboidVolume volume;
	for (int i = 0; i < 8; ++i) {
		volume.AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	EXPECT_GE(volume.AppendCuboid(0, 1, 2, 3, 4, 5, 6, 7), 0);
	EXPECT_EQ(volume.GetCuboidCount(), 1);
	EXPECT_EQ(volume.AppendCuboid(0, 1, 2, 3, 4, 5, 6, 99), -1);
	EXPECT_EQ(volume.AppendCuboid(-1, 1, 2, 3, 4, 5, 6, 7), -1);
	EXPECT_EQ(volume.GetCuboidCount(), 1);
	int v[8] = { 0 };
	EXPECT_TRUE(volume.GetCuboidAt(0, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]));
	EXPECT_EQ(v[7], 7);
	EXPECT_FALSE(volume.GetCuboidAt(1, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]));
	double x = 0, y = 0, z = 0;
	EXPECT_FALSE(volume.GetVertexAt(8, x, y, z));
	EXPECT_FALSE(volume.GetVertexAt(-1, x, y, z));
}

TEST(G3DVTKGeometryTest, TetrahedronValidation) {
	g3dvtk::TetrahedronVolume volume;
	volume.AppendVertex(0, 0, 0);
	volume.AppendVertex(1, 0, 0);
	volume.AppendVertex(0, 1, 0);
	volume.AppendVertex(0, 0, 1);
	EXPECT_GE(volume.AppendTetrahedron(0, 1, 2, 3), 0);
	EXPECT_EQ(volume.GetTetrahedronCount(), 1);
	EXPECT_EQ(volume.AppendTetrahedron(0, 1, 2, 9), -1);
	EXPECT_EQ(volume.GetTetrahedronCount(), 1);
	int v1 = 0, v2 = 0, v3 = 0, v4 = 0;
	EXPECT_TRUE(volume.GetTetrahedronAt(0, v1, v2, v3, v4));
	EXPECT_EQ(v4, 3);
	EXPECT_FALSE(volume.GetTetrahedronAt(1, v1, v2, v3, v4));
}

TEST(G3DVTKGeometryTest, PrismValidation) {
	g3dvtk::TriangularPrismVolume volume;
	for (int i = 0; i < 6; ++i) {
		volume.AppendVertex(i % 3, i / 3, 0);
	}
	EXPECT_GE(volume.AppendPrism(0, 1, 2, 3, 4, 5), 0);
	EXPECT_EQ(volume.GetPrismCount(), 1);
	EXPECT_EQ(volume.AppendPrism(0, 1, 2, 3, 4, 9), -1);
	EXPECT_EQ(volume.GetPrismCount(), 1);
	int t1 = 0, t2 = 0, t3 = 0, b1 = 0, b2 = 0, b3 = 0;
	EXPECT_TRUE(volume.GetPrismAt(0, t1, t2, t3, b1, b2, b3));
	EXPECT_EQ(b3, 5);
	EXPECT_FALSE(volume.GetPrismAt(1, t1, t2, t3, b1, b2, b3));
}

TEST(G3DVTKGeometryTest, TruncatedRegularGridValidation) {
	g3dvtk::TruncatedRegularGrid grid;
	for (int i = 0; i < 8; ++i) {
		grid.AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	EXPECT_GE(grid.AppendFace({ 0, 1, 2, 3 }), 0);
	EXPECT_GE(grid.AppendFace({ 4, 5, 6, 7 }), 0);
	EXPECT_GE(grid.AppendFace({ 0, 1, 5, 4 }), 0);
	EXPECT_GE(grid.AppendFace({ 1, 2, 6, 5 }), 0);
	EXPECT_GE(grid.AppendFace({ 2, 3, 7, 6 }), 0);
	EXPECT_GE(grid.AppendFace({ 3, 0, 4, 7 }), 0);
	EXPECT_EQ(grid.GetFaceCount(), 6);
	EXPECT_EQ(grid.AppendFace({ 0, 1, 99 }), -1);
	EXPECT_EQ(grid.AppendFace({ 0, 1 }), -1);
	EXPECT_EQ(grid.GetFaceCount(), 6);
	EXPECT_GE(grid.AppendCell({ 0, 1, 2, 3, 4, 5 }, 1, 2, 3), 0);
	EXPECT_EQ(grid.GetCellCount(), 1);
	EXPECT_EQ(grid.AppendCell({ 0, 1, 2, 99 }), -1);
	EXPECT_EQ(grid.AppendCell({ 0, 1, 2 }), -1);
	EXPECT_EQ(grid.GetCellCount(), 1);
	std::list<int> faces;
	int i = 0, j = 0, k = 0;
	EXPECT_TRUE(grid.GetCellAt(0, faces, i, j, k));
	EXPECT_EQ(faces.size(), 6u);
	EXPECT_EQ(i, 1);
	EXPECT_EQ(j, 2);
	EXPECT_EQ(k, 3);
	EXPECT_FALSE(grid.GetCellAt(1, faces, i, j, k));
	EXPECT_FALSE(grid.GetFaceAt(6, faces));
}

TEST(G3DVTKGeometryTest, CornerPointGridSafety) {
	g3dvtk::CornerPointGrid grid;
	int dimI = -1, dimJ = -1, dimK = -1;
	grid.GetDimensions(dimI, dimJ, dimK);
	EXPECT_EQ(dimI, 0);
	EXPECT_EQ(dimJ, 0);
	EXPECT_EQ(dimK, 0);
	double head[3] = { 0 }, tail[3] = { 0 };
	grid.GetPillarAt(0, 0, head, tail);
	double corners[8][3] = { { 0 } };
	grid.AddNextCell(0, 0, 0, corners[0], corners[1], corners[2], corners[3], corners[4], corners[5], corners[6], corners[7], true);
	EXPECT_FALSE(grid.Init(0, 1, 1));
	ASSERT_TRUE(grid.Init(1, 1, 1));
	for (int j = 0; j < 2; ++j) {
		for (int i = 0; i < 2; ++i) {
			double h[3] = { static_cast<double>(i), static_cast<double>(j), 0 };
			double t[3] = { static_cast<double>(i), static_cast<double>(j), 1 };
			grid.AddNextPillar(h, t);
		}
	}
	double cellCorners[8][3];
	for (int c = 0; c < 8; ++c) {
		cellCorners[c][0] = c % 2;
		cellCorners[c][1] = (c / 2) % 2;
		cellCorners[c][2] = c / 4;
	}
	grid.AddNextCell(0, 0, 0, cellCorners[0], cellCorners[1], cellCorners[2], cellCorners[3],
		cellCorners[4], cellCorners[5], cellCorners[6], cellCorners[7], true);
	grid.AddNextCell(5, 5, 5, cellCorners[0], cellCorners[1], cellCorners[2], cellCorners[3],
		cellCorners[4], cellCorners[5], cellCorners[6], cellCorners[7], true);
	double actual[8][3] = { { 0 } };
	bool isValid = false;
	grid.GetCellAt(0, 0, 0, actual[0], actual[1], actual[2], actual[3], actual[4], actual[5], actual[6], actual[7], isValid);
	EXPECT_TRUE(isValid);
	EXPECT_DOUBLE_EQ(actual[7][2], 1.0);
	grid.GetPillarAt(1, 1, head, tail);
	EXPECT_DOUBLE_EQ(head[0], 1.0);
	EXPECT_DOUBLE_EQ(head[1], 1.0);
	grid.GetPillarAt(9, 9, head, tail);
}

TEST(G3DVTKGeometryTest, AnnotationLabels) {
	g3dvtk::Annotation annotation;
	annotation.AddPoint(0, 0, 0);
	annotation.AddPoint(1, 1, 1);
	annotation.SetLabelOfPointAt(0, "first");
	annotation.SetLabelOfPointAt(1, "second");
	annotation.SetLabelOfPointAt(-1, "ignored");
	EXPECT_EQ(annotation.GetPointCount(), 2);
	EXPECT_EQ(annotation.GetLabelOfPointAt(0), "first");
	EXPECT_EQ(annotation.GetLabelOfPointAt(1), "second");
	EXPECT_EQ(annotation.GetLabelOfPointAt(5), "");
}