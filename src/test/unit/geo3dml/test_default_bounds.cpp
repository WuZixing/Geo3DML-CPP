#include <gtest/gtest.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/ShapeProperty.h>
#include <geo3dml/CornerPointGrid.h>
#include <geo3dml/Annotation.h>
#include <geo3dml/TIN.h>
#include <geo3dml/CuboidVolume.h>
#include <geo3dml/TetrahedronVolume.h>
#include <geo3dml/TriangularPrismVolume.h>
#include <geo3dml/TruncatedRegularGrid.h>
#include <geo3dml/LineString.h>
#include <geo3dml/MultiPoint.h>

TEST(DefaultShapePropertyBoundsTest, OutOfRangeReadsReturnDefault) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field doubleField;
	doubleField.Name("d").DataType(geo3dml::Field::Double);
	property->CheckOrAddFieldAndFillDefaultValues(doubleField, 3, 1.0);
	geo3dml::Field intField;
	intField.Name("i").DataType(geo3dml::Field::Integer);
	property->CheckOrAddFieldAndFillDefaultValues(intField, 3, 0, 2);
	geo3dml::Field textField;
	textField.Name("t").DataType(geo3dml::Field::Text);
	property->CheckOrAddFieldAndFillDefaultValues(textField, 3, 0, 0, false, "x");
	geo3dml::Field boolField;
	boolField.Name("b").DataType(geo3dml::Field::Boolean);
	property->CheckOrAddFieldAndFillDefaultValues(boolField, 3, 0, 0, true, "");
	EXPECT_DOUBLE_EQ(property->DoubleValue(0, 5), 0.0);
	EXPECT_DOUBLE_EQ(property->DoubleValue(0, -1), 0.0);
	EXPECT_DOUBLE_EQ(property->DoubleValue(-1, 0), 0.0);
	EXPECT_DOUBLE_EQ(property->DoubleValue(99, 0), 0.0);
	EXPECT_EQ(property->IntValue(1, 5), 0);
	EXPECT_EQ(property->IntValue(1, -1), 0);
	EXPECT_EQ(property->TextValue(2, 5), "");
	EXPECT_EQ(property->TextValue(2, -1), "");
	EXPECT_FALSE(property->BooleanValue(3, 5));
	EXPECT_FALSE(property->BooleanValue(3, -1));
	EXPECT_DOUBLE_EQ(property->DoubleValue("d", 0), 1.0);
	EXPECT_EQ(property->IntValue("i", 0), 2);
	EXPECT_EQ(property->TextValue("t", 0), "x");
	EXPECT_TRUE(property->BooleanValue("b", 0));
	delete property;
}

TEST(DefaultShapePropertyBoundsTest, InvalidWritesAreIgnored) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field field;
	field.Name("d").DataType(geo3dml::Field::Double);
	property->CheckOrAddFieldAndFillDefaultValues(field, 3, 1.0);
	property->DoubleValue(0, -1, 9.0);
	property->DoubleValue(0, 1000000000, 9.0);
	property->DoubleValue(0, 5, 9.0);
	property->DoubleValue(-1, 0, 9.0);
	EXPECT_EQ(property->GetValueCount(0), 3);
	EXPECT_DOUBLE_EQ(property->DoubleValue(0, 0), 1.0);
	property->DoubleValue(0, 3, 7.0);
	EXPECT_EQ(property->GetValueCount(0), 4);
	EXPECT_DOUBLE_EQ(property->DoubleValue(0, 3), 7.0);
	property->FillDoubleValue("d", -5, 0.0);
	EXPECT_EQ(property->GetValueCount(0), 4);
	delete property;
}

TEST(DefaultShapePropertyBoundsTest, FieldWithoutValuesCreatedOnlyAtIndexZero) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field doubleField;
	doubleField.Name("d").DataType(geo3dml::Field::Double);
	property->AddField(doubleField);
	geo3dml::Field intField;
	intField.Name("i").DataType(geo3dml::Field::Integer);
	property->AddField(intField);
	property->DoubleValue(0, 0, 2.5);
	EXPECT_EQ(property->GetValueCount(0), 1);
	EXPECT_DOUBLE_EQ(property->DoubleValue(0, 0), 2.5);
	property->IntValue(1, 5, 3);
	EXPECT_EQ(property->GetValueCount(1), 0);
	property->IntValue(1, 0, 3);
	EXPECT_EQ(property->GetValueCount(1), 1);
	delete property;
}

TEST(DefaultShapePropertyBoundsTest, InvalidFieldQueries) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	EXPECT_EQ(property->GetValueCount(-1), 0);
	EXPECT_EQ(property->GetValueCount(99), 0);
	EXPECT_EQ(property->GetFieldAt(-1).DataType(), geo3dml::Field::Unknown);
	EXPECT_EQ(property->GetFieldAt(99).DataType(), geo3dml::Field::Unknown);
	geo3dml::Field field;
	field.Name("d").DataType(geo3dml::Field::Double);
	EXPECT_FALSE(property->CheckOrAddFieldAndFillDefaultValues(field, -1, 0.0));
	delete property;
}

TEST(DefaultCornerPointGridBoundsTest, InitRejectsInvalidDimensions) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid();
	ASSERT_NE(grid, nullptr);
	EXPECT_FALSE(grid->Init(0, 1, 1));
	EXPECT_FALSE(grid->Init(-1, 1, 1));
	EXPECT_FALSE(grid->Init(1000001, 1, 1));
	EXPECT_FALSE(grid->Init(100000, 100000, 100000));
	EXPECT_TRUE(grid->Init(2, 2, 1));
	delete grid;
}

TEST(DefaultCornerPointGridBoundsTest, OutOfRangeCellAccessIsSafe) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid(2, 2, 1);
	ASSERT_NE(grid, nullptr);
	double corners[8][3] = { { 0 } };
	grid->AddNextCell(5, 5, 5, corners[0], corners[1], corners[2], corners[3],
		corners[4], corners[5], corners[6], corners[7], true);
	grid->AddNextCell(-1, 0, 0, corners[0], corners[1], corners[2], corners[3],
		corners[4], corners[5], corners[6], corners[7], true);
	grid->SetCellValidation(9, 9, 9, true);
	double actual[8][3];
	bool isValid = true;
	grid->GetCellAt(0, 0, 0, actual[0], actual[1], actual[2], actual[3],
		actual[4], actual[5], actual[6], actual[7], isValid);
	EXPECT_FALSE(isValid);
	grid->GetCellAt(-1, 0, 0, actual[0], actual[1], actual[2], actual[3],
		actual[4], actual[5], actual[6], actual[7], isValid);
	double head[3] = { -1, -1, -1 };
	double tail[3] = { -1, -1, -1 };
	grid->GetPillarAt(9, 9, head, tail);
	EXPECT_DOUBLE_EQ(head[0], -1.0);
	grid->GetPillarAt(-1, 0, head, tail);
	EXPECT_DOUBLE_EQ(head[0], -1.0);
	delete grid;
}

TEST(DefaultCornerPointGridBoundsTest, ReInitClearsOldData) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid(2, 2, 1);
	ASSERT_NE(grid, nullptr);
	for (int n = 0; n < 9; ++n) {
		double head[3] = { 1, 2, 3 };
		double tail[3] = { 4, 5, 6 };
		grid->AddNextPillar(head, tail);
	}
	ASSERT_TRUE(grid->Init(1, 1, 1));
	int dimI = 0, dimJ = 0, dimK = 0;
	grid->GetDimensions(dimI, dimJ, dimK);
	EXPECT_EQ(dimI, 1);
	EXPECT_EQ(dimJ, 1);
	EXPECT_EQ(dimK, 1);
	double head[3] = { -1, -1, -1 };
	double tail[3] = { -1, -1, -1 };
	grid->GetPillarAt(0, 0, head, tail);
	EXPECT_DOUBLE_EQ(head[0], -1.0);
	delete grid;
}

TEST(DefaultCornerPointGridBoundsTest, BoundingRectangleSkipsInvalidCells) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CornerPointGrid* grid = factory.NewCornerPointGrid(1, 1, 1);
	ASSERT_NE(grid, nullptr);
	double corners[8][3];
	for (int c = 0; c < 8; ++c) {
		corners[c][0] = c % 2;
		corners[c][1] = (c / 2) % 2;
		corners[c][2] = c / 4;
	}
	grid->AddNextCell(0, 0, 0, corners[0], corners[1], corners[2], corners[3],
		corners[4], corners[5], corners[6], corners[7], false);
	EXPECT_TRUE(grid->GetMinimumBoundingRectangle().IsEmpty());
	grid->SetCellValidation(0, 0, 0, true);
	geo3dml::Box3D box = grid->GetMinimumBoundingRectangle();
	EXPECT_TRUE(box.IsValid());
	EXPECT_DOUBLE_EQ(box.max.z, 1.0);
	delete grid;
}

TEST(DefaultAnnotationBoundsTest, OutOfRangeLabelAccessIsSafe) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Annotation* annotation = factory.NewAnnotation();
	annotation->AddPoint(0, 0, 0);
	annotation->AddPoint(1, 1, 1);
	annotation->SetLabelOfPointAt(0, "first");
	annotation->SetLabelOfPointAt(5, "ignored");
	annotation->SetLabelOfPointAt(-1, "ignored");
	EXPECT_EQ(annotation->GetLabelOfPointAt(0), "first");
	EXPECT_EQ(annotation->GetLabelOfPointAt(1), "");
	EXPECT_EQ(annotation->GetLabelOfPointAt(5), "");
	EXPECT_EQ(annotation->GetLabelOfPointAt(-1), "");
	double x = -1, y = -1, z = -1;
	annotation->GetPointAt(5, x, y, z);
	EXPECT_DOUBLE_EQ(x, -1.0);
	annotation->GetPointAt(-1, x, y, z);
	EXPECT_DOUBLE_EQ(x, -1.0);
	delete annotation;
}

TEST(DefaultTINBoundsTest, InvalidTrianglesAreRejected) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TIN* tin = factory.NewTIN();
	tin->AppendVertex(0, 0, 0);
	tin->AppendVertex(1, 0, 0);
	tin->AppendVertex(0, 1, 0);
	tin->AppendTriangle(0, 1, 5);
	tin->AppendTriangle(-1, 0, 1);
	EXPECT_EQ(tin->GetTriangleCount(), 0);
	tin->AppendTriangle(0, 1, 2);
	EXPECT_EQ(tin->GetTriangleCount(), 1);
	int v1 = -1, v2 = -1, v3 = -1;
	tin->GetTriangleAt(5, v1, v2, v3);
	EXPECT_EQ(v1, -1);
	double x = -1, y = -1, z = -1;
	tin->GetVertexAt(9, x, y, z);
	EXPECT_DOUBLE_EQ(x, -1.0);
	delete tin;
}

TEST(DefaultVolumeBoundsTest, InvalidCellsAreRejected) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::CuboidVolume* cuboid = factory.NewCuboidVolume();
	for (int i = 0; i < 8; ++i) {
		cuboid->AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	EXPECT_EQ(cuboid->AppendCuboid(0, 1, 2, 3, 4, 5, 6, 99), -1);
	EXPECT_EQ(cuboid->GetCuboidCount(), 0);
	EXPECT_GE(cuboid->AppendCuboid(0, 1, 2, 3, 4, 5, 6, 7), 0);
	int v[8] = { 0 };
	EXPECT_FALSE(cuboid->GetCuboidAt(1, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]));
	double x = 0, y = 0, z = 0;
	EXPECT_FALSE(cuboid->GetVertexAt(8, x, y, z));
	delete cuboid;

	geo3dml::TetrahedronVolume* tetra = factory.NewTetrahedronVolume();
	tetra->AppendVertex(0, 0, 0);
	tetra->AppendVertex(1, 0, 0);
	tetra->AppendVertex(0, 1, 0);
	tetra->AppendVertex(0, 0, 1);
	EXPECT_EQ(tetra->AppendTetrahedron(0, 1, 2, 9), -1);
	EXPECT_EQ(tetra->GetTetrahedronCount(), 0);
	EXPECT_GE(tetra->AppendTetrahedron(0, 1, 2, 3), 0);
	int t1 = 0, t2 = 0, t3 = 0, t4 = 0;
	EXPECT_FALSE(tetra->GetTetrahedronAt(1, t1, t2, t3, t4));
	delete tetra;

	geo3dml::TriangularPrismVolume* prism = factory.NewTriangularPrismVolume();
	for (int i = 0; i < 6; ++i) {
		prism->AppendVertex(i % 3, i / 3, 0);
	}
	EXPECT_EQ(prism->AppendPrism(0, 1, 2, 3, 4, 9), -1);
	EXPECT_EQ(prism->GetPrismCount(), 0);
	EXPECT_GE(prism->AppendPrism(0, 1, 2, 3, 4, 5), 0);
	int p1 = 0, p2 = 0, p3 = 0, p4 = 0, p5 = 0, p6 = 0;
	EXPECT_FALSE(prism->GetPrismAt(1, p1, p2, p3, p4, p5, p6));
	delete prism;
}

TEST(DefaultTruncatedRegularGridBoundsTest, InvalidFacesAndCellsAreRejected) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TruncatedRegularGrid* grid = factory.NewTruncatedRegularGrid();
	for (int i = 0; i < 8; ++i) {
		grid->AppendVertex(i % 2, (i / 2) % 2, i / 4);
	}
	EXPECT_EQ(grid->AppendFace({ 0, 1, 99 }), -1);
	EXPECT_EQ(grid->AppendFace({ 0, 1 }), -1);
	EXPECT_EQ(grid->GetFaceCount(), 0);
	EXPECT_GE(grid->AppendFace({ 0, 1, 2, 3 }), 0);
	EXPECT_GE(grid->AppendFace({ 4, 5, 6, 7 }), 0);
	EXPECT_GE(grid->AppendFace({ 0, 1, 5, 4 }), 0);
	EXPECT_GE(grid->AppendFace({ 1, 2, 6, 5 }), 0);
	EXPECT_GE(grid->AppendFace({ 2, 3, 7, 6 }), 0);
	EXPECT_GE(grid->AppendFace({ 3, 0, 4, 7 }), 0);
	EXPECT_EQ(grid->AppendCell({ 0, 1, 2, 99 }), -1);
	EXPECT_EQ(grid->AppendCell({ 0, 1, 2 }), -1);
	EXPECT_EQ(grid->GetCellCount(), 0);
	EXPECT_GE(grid->AppendCell({ 0, 1, 2, 3, 4, 5 }, 1, 2, 3), 0);
	std::list<int> indices;
	EXPECT_FALSE(grid->GetFaceAt(99, indices));
	int i = 0, j = 0, k = 0;
	EXPECT_FALSE(grid->GetCellAt(99, indices, i, j, k));
	double x = 0, y = 0, z = 0;
	EXPECT_FALSE(grid->GetVertexAt(-1, x, y, z));
	delete grid;
}

TEST(DefaultLineBoundsTest, OutOfRangeVertexAccessIsSafe) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::LineString* line = factory.NewLineString();
	line->AddVertex(0, 0, 0);
	line->AddVertex(1, 1, 1);
	double x = -1, y = -1, z = -1;
	line->GetVertexAt(5, x, y, z);
	EXPECT_DOUBLE_EQ(x, -1.0);
	line->GetVertexAt(-1, x, y, z);
	EXPECT_DOUBLE_EQ(x, -1.0);
	delete line;

	geo3dml::MultiPoint* points = factory.NewMultiPoint();
	points->AddPoint(0, 0, 0);
	points->AddPoint(1, 1, 1);
	points->GetPointAt(5, x, y, z);
	EXPECT_DOUBLE_EQ(x, -1.0);
	points->GetPointAt(-1, x, y, z);
	EXPECT_DOUBLE_EQ(x, -1.0);
	delete points;
}