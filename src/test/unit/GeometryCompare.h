#pragma once

#include <geo3dml/Model.h>
#include <geo3dml/Point.h>
#include <geo3dml/MultiPoint.h>
#include <geo3dml/LineString.h>
#include <geo3dml/MultiLineString.h>
#include <geo3dml/TIN.h>
#include <geo3dml/MultiTIN.h>
#include <geo3dml/RectifiedGrid.h>
#include <geo3dml/CuboidVolume.h>
#include <geo3dml/TetrahedronVolume.h>
#include <geo3dml/TriangularPrismVolume.h>
#include <geo3dml/TruncatedRegularGrid.h>
#include <geo3dml/ShapeProperty.h>

/// 测试用的对象比较工具。逐项比对两个Geo3DML对象的内容，不一致时通过GoogleTest报告失败。
namespace g3dtest {

	/// 坐标与浮点属性值比较的容差。写出端使用6位小数，读回误差不超过5e-7。
	constexpr double kValueTolerance = 1e-5;

	void ExpectSamePoint(const geo3dml::Point* expected, const geo3dml::Point* actual);
	void ExpectSameMultiPoint(const geo3dml::MultiPoint* expected, const geo3dml::MultiPoint* actual);
	void ExpectSameLineString(const geo3dml::LineString* expected, const geo3dml::LineString* actual);
	void ExpectSameMultiLineString(const geo3dml::MultiLineString* expected, const geo3dml::MultiLineString* actual);
	void ExpectSameTIN(const geo3dml::TIN* expected, const geo3dml::TIN* actual);
	void ExpectSameMultiTIN(const geo3dml::MultiTIN* expected, const geo3dml::MultiTIN* actual);
	void ExpectSameRectifiedGrid(const geo3dml::RectifiedGrid* expected, const geo3dml::RectifiedGrid* actual);
	void ExpectSameCuboidVolume(const geo3dml::CuboidVolume* expected, const geo3dml::CuboidVolume* actual);
	void ExpectSameTetrahedronVolume(const geo3dml::TetrahedronVolume* expected, const geo3dml::TetrahedronVolume* actual);
	void ExpectSameTriangularPrismVolume(const geo3dml::TriangularPrismVolume* expected, const geo3dml::TriangularPrismVolume* actual);
	void ExpectSameTruncatedRegularGrid(const geo3dml::TruncatedRegularGrid* expected, const geo3dml::TruncatedRegularGrid* actual);

	/// 按几何对象的实际类型分派到对应的比较函数。
	void ExpectSameGeometry(const geo3dml::Geometry* expected, const geo3dml::Geometry* actual);

	/// 比较属性场的字段定义与全部取值。字段无效值（NoDataValue）与目标几何ID暂不比较。
	void ExpectSameShapeProperty(const geo3dml::ShapeProperty* expected, const geo3dml::ShapeProperty* actual);

	void ExpectSameFeature(const geo3dml::Feature* expected, const geo3dml::Feature* actual);
	void ExpectSameFeatureClass(const geo3dml::FeatureClass* expected, const geo3dml::FeatureClass* actual);

	/// 比较模型的名称、类型、要素类及要素内容。元数据与要素关系暂不比较。
	void ExpectSameModel(const geo3dml::Model* expected, const geo3dml::Model* actual);
}