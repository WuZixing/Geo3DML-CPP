#include <gtest/gtest.h>
#include <geo3dml/Utils.h>
#include <geo3dml/Vector3D.h>
#include <geo3dml/Box3D.h>
#include <geo3dml/Field.h>
#include <geo3dml/FieldValue.h>
#include <geo3dml/Feature.h>
#include <geo3dml/StyleRuleEqualTo.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/MultiTIN.h>
#include <geo3dml/Geo3DML.h>
#include "../../../geo3dml/uuid.h"
#include <cstdlib>
#include <string>

TEST(NumericFixesTest, IsZeroThreshold) {
	EXPECT_TRUE(geo3dml::IsZero(0.0));
	EXPECT_TRUE(geo3dml::IsZero(5e-7));
	EXPECT_TRUE(geo3dml::IsZero(1e-6));
	EXPECT_TRUE(geo3dml::IsZero(-1e-6));
	EXPECT_FALSE(geo3dml::IsZero(2e-6));
	EXPECT_FALSE(geo3dml::IsZero(1e-5));
	EXPECT_FALSE(geo3dml::IsZero(1.0));
}

TEST(NumericFixesTest, IsiEqualHandlesEmbeddedNulAndCase) {
	EXPECT_TRUE(geo3dml::IsiEqual("ABC", "abc"));
	EXPECT_FALSE(geo3dml::IsiEqual("abc", "abd"));
	std::string a("a\0b", 3);
	std::string b("a\0c", 3);
	std::string aCopy("a\0b", 3);
	EXPECT_FALSE(geo3dml::IsiEqual(a, b));
	EXPECT_TRUE(geo3dml::IsiEqual(a, aCopy));
	EXPECT_FALSE(geo3dml::IsiEqual(std::string("ab"), std::string("a\0b", 3)));
}

TEST(NumericFixesTest, UnitVectorSmallScale) {
	geo3dml::Vector3D small(5e-6, 0, 0);
	geo3dml::Vector3D unit = small.UnitVector();
	EXPECT_DOUBLE_EQ(unit.X(), 1.0);
	EXPECT_DOUBLE_EQ(unit.Y(), 0.0);
	EXPECT_DOUBLE_EQ(unit.Z(), 0.0);
	geo3dml::Vector3D tiny(5e-8, 0, 0);
	geo3dml::Vector3D tinyUnit = tiny.UnitVector();
	EXPECT_DOUBLE_EQ(tinyUnit.X(), 0.0);
	geo3dml::Vector3D diagonal(3, 4, 0);
	EXPECT_DOUBLE_EQ(diagonal.LengthSquared(), 25.0);
	EXPECT_DOUBLE_EQ(diagonal.Length(), 5.0);
}

TEST(NumericFixesTest, Box3DIsEmptyChecksAllComponents) {
	EXPECT_TRUE(geo3dml::Box3D().IsEmpty());
	EXPECT_TRUE(geo3dml::Box3D(geo3dml::Point3D(5, 0, 0), geo3dml::Point3D(1, 2, 3)).IsEmpty());
	EXPECT_TRUE(geo3dml::Box3D(geo3dml::Point3D(0, 5, 0), geo3dml::Point3D(1, 2, 3)).IsEmpty());
	EXPECT_TRUE(geo3dml::Box3D(geo3dml::Point3D(0, 0, 5), geo3dml::Point3D(1, 2, 3)).IsEmpty());
	EXPECT_FALSE(geo3dml::Box3D(geo3dml::Point3D(0, 0, 0), geo3dml::Point3D(1, 2, 3)).IsEmpty());
}

TEST(NumericFixesTest, StyleRuleEqualToMatchesLargeDouble) {
	geo3dml::Field fieldDef;
	fieldDef.Name("depth").DataType(geo3dml::Field::Double);
	geo3dml::FieldValue value("depth", 1234567.89);
	geo3dml::StyleRuleEqualTo rule(fieldDef, &value);
	EXPECT_DOUBLE_EQ(std::strtod(rule.GetValueLiteral().c_str(), nullptr), 1234567.89);
	geo3dml::Feature feature;
	feature.SetField(value);
	EXPECT_TRUE(rule.DoesFeatureMatch(&feature));
	geo3dml::FieldValue other("depth", 9999999.0);
	geo3dml::Feature otherFeature;
	otherFeature.SetField(other);
	EXPECT_FALSE(rule.DoesFeatureMatch(&otherFeature));
}

TEST(NumericFixesTest, StyleRuleEqualToMatchesSmallDouble) {
	geo3dml::Field fieldDef;
	fieldDef.Name("ratio").DataType(geo3dml::Field::Double);
	geo3dml::FieldValue value("ratio", 0.123456789);
	geo3dml::StyleRuleEqualTo rule(fieldDef, &value);
	geo3dml::Feature feature;
	feature.SetField(value);
	EXPECT_TRUE(rule.DoesFeatureMatch(&feature));
}

TEST(NumericFixesTest, FieldValueMismatchedReadsReturnDefault) {
	geo3dml::FieldValue text("t", std::string("abc"));
	EXPECT_DOUBLE_EQ(text.GetDouble(), 0.0);
	EXPECT_EQ(text.GetInt(), 0);
	EXPECT_FALSE(text.GetBool());
	EXPECT_EQ(text.GetString(), "abc");
	geo3dml::FieldValue number("d", 2.5);
	EXPECT_EQ(number.GetString(), "");
	EXPECT_EQ(number.GetInt(), 0);
	EXPECT_FALSE(number.GetBool());
	EXPECT_DOUBLE_EQ(number.GetDouble(), 2.5);
	geo3dml::FieldValue flag("b", true);
	EXPECT_DOUBLE_EQ(flag.GetDouble(), 0.0);
	EXPECT_TRUE(flag.GetBool());
	geo3dml::FieldValue count("i", 42);
	EXPECT_DOUBLE_EQ(count.GetDouble(), 0.0);
	EXPECT_EQ(count.GetInt(), 42);
}

TEST(NumericFixesTest, FieldNoDataAsBool) {
	geo3dml::Field field;
	field.DataType(geo3dml::Field::Boolean);
	field.NoDataValue("false");
	EXPECT_FALSE(field.NoDataAsBool());
	field.NoDataValue("FALSE");
	EXPECT_FALSE(field.NoDataAsBool());
	field.NoDataValue("False");
	EXPECT_FALSE(field.NoDataAsBool());
	field.NoDataValue("0");
	EXPECT_FALSE(field.NoDataAsBool());
	field.NoDataValue("");
	EXPECT_FALSE(field.NoDataAsBool());
	field.NoDataValue("true");
	EXPECT_TRUE(field.NoDataAsBool());
	field.NoDataValue("1");
	EXPECT_TRUE(field.NoDataAsBool());
}

TEST(NumericFixesTest, UuidTypeRecognizesVersions) {
	uuid id;
	uuid0_generate(&id);
	EXPECT_EQ(uuid_type(&id), 0);
	uuid4_generate(&id);
	EXPECT_EQ(uuid_type(&id), 4);
	id.bytes[6] = static_cast<unsigned char>((id.bytes[6] & 0x0F) | 0x30);
	id.bytes[8] = static_cast<unsigned char>((id.bytes[8] & 0x0F) | 0x80);
	EXPECT_EQ(uuid_type(&id), 3);
	id.bytes[6] = static_cast<unsigned char>((id.bytes[6] & 0x0F) | 0x50);
	EXPECT_EQ(uuid_type(&id), 5);
}

TEST(NumericFixesTest, NewIDFormatAndUniqueness) {
	std::string first = geo3dml::Object::NewID();
	std::string second = geo3dml::Object::NewID();
	ASSERT_EQ(first.size(), 36u);
	ASSERT_EQ(second.size(), 36u);
	EXPECT_NE(first, second);
	EXPECT_EQ(first[8], '-');
	EXPECT_EQ(first[13], '-');
	EXPECT_EQ(first[18], '-');
	EXPECT_EQ(first[23], '-');
	EXPECT_NE(first.find_first_of("0123456789abcdef"), std::string::npos);
}

TEST(NumericFixesTest, FactoryMultiTINNameRoundTrip) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Geometry* geometry = factory.NewGeometry("MultiTIN");
	ASSERT_NE(geometry, nullptr);
	EXPECT_EQ(geo3dml::ObjectFactory::TypeNameOfGeometry(geometry), "MultiTIN");
	delete geometry;
	geo3dml::Geometry* lowerCase = factory.NewGeometry("multitin");
	ASSERT_NE(lowerCase, nullptr);
	EXPECT_EQ(geo3dml::ObjectFactory::TypeNameOfGeometry(lowerCase), "MultiTIN");
	delete lowerCase;
}