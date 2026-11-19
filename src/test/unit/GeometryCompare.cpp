#include "GeometryCompare.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace g3dtest {

	static void ExpectSameCoordinates(double ex, double ey, double ez, double ax, double ay, double az) {
		EXPECT_NEAR(ex, ax, kValueTolerance);
		EXPECT_NEAR(ey, ay, kValueTolerance);
		EXPECT_NEAR(ez, az, kValueTolerance);
	}

	static bool CompatibleValueType(geo3dml::Field::ValueType expected, geo3dml::Field::ValueType actual) {
		if (expected == actual) {
			return true;
		}
		return (expected == geo3dml::Field::Category && actual == geo3dml::Field::Text)
			|| (expected == geo3dml::Field::Text && actual == geo3dml::Field::Category);
	}

	void ExpectSamePoint(const geo3dml::Point* expected, const geo3dml::Point* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
		expected->GetPosition(ex, ey, ez);
		actual->GetPosition(ax, ay, az);
		ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
	}

	void ExpectSameMultiPoint(const geo3dml::MultiPoint* expected, const geo3dml::MultiPoint* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetPointCount(), actual->GetPointCount());
		for (int i = 0; i < expected->GetPointCount(); ++i) {
			double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
			expected->GetPointAt(i, ex, ey, ez);
			actual->GetPointAt(i, ax, ay, az);
			ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
		}
	}

	void ExpectSameLineString(const geo3dml::LineString* expected, const geo3dml::LineString* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetVertexCount(), actual->GetVertexCount());
		for (int i = 0; i < expected->GetVertexCount(); ++i) {
			double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
			expected->GetVertexAt(i, ex, ey, ez);
			actual->GetVertexAt(i, ax, ay, az);
			ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
		}
	}

	void ExpectSameMultiLineString(const geo3dml::MultiLineString* expected, const geo3dml::MultiLineString* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetLineStringCount(), actual->GetLineStringCount());
		for (int n = 0; n < expected->GetLineStringCount(); ++n) {
			ASSERT_EQ(expected->GetVertexCountOfLineString(n), actual->GetVertexCountOfLineString(n));
			for (int i = 0; i < expected->GetVertexCountOfLineString(n); ++i) {
				double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
				expected->GetVertexOfLineString(n, i, ex, ey, ez);
				actual->GetVertexOfLineString(n, i, ax, ay, az);
				ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
			}
		}
	}

	void ExpectSameTIN(const geo3dml::TIN* expected, const geo3dml::TIN* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetVertexCount(), actual->GetVertexCount());
		for (int i = 0; i < expected->GetVertexCount(); ++i) {
			double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
			expected->GetVertexAt(i, ex, ey, ez);
			actual->GetVertexAt(i, ax, ay, az);
			ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
		}
		ASSERT_EQ(expected->GetTriangleCount(), actual->GetTriangleCount());
		for (int i = 0; i < expected->GetTriangleCount(); ++i) {
			int ev1 = 0, ev2 = 0, ev3 = 0, av1 = 0, av2 = 0, av3 = 0;
			expected->GetTriangleAt(i, ev1, ev2, ev3);
			actual->GetTriangleAt(i, av1, av2, av3);
			EXPECT_EQ(ev1, av1);
			EXPECT_EQ(ev2, av2);
			EXPECT_EQ(ev3, av3);
		}
	}

	void ExpectSameMultiTIN(const geo3dml::MultiTIN* expected, const geo3dml::MultiTIN* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetTINCount(), actual->GetTINCount());
		for (int n = 0; n < expected->GetTINCount(); ++n) {
			ASSERT_EQ(expected->GetVertexCountOfTIN(n), actual->GetVertexCountOfTIN(n));
			for (int i = 0; i < expected->GetVertexCountOfTIN(n); ++i) {
				double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
				expected->GetVertexOfTIN(n, i, ex, ey, ez);
				actual->GetVertexOfTIN(n, i, ax, ay, az);
				ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
			}
			ASSERT_EQ(expected->GetTriangleCountOfTIN(n), actual->GetTriangleCountOfTIN(n));
			for (int i = 0; i < expected->GetTriangleCountOfTIN(n); ++i) {
				int ev1 = 0, ev2 = 0, ev3 = 0, av1 = 0, av2 = 0, av3 = 0;
				expected->GetTriangleOfTIN(n, i, ev1, ev2, ev3);
				actual->GetTriangleOfTIN(n, i, av1, av2, av3);
				EXPECT_EQ(ev1, av1);
				EXPECT_EQ(ev2, av2);
				EXPECT_EQ(ev3, av3);
			}
		}
	}

	void ExpectSameRectifiedGrid(const geo3dml::RectifiedGrid* expected, const geo3dml::RectifiedGrid* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ExpectSameCoordinates(expected->Origin().x, expected->Origin().y, expected->Origin().z,
			actual->Origin().x, actual->Origin().y, actual->Origin().z);
		ExpectSameCoordinates(expected->AxisI().X(), expected->AxisI().Y(), expected->AxisI().Z(),
			actual->AxisI().X(), actual->AxisI().Y(), actual->AxisI().Z());
		ExpectSameCoordinates(expected->AxisJ().X(), expected->AxisJ().Y(), expected->AxisJ().Z(),
			actual->AxisJ().X(), actual->AxisJ().Y(), actual->AxisJ().Z());
		ExpectSameCoordinates(expected->AxisK().X(), expected->AxisK().Y(), expected->AxisK().Z(),
			actual->AxisK().X(), actual->AxisK().Y(), actual->AxisK().Z());
		int elowI = 0, elowJ = 0, elowK = 0, ehighI = 0, ehighJ = 0, ehighK = 0;
		int alowI = 0, alowJ = 0, alowK = 0, ahighI = 0, ahighJ = 0, ahighK = 0;
		expected->GetCellRange(elowI, elowJ, elowK, ehighI, ehighJ, ehighK);
		actual->GetCellRange(alowI, alowJ, alowK, ahighI, ahighJ, ahighK);
		EXPECT_EQ(elowI, alowI);
		EXPECT_EQ(elowJ, alowJ);
		EXPECT_EQ(elowK, alowK);
		EXPECT_EQ(ehighI, ahighI);
		EXPECT_EQ(ehighJ, ahighJ);
		EXPECT_EQ(ehighK, ahighK);
	}

	void ExpectSameCuboidVolume(const geo3dml::CuboidVolume* expected, const geo3dml::CuboidVolume* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetVertexCount(), actual->GetVertexCount());
		for (int i = 0; i < expected->GetVertexCount(); ++i) {
			double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
			ASSERT_TRUE(expected->GetVertexAt(i, ex, ey, ez));
			ASSERT_TRUE(actual->GetVertexAt(i, ax, ay, az));
			ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
		}
		ASSERT_EQ(expected->GetCuboidCount(), actual->GetCuboidCount());
		for (int i = 0; i < expected->GetCuboidCount(); ++i) {
			int ev[8] = { 0 }, av[8] = { 0 };
			ASSERT_TRUE(expected->GetCuboidAt(i, ev[0], ev[1], ev[2], ev[3], ev[4], ev[5], ev[6], ev[7]));
			ASSERT_TRUE(actual->GetCuboidAt(i, av[0], av[1], av[2], av[3], av[4], av[5], av[6], av[7]));
			for (int v = 0; v < 8; ++v) {
				EXPECT_EQ(ev[v], av[v]);
			}
		}
	}

	void ExpectSameTetrahedronVolume(const geo3dml::TetrahedronVolume* expected, const geo3dml::TetrahedronVolume* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetVertexCount(), actual->GetVertexCount());
		for (int i = 0; i < expected->GetVertexCount(); ++i) {
			double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
			ASSERT_TRUE(expected->GetVertexAt(i, ex, ey, ez));
			ASSERT_TRUE(actual->GetVertexAt(i, ax, ay, az));
			ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
		}
		ASSERT_EQ(expected->GetTetrahedronCount(), actual->GetTetrahedronCount());
		for (int i = 0; i < expected->GetTetrahedronCount(); ++i) {
			int ev1 = 0, ev2 = 0, ev3 = 0, ev4 = 0, av1 = 0, av2 = 0, av3 = 0, av4 = 0;
			ASSERT_TRUE(expected->GetTetrahedronAt(i, ev1, ev2, ev3, ev4));
			ASSERT_TRUE(actual->GetTetrahedronAt(i, av1, av2, av3, av4));
			EXPECT_EQ(ev1, av1);
			EXPECT_EQ(ev2, av2);
			EXPECT_EQ(ev3, av3);
			EXPECT_EQ(ev4, av4);
		}
	}

	void ExpectSameTriangularPrismVolume(const geo3dml::TriangularPrismVolume* expected, const geo3dml::TriangularPrismVolume* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetVertexCount(), actual->GetVertexCount());
		for (int i = 0; i < expected->GetVertexCount(); ++i) {
			double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
			ASSERT_TRUE(expected->GetVertexAt(i, ex, ey, ez));
			ASSERT_TRUE(actual->GetVertexAt(i, ax, ay, az));
			ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
		}
		ASSERT_EQ(expected->GetPrismCount(), actual->GetPrismCount());
		for (int i = 0; i < expected->GetPrismCount(); ++i) {
			int et1 = 0, et2 = 0, et3 = 0, eb1 = 0, eb2 = 0, eb3 = 0;
			int at1 = 0, at2 = 0, at3 = 0, ab1 = 0, ab2 = 0, ab3 = 0;
			ASSERT_TRUE(expected->GetPrismAt(i, et1, et2, et3, eb1, eb2, eb3));
			ASSERT_TRUE(actual->GetPrismAt(i, at1, at2, at3, ab1, ab2, ab3));
			EXPECT_EQ(et1, at1);
			EXPECT_EQ(et2, at2);
			EXPECT_EQ(et3, at3);
			EXPECT_EQ(eb1, ab1);
			EXPECT_EQ(eb2, ab2);
			EXPECT_EQ(eb3, ab3);
		}
	}

	void ExpectSameTruncatedRegularGrid(const geo3dml::TruncatedRegularGrid* expected, const geo3dml::TruncatedRegularGrid* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ExpectSameCoordinates(expected->GetPlaneGridOrigin().x, expected->GetPlaneGridOrigin().y, expected->GetPlaneGridOrigin().z,
			actual->GetPlaneGridOrigin().x, actual->GetPlaneGridOrigin().y, actual->GetPlaneGridOrigin().z);
		EXPECT_NEAR(expected->GetPlaneGridAzimuth(), actual->GetPlaneGridAzimuth(), kValueTolerance);
		double exSize = 0, eySize = 0, axSize = 0, aySize = 0;
		expected->GetPlaneGridCellSize(exSize, eySize);
		actual->GetPlaneGridCellSize(axSize, aySize);
		EXPECT_NEAR(exSize, axSize, kValueTolerance);
		EXPECT_NEAR(eySize, aySize, kValueTolerance);
		int exNumber = 0, eyNumber = 0, axNumber = 0, ayNumber = 0;
		expected->GetPlaneGridCellNumber(exNumber, eyNumber);
		actual->GetPlaneGridCellNumber(axNumber, ayNumber);
		EXPECT_EQ(exNumber, axNumber);
		EXPECT_EQ(eyNumber, ayNumber);
		ASSERT_EQ(expected->GetVertexCount(), actual->GetVertexCount());
		for (int i = 0; i < expected->GetVertexCount(); ++i) {
			double ex = 0, ey = 0, ez = 0, ax = 0, ay = 0, az = 0;
			ASSERT_TRUE(expected->GetVertexAt(i, ex, ey, ez));
			ASSERT_TRUE(actual->GetVertexAt(i, ax, ay, az));
			ExpectSameCoordinates(ex, ey, ez, ax, ay, az);
		}
		ASSERT_EQ(expected->GetFaceCount(), actual->GetFaceCount());
		for (int i = 0; i < expected->GetFaceCount(); ++i) {
			std::list<int> eVertices, aVertices;
			ASSERT_TRUE(expected->GetFaceAt(i, eVertices));
			ASSERT_TRUE(actual->GetFaceAt(i, aVertices));
			EXPECT_EQ(eVertices, aVertices);
		}
		ASSERT_EQ(expected->GetCellCount(), actual->GetCellCount());
		for (int i = 0; i < expected->GetCellCount(); ++i) {
			std::list<int> eFaces, aFaces;
			int ei = 0, ej = 0, ek = 0, ai = 0, aj = 0, ak = 0;
			ASSERT_TRUE(expected->GetCellAt(i, eFaces, ei, ej, ek));
			ASSERT_TRUE(actual->GetCellAt(i, aFaces, ai, aj, ak));
			EXPECT_EQ(eFaces, aFaces);
			EXPECT_EQ(ei, ai);
			EXPECT_EQ(ej, aj);
			EXPECT_EQ(ek, ak);
		}
	}

	void ExpectSameGeometry(const geo3dml::Geometry* expected, const geo3dml::Geometry* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		if (const geo3dml::Point* e = dynamic_cast<const geo3dml::Point*>(expected)) {
			ExpectSamePoint(e, dynamic_cast<const geo3dml::Point*>(actual));
		} else if (const geo3dml::MultiPoint* e = dynamic_cast<const geo3dml::MultiPoint*>(expected)) {
			ExpectSameMultiPoint(e, dynamic_cast<const geo3dml::MultiPoint*>(actual));
		} else if (const geo3dml::LineString* e = dynamic_cast<const geo3dml::LineString*>(expected)) {
			ExpectSameLineString(e, dynamic_cast<const geo3dml::LineString*>(actual));
		} else if (const geo3dml::MultiLineString* e = dynamic_cast<const geo3dml::MultiLineString*>(expected)) {
			ExpectSameMultiLineString(e, dynamic_cast<const geo3dml::MultiLineString*>(actual));
		} else if (const geo3dml::TIN* e = dynamic_cast<const geo3dml::TIN*>(expected)) {
			ExpectSameTIN(e, dynamic_cast<const geo3dml::TIN*>(actual));
		} else if (const geo3dml::MultiTIN* e = dynamic_cast<const geo3dml::MultiTIN*>(expected)) {
			ExpectSameMultiTIN(e, dynamic_cast<const geo3dml::MultiTIN*>(actual));
		} else if (const geo3dml::RectifiedGrid* e = dynamic_cast<const geo3dml::RectifiedGrid*>(expected)) {
			ExpectSameRectifiedGrid(e, dynamic_cast<const geo3dml::RectifiedGrid*>(actual));
		} else if (const geo3dml::CuboidVolume* e = dynamic_cast<const geo3dml::CuboidVolume*>(expected)) {
			ExpectSameCuboidVolume(e, dynamic_cast<const geo3dml::CuboidVolume*>(actual));
		} else if (const geo3dml::TetrahedronVolume* e = dynamic_cast<const geo3dml::TetrahedronVolume*>(expected)) {
			ExpectSameTetrahedronVolume(e, dynamic_cast<const geo3dml::TetrahedronVolume*>(actual));
		} else if (const geo3dml::TriangularPrismVolume* e = dynamic_cast<const geo3dml::TriangularPrismVolume*>(expected)) {
			ExpectSameTriangularPrismVolume(e, dynamic_cast<const geo3dml::TriangularPrismVolume*>(actual));
		} else if (const geo3dml::TruncatedRegularGrid* e = dynamic_cast<const geo3dml::TruncatedRegularGrid*>(expected)) {
			ExpectSameTruncatedRegularGrid(e, dynamic_cast<const geo3dml::TruncatedRegularGrid*>(actual));
		} else {
			FAIL() << "Unsupported geometry type for comparison.";
		}
		const geo3dml::ShapeProperty::SamplingTarget targets[] = {
			geo3dml::ShapeProperty::Vertex, geo3dml::ShapeProperty::Edge,
			geo3dml::ShapeProperty::Face, geo3dml::ShapeProperty::Voxel
		};
		for (auto target : targets) {
			const geo3dml::ShapeProperty* eProperty = expected->GetProperty(target);
			const geo3dml::ShapeProperty* aProperty = actual->GetProperty(target);
			if (eProperty == nullptr) {
				EXPECT_EQ(aProperty, nullptr);
			} else {
				ExpectSameShapeProperty(eProperty, aProperty);
			}
		}
	}

	void ExpectSameShapeProperty(const geo3dml::ShapeProperty* expected, const geo3dml::ShapeProperty* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		ASSERT_EQ(expected->GetFieldCount(), actual->GetFieldCount());
		for (int f = 0; f < expected->GetFieldCount(); ++f) {
			const geo3dml::Field& eField = expected->GetFieldAt(f);
			int aFieldIndex = actual->GetFieldIndex(eField.Name());
			ASSERT_GE(aFieldIndex, 0) << "Missing field: " << eField.Name();
			const geo3dml::Field& aField = actual->GetFieldAt(aFieldIndex);
			EXPECT_TRUE(CompatibleValueType(eField.DataType(), aField.DataType()))
				<< "Field " << eField.Name() << " value type mismatch.";
			ASSERT_EQ(expected->GetValueCount(f), actual->GetValueCount(aFieldIndex));
			for (int i = 0; i < expected->GetValueCount(f); ++i) {
				switch (eField.DataType()) {
				case geo3dml::Field::Double:
					EXPECT_NEAR(expected->DoubleValue(f, i), actual->DoubleValue(aFieldIndex, i), kValueTolerance);
					break;
				case geo3dml::Field::Integer:
					EXPECT_EQ(expected->IntValue(f, i), actual->IntValue(aFieldIndex, i));
					break;
				case geo3dml::Field::Boolean:
					EXPECT_EQ(expected->BooleanValue(f, i), actual->BooleanValue(aFieldIndex, i));
					break;
				case geo3dml::Field::Text:
				case geo3dml::Field::Category:
					EXPECT_EQ(expected->TextValue(f, i), actual->TextValue(aFieldIndex, i));
					break;
				default:
					break;
				}
			}
		}
	}

	static void ExpectSameFieldValue(const geo3dml::FieldValue& expected, const geo3dml::FieldValue& actual) {
		EXPECT_TRUE(CompatibleValueType(expected.ValueType(), actual.ValueType()))
			<< "Field " << expected.FieldName() << " value type mismatch.";
		switch (expected.ValueType()) {
		case geo3dml::Field::Double:
			EXPECT_NEAR(expected.GetDouble(), actual.GetDouble(), kValueTolerance);
			break;
		case geo3dml::Field::Integer:
			EXPECT_EQ(expected.GetInt(), actual.GetInt());
			break;
		case geo3dml::Field::Boolean:
			EXPECT_EQ(expected.GetBool(), actual.GetBool());
			break;
		case geo3dml::Field::Text:
		case geo3dml::Field::Category:
			EXPECT_EQ(expected.GetString(), actual.GetString());
			break;
		default:
			break;
		}
	}

	void ExpectSameFeature(const geo3dml::Feature* expected, const geo3dml::Feature* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		EXPECT_EQ(expected->GetName(), actual->GetName());
		if (expected->GetGeometry() == nullptr) {
			EXPECT_EQ(actual->GetGeometry(), nullptr);
		} else {
			ExpectSameGeometry(expected->GetGeometry(), actual->GetGeometry());
		}
		std::vector<std::string> eNames = expected->GetFieldNames();
		std::vector<std::string> aNames = actual->GetFieldNames();
		std::sort(eNames.begin(), eNames.end());
		std::sort(aNames.begin(), aNames.end());
		ASSERT_EQ(eNames, aNames);
		for (const auto& name : eNames) {
			const geo3dml::FieldValue* eValue = expected->GetField(name);
			const geo3dml::FieldValue* aValue = actual->GetField(name);
			ASSERT_NE(eValue, nullptr);
			ASSERT_NE(aValue, nullptr);
			ExpectSameFieldValue(*eValue, *aValue);
		}
	}

	void ExpectSameFeatureClass(const geo3dml::FeatureClass* expected, const geo3dml::FeatureClass* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		EXPECT_EQ(expected->GetName(), actual->GetName());
		ASSERT_EQ(expected->GetFieldCount(), actual->GetFieldCount());
		for (int i = 0; i < expected->GetFieldCount(); ++i) {
			const geo3dml::Field& eField = expected->GetFieldAt(i);
			const geo3dml::Field& aField = actual->GetFieldAt(i);
			EXPECT_EQ(eField.Name(), aField.Name());
			EXPECT_TRUE(CompatibleValueType(eField.DataType(), aField.DataType()));
		}
		ASSERT_EQ(expected->GetFeatureCount(), actual->GetFeatureCount());
		for (int i = 0; i < expected->GetFeatureCount(); ++i) {
			ExpectSameFeature(expected->GetFeatureAt(i), actual->GetFeatureAt(i));
		}
	}

	void ExpectSameModel(const geo3dml::Model* expected, const geo3dml::Model* actual) {
		ASSERT_NE(expected, nullptr);
		ASSERT_NE(actual, nullptr);
		EXPECT_EQ(expected->GetName(), actual->GetName());
		EXPECT_EQ(expected->GetType(), actual->GetType());
		ASSERT_EQ(expected->GetFeatureClassCount(), actual->GetFeatureClassCount());
		for (int i = 0; i < expected->GetFeatureClassCount(); ++i) {
			ExpectSameFeatureClass(expected->GetFeatureClassAt(i), actual->GetFeatureClassAt(i));
		}
	}
}