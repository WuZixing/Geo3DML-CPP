#include <gtest/gtest.h>
#include <geo3dml/Field.h>
#include <geo3dml/FieldValue.h>

TEST(FieldTest, FluentAccessors) {
	geo3dml::Field field;
	field.Name("porosity").Label("孔隙度").DataType(geo3dml::Field::Double)
		.Uom("%").Definition("岩石孔隙体积占比").Description("示例字段");
	EXPECT_EQ(field.Name(), "porosity");
	EXPECT_EQ(field.Label(), "孔隙度");
	EXPECT_EQ(field.DataType(), geo3dml::Field::Double);
	EXPECT_EQ(field.Uom(), "%");
	EXPECT_EQ(field.Definition(), "岩石孔隙体积占比");
	EXPECT_EQ(field.Description(), "示例字段");
}

TEST(FieldTest, ValueTypeNamesRoundTrip) {
	const geo3dml::Field::ValueType types[] = {
		geo3dml::Field::Text, geo3dml::Field::Integer, geo3dml::Field::Double,
		geo3dml::Field::Boolean, geo3dml::Field::Category
	};
	for (auto t : types) {
		std::string name = geo3dml::Field::ValueTypeToName(t);
		EXPECT_FALSE(name.empty());
		EXPECT_EQ(geo3dml::Field::NameToValueType(name), t);
	}
}

TEST(FieldTest, CopyConstructionCopiesDefinition) {
	geo3dml::Field field;
	field.Name("porosity").Label("孔隙度").DataType(geo3dml::Field::Double)
		.Uom("%").Definition("岩石孔隙体积占比").Description("示例字段");
	geo3dml::Field copy(field);
	EXPECT_EQ(copy.Name(), field.Name());
	EXPECT_EQ(copy.Label(), field.Label());
	EXPECT_EQ(copy.DataType(), field.DataType());
	EXPECT_EQ(copy.Uom(), field.Uom());
	EXPECT_EQ(copy.Definition(), field.Definition());
	EXPECT_EQ(copy.Description(), field.Description());
}

TEST(FieldTest, CopyConstructionPreservesNoDataValue) {
	geo3dml::Field field;
	field.Name("depth").DataType(geo3dml::Field::Double).NoDataValue("-999.5");
	geo3dml::Field copy(field);
	EXPECT_EQ(copy.NoDataValue(), "-999.5");
	EXPECT_DOUBLE_EQ(copy.NoDataAsDouble(), -999.5);
}

TEST(FieldTest, NoDataConversions) {
	geo3dml::Field field;
	field.DataType(geo3dml::Field::Double).NoDataValue("-999.5");
	EXPECT_DOUBLE_EQ(field.NoDataAsDouble(), -999.5);
	field.DataType(geo3dml::Field::Integer).NoDataValue("-999");
	EXPECT_EQ(field.NoDataAsInt(), -999);
}

TEST(FieldValueTest, TypedConstruction) {
	geo3dml::FieldValue boolValue("flag", true);
	EXPECT_EQ(boolValue.FieldName(), "flag");
	EXPECT_EQ(boolValue.ValueType(), geo3dml::Field::Boolean);
	EXPECT_TRUE(boolValue.IsBool());
	EXPECT_TRUE(boolValue.GetBool());

	geo3dml::FieldValue intValue("count", 42);
	EXPECT_EQ(intValue.ValueType(), geo3dml::Field::Integer);
	EXPECT_TRUE(intValue.IsInt());
	EXPECT_EQ(intValue.GetInt(), 42);

	geo3dml::FieldValue doubleValue("depth", 12.5);
	EXPECT_EQ(doubleValue.ValueType(), geo3dml::Field::Double);
	EXPECT_TRUE(doubleValue.IsDouble());
	EXPECT_DOUBLE_EQ(doubleValue.GetDouble(), 12.5);

	geo3dml::FieldValue textValue("name", std::string("钻孔ZK0"));
	EXPECT_EQ(textValue.ValueType(), geo3dml::Field::Text);
	EXPECT_TRUE(textValue.IsString());
	EXPECT_EQ(textValue.GetString(), "钻孔ZK0");
}

TEST(FieldValueTest, SettersSwitchType) {
	geo3dml::FieldValue value("field");
	value.SetInt(7);
	EXPECT_TRUE(value.IsInt());
	EXPECT_EQ(value.GetInt(), 7);
	value.SetDouble(1.25);
	EXPECT_TRUE(value.IsDouble());
	EXPECT_DOUBLE_EQ(value.GetDouble(), 1.25);
	value.SetBool(false);
	EXPECT_TRUE(value.IsBool());
	EXPECT_FALSE(value.GetBool());
	value.SetString("text");
	EXPECT_TRUE(value.IsString());
	EXPECT_EQ(value.GetString(), "text");
	value.SetFieldName("renamed");
	EXPECT_EQ(value.FieldName(), "renamed");
}

TEST(FieldValueTest, CopyPreservesValue) {
	geo3dml::FieldValue textValue("name", std::string("原始值"));
	geo3dml::FieldValue copy(textValue);
	EXPECT_EQ(copy.FieldName(), "name");
	EXPECT_EQ(copy.GetString(), "原始值");
	geo3dml::FieldValue assigned;
	assigned = textValue;
	EXPECT_EQ(assigned.GetString(), "原始值");
	geo3dml::FieldValue doubleValue("depth", 3.5);
	geo3dml::FieldValue doubleCopy(doubleValue);
	EXPECT_DOUBLE_EQ(doubleCopy.GetDouble(), 3.5);
}

TEST(FieldValueTest, IsTrue) {
	EXPECT_TRUE(geo3dml::FieldValue::IsTrue("1"));
	EXPECT_TRUE(geo3dml::FieldValue::IsTrue("true"));
	EXPECT_FALSE(geo3dml::FieldValue::IsTrue("0"));
	EXPECT_FALSE(geo3dml::FieldValue::IsTrue("false"));
	EXPECT_FALSE(geo3dml::FieldValue::IsTrue(""));
}