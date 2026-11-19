#include <gtest/gtest.h>
#include <geo3dml/StyleRule.h>
#include <geo3dml/PointSymbolizer.h>

TEST(StyleRuleTest, SetSymbolizerReplacesPrevious) {
	geo3dml::StyleRule rule;
	EXPECT_EQ(rule.GetSymbolizer(), nullptr);
	geo3dml::PointSymbolizer* first = new geo3dml::PointSymbolizer();
	geo3dml::PointSymbolizer* second = new geo3dml::PointSymbolizer();
	rule.SetSymbolizer(first);
	EXPECT_EQ(rule.GetSymbolizer(), first);
	rule.SetSymbolizer(second);
	EXPECT_EQ(rule.GetSymbolizer(), second);
}

TEST(StyleRuleTest, SetSymbolizerSelfAssignmentKeepsObject) {
	geo3dml::StyleRule rule;
	geo3dml::PointSymbolizer* symbolizer = new geo3dml::PointSymbolizer();
	rule.SetSymbolizer(symbolizer);
	rule.SetSymbolizer(symbolizer);
	EXPECT_EQ(rule.GetSymbolizer(), symbolizer);
	symbolizer->SetSize(3.0);
	EXPECT_DOUBLE_EQ(symbolizer->GetSize(), 3.0);
}