#include <gtest/gtest.h>
#include <geo3dml/DefaultObjectFactory.h>
#include <geo3dml/FeatureRelation.h>
#include <geo3dml/Annotation.h>
#include <geo3dml/MultiTIN.h>
#include "../../../g3dxml/XMLFeatureRelationWriter.h"
#include "RoundTripHelper.h"
#include <sstream>

TEST(RoundTripPhase2Test, BooleanAndDoubleVertexProperties) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::TIN* tin = factory.NewTIN();
	tin->AppendVertex(0, 0, 0);
	tin->AppendVertex(1, 0, 0);
	tin->AppendVertex(0, 1, 0);
	tin->AppendVertex(1, 1, 0.5);
	tin->AppendTriangle(0, 1, 2);
	tin->AppendTriangle(1, 3, 2);

	geo3dml::ShapeProperty* property = factory.NewShapeProperty();
	geo3dml::Field visible;
	visible.Name("visible").DataType(geo3dml::Field::Boolean);
	property->CheckOrAddFieldAndFillDefaultValues(visible, 4, 0, 0, false, "");
	property->BooleanValue("visible", 0, true);
	property->BooleanValue("visible", 1, false);
	property->BooleanValue("visible", 2, true);
	property->BooleanValue("visible", 3, false);
	geo3dml::Field elevation;
	elevation.Name("elevation").DataType(geo3dml::Field::Double);
	property->CheckOrAddFieldAndFillDefaultValues(elevation, 4, 0.0);
	property->DoubleValue("elevation", 0, 1.5);
	property->DoubleValue("elevation", 1, 2.5);
	property->DoubleValue("elevation", 2, 3.5);
	property->DoubleValue("elevation", 3, 4.5);
	tin->SetProperty(property, geo3dml::ShapeProperty::Vertex);

	geo3dml::Model* model = g3dtest::WrapGeometry(factory, tin, "boolean-property-model");
	g3dtest::ExpectModelRoundTrip(model, "roundtrip-boolean-property.xml");
	delete model;
}

TEST(RoundTripPhase2Test, FeatureRelation) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Model* model = factory.NewModel();
	model->SetName("relation-model");
	geo3dml::FeatureClass* featureClass = factory.NewFeatureClass();
	featureClass->SetName("relation-class");
	geo3dml::Feature* source = factory.NewFeature();
	source->SetName("source-feature");
	geo3dml::Point* sourcePoint = factory.NewPoint();
	sourcePoint->SetPosition(0, 0, 0);
	source->SetGeometry(sourcePoint);
	geo3dml::Feature* target = factory.NewFeature();
	target->SetName("target-feature");
	geo3dml::Point* targetPoint = factory.NewPoint();
	targetPoint->SetPosition(1, 1, 1);
	target->SetGeometry(targetPoint);
	featureClass->AddFeature(source);
	featureClass->AddFeature(target);
	model->AddFeatureClass(featureClass);

	geo3dml::FeatureRelation* relation = new geo3dml::FeatureRelation(geo3dml::FeatureRelation::RelationType::CONTACT);
	relation->SetName("接触关系");
	relation->SetSourceFeatureId(source->GetID());
	relation->SetSourceRole("上覆地层");
	relation->SetTargetRole("下伏地层");
	relation->AddTargetFeatureId(target->GetID());
	model->AddFeatureRelation(relation);

	std::filesystem::path filePath = g3dtest::WriteModelToFile(model, "roundtrip-relation.xml");
	geo3dml::Model* reloaded = g3dtest::LoadModelFromFile(filePath);
	ASSERT_NE(reloaded, nullptr);
	ASSERT_EQ(reloaded->GetFeatureRelationCount(), 1);
	geo3dml::FeatureRelation* reloadedRelation = reloaded->GetFeatureRelation(0);
	ASSERT_NE(reloadedRelation, nullptr);
	EXPECT_EQ(reloadedRelation->GetRelationType(), geo3dml::FeatureRelation::RelationType::CONTACT);
	EXPECT_EQ(reloadedRelation->GetName(), "接触关系");
	EXPECT_EQ(reloadedRelation->GetSourceFeatureId(), source->GetID());
	EXPECT_EQ(reloadedRelation->GetSourceRole(), "上覆地层");
	EXPECT_EQ(reloadedRelation->GetTargetRole(), "下伏地层");
	ASSERT_EQ(reloadedRelation->GetTargetFeatureCount(), 1);
	EXPECT_EQ(reloadedRelation->GetTargetFeatureId(0), target->GetID());
	delete reloaded;
	delete model;
}

TEST(RoundTripPhase2Test, FeatureRelationHrefHasFragmentPrefix) {
	geo3dml::FeatureRelation relation(geo3dml::FeatureRelation::RelationType::CONTACT);
	relation.SetSourceFeatureId("source-id");
	relation.AddTargetFeatureId("target-id");
	std::ostringstream output;
	g3dxml::XMLFeatureRelationWriter writer;
	ASSERT_TRUE(writer.Write(&relation, output)) << writer.Error();
	std::string xml = output.str();
	EXPECT_NE(xml.find("xlink:href=\"#source-id\""), std::string::npos);
	EXPECT_NE(xml.find("xlink:href=\"#target-id\""), std::string::npos);
}

TEST(RoundTripPhase2Test, SpecialCharactersInNamesAndValues) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Model* model = factory.NewModel();
	model->SetName("模型<>&\"'");
	geo3dml::FeatureClass* featureClass = factory.NewFeatureClass();
	featureClass->SetName("要素类&<>");
	geo3dml::Field field;
	field.Name("note").DataType(geo3dml::Field::Text)
		.Label("标签<&>").Definition("定义\"'&").Description("描述<>&").Uom("单位&");
	featureClass->AddField(field);
	geo3dml::Feature* feature = factory.NewFeature();
	feature->SetName("要素<>&\"'");
	feature->SetField(geo3dml::FieldValue("note", std::string("值<>&\"'")));
	geo3dml::Point* point = factory.NewPoint();
	point->SetPosition(1, 2, 3);
	feature->SetGeometry(point);
	featureClass->AddFeature(feature);
	model->AddFeatureClass(featureClass);

	std::filesystem::path filePath = g3dtest::WriteModelToFile(model, "roundtrip-special-chars.xml");
	geo3dml::Model* reloaded = g3dtest::LoadModelFromFile(filePath);
	ASSERT_NE(reloaded, nullptr);
	g3dtest::ExpectSameModel(model, reloaded);
	ASSERT_EQ(reloaded->GetFeatureClassCount(), 1);
	const geo3dml::Field& reloadedField = reloaded->GetFeatureClassAt(0)->GetFieldAt(0);
	EXPECT_EQ(reloadedField.Label(), "标签<&>");
	EXPECT_EQ(reloadedField.Definition(), "定义\"'&");
	EXPECT_EQ(reloadedField.Description(), "描述<>&");
	EXPECT_EQ(reloadedField.Uom(), "单位&");
	delete reloaded;
	delete model;
}

TEST(RoundTripPhase2Test, MultiTINId) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::MultiTIN* multiTIN = factory.NewMultiTIN();
	multiTIN->SetID("multitin-id-001");
	geo3dml::TIN* tin = factory.NewTIN();
	tin->AppendVertex(0, 0, 0);
	tin->AppendVertex(1, 0, 0);
	tin->AppendVertex(0, 1, 0);
	tin->AppendTriangle(0, 1, 2);
	multiTIN->AddTIN(tin);
	delete tin;
	geo3dml::Model* model = g3dtest::WrapGeometry(factory, multiTIN, "multitin-id-model");

	std::filesystem::path filePath = g3dtest::WriteModelToFile(model, "roundtrip-multitin-id.xml");
	geo3dml::Model* reloaded = g3dtest::LoadModelFromFile(filePath);
	ASSERT_NE(reloaded, nullptr);
	g3dtest::ExpectSameModel(model, reloaded);
	geo3dml::Geometry* reloadedGeometry = reloaded->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry();
	ASSERT_NE(reloadedGeometry, nullptr);
	EXPECT_EQ(reloadedGeometry->GetID(), "multitin-id-001");
	delete reloaded;
	delete model;
}

TEST(RoundTripPhase2Test, AnnotationLabels) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Annotation* annotation = factory.NewAnnotation();
	annotation->AddPoint(0, 0, 0);
	annotation->AddPoint(1, 1, 1);
	annotation->SetLabelOfPointAt(0, "标注<&>");
	annotation->SetLabelOfPointAt(1, "plain");
	geo3dml::Model* model = g3dtest::WrapGeometry(factory, annotation, "annotation-model");

	std::filesystem::path filePath = g3dtest::WriteModelToFile(model, "roundtrip-annotation.xml");
	geo3dml::Model* reloaded = g3dtest::LoadModelFromFile(filePath);
	ASSERT_NE(reloaded, nullptr);
	geo3dml::Geometry* geometry = reloaded->GetFeatureClassAt(0)->GetFeatureAt(0)->GetGeometry();
	geo3dml::Annotation* reloadedAnnotation = dynamic_cast<geo3dml::Annotation*>(geometry);
	ASSERT_NE(reloadedAnnotation, nullptr);
	ASSERT_EQ(reloadedAnnotation->GetPointCount(), 2);
	double x = 0, y = 0, z = 0;
	reloadedAnnotation->GetPointAt(1, x, y, z);
	EXPECT_DOUBLE_EQ(x, 1.0);
	EXPECT_DOUBLE_EQ(y, 1.0);
	EXPECT_DOUBLE_EQ(z, 1.0);
	EXPECT_EQ(reloadedAnnotation->GetLabelOfPointAt(0), "标注<&>");
	EXPECT_EQ(reloadedAnnotation->GetLabelOfPointAt(1), "plain");
	delete reloaded;
	delete model;
}

TEST(RoundTripPhase2Test, WriteToInvalidPathFails) {
	geo3dml::DefaultObjectFactory factory;
	geo3dml::Point* point = factory.NewPoint();
	point->SetPosition(0, 0, 0);
	geo3dml::Model* model = g3dtest::WrapGeometry(factory, point, "invalid-path-model");
	std::filesystem::path filePath = g3dtest::TempOutputDir() / "no-such-subdir" / "model.xml";
	g3dxml::XMLWriter writer;
	EXPECT_FALSE(writer.Write(model, filePath.string(), g3dxml::Schema_2_0));
	EXPECT_FALSE(writer.IsOK());
	EXPECT_FALSE(writer.Error().empty());
	delete model;
}