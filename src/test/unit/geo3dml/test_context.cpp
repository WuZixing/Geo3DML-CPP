#include <gtest/gtest.h>
#include <geo3dml/Context.h>
#include <geo3dml/DefaultObjectFactory.h>

namespace {
	class TestableContext : public geo3dml::Context {
	public:
		using geo3dml::Context::Context;
		using geo3dml::Context::SetStatus;
	};
}

TEST(ContextTest, FreshContextIsOK) {
	geo3dml::DefaultObjectFactory factory;
	TestableContext context(&factory);
	EXPECT_TRUE(context.IsOK());
	EXPECT_TRUE(context.Error().empty());
	EXPECT_TRUE(context.IsDone());
	EXPECT_EQ(context.GetGeo3DMLObject(), nullptr);
}

TEST(ContextTest, SetStatus) {
	geo3dml::DefaultObjectFactory factory;
	TestableContext context(&factory);
	context.SetStatus(false, "something wrong");
	EXPECT_FALSE(context.IsOK());
	EXPECT_EQ(context.Error(), "something wrong");
	context.SetStatus(true);
	EXPECT_TRUE(context.IsOK());
	EXPECT_TRUE(context.Error().empty());
}

TEST(ContextTest, SetDone) {
	geo3dml::DefaultObjectFactory factory;
	TestableContext context(&factory);
	context.SetDone(false);
	EXPECT_FALSE(context.IsDone());
	context.SetDone(true);
	EXPECT_TRUE(context.IsDone());
}