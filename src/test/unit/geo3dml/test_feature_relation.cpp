#include <gtest/gtest.h>
#include <geo3dml/FeatureRelation.h>

using geo3dml::FeatureRelation;

TEST(FeatureRelationTest, NameToRelationType) {
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("GeologicalHistory"), FeatureRelation::RelationType::GEOLOGICAL_HISTORY);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("ContactRelation"), FeatureRelation::RelationType::CONTACT);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("IntrusiveRelation"), FeatureRelation::RelationType::INTRUSIVE);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("GeologicalStructure"), FeatureRelation::RelationType::GEOLOGICAL_STRUCTURE);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("AggregationRelation"), FeatureRelation::RelationType::AGGREGATION);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("BoundaryRelation"), FeatureRelation::RelationType::BOUNDARY);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("GeoFeatureRelation"), FeatureRelation::RelationType::GENERAL);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType("UnknownRelation"), FeatureRelation::RelationType::GENERAL);
	EXPECT_EQ(FeatureRelation::NameToFeatureRelationType(""), FeatureRelation::RelationType::GENERAL);
}

TEST(FeatureRelationTest, RelationTypeToNameRoundTrip) {
	const FeatureRelation::RelationType types[] = {
		FeatureRelation::RelationType::GENERAL,
		FeatureRelation::RelationType::GEOLOGICAL_HISTORY,
		FeatureRelation::RelationType::CONTACT,
		FeatureRelation::RelationType::INTRUSIVE,
		FeatureRelation::RelationType::GEOLOGICAL_STRUCTURE,
		FeatureRelation::RelationType::AGGREGATION,
		FeatureRelation::RelationType::BOUNDARY
	};
	for (auto t : types) {
		std::string name = FeatureRelation::FeatureRelationTypeToName(t);
		EXPECT_FALSE(name.empty());
		EXPECT_EQ(FeatureRelation::NameToFeatureRelationType(name), t);
	}
}

TEST(FeatureRelationTest, InstanceProperties) {
	FeatureRelation relation(FeatureRelation::RelationType::CONTACT);
	EXPECT_EQ(relation.GetRelationType(), FeatureRelation::RelationType::CONTACT);
	relation.SetName("接触关系实例").SetSourceFeatureId("feature-a").SetSourceRole("上覆地层").SetTargetRole("下伏地层");
	EXPECT_EQ(relation.GetName(), "接触关系实例");
	EXPECT_EQ(relation.GetSourceFeatureId(), "feature-a");
	EXPECT_EQ(relation.GetSourceRole(), "上覆地层");
	EXPECT_EQ(relation.GetTargetRole(), "下伏地层");
	EXPECT_EQ(relation.GetTargetFeatureCount(), 0);
	relation.AddTargetFeatureId("feature-b");
	relation.AddTargetFeatureId("feature-c");
	ASSERT_EQ(relation.GetTargetFeatureCount(), 2);
	EXPECT_EQ(relation.GetTargetFeatureId(0), "feature-b");
	EXPECT_EQ(relation.GetTargetFeatureId(1), "feature-c");
}