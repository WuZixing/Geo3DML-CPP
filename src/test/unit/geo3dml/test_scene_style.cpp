#include <gtest/gtest.h>
#include <geo3dml/SceneStyle.h>
#include <geo3dml/Color.h>
#include <geo3dml/Light.h>
#include <thread>
#include <vector>

TEST(SceneStyleTest, BackgroundColorAndLightLimit) {
	geo3dml::SceneStyle style;
	style.SetBackgroundColor(geo3dml::Color(0.1, 0.2, 0.3));
	EXPECT_NEAR(style.GetBackgroundColor().R(), 0.1, 0.005);
	EXPECT_NEAR(style.GetBackgroundColor().G(), 0.2, 0.005);
	EXPECT_NEAR(style.GetBackgroundColor().B(), 0.3, 0.005);
	for (int i = 0; i < 10; ++i) {
		geo3dml::Light light;
		light.Switch(true);
		style.AddLight(light);
	}
	EXPECT_EQ(style.GetLightCount(), 8);
	EXPECT_TRUE(style.GetLightAt(0).IsOn());
	geo3dml::Light outOfRange = style.GetLightAt(99);
	EXPECT_TRUE(outOfRange.IsOn());
	EXPECT_EQ(outOfRange.GetType(), geo3dml::Light::Light_Unknown);
	EXPECT_EQ(style.GetLightAt(-1).GetType(), geo3dml::Light::Light_Unknown);
}

TEST(SceneStyleTest, ConcurrentAccessIsSafe) {
	geo3dml::SceneStyle style;
	std::vector<std::thread> workers;
	for (int t = 0; t < 4; ++t) {
		workers.emplace_back([&style]() {
			for (int i = 0; i < 200; ++i) {
				geo3dml::Light light;
				style.AddLight(light);
				style.SetBackgroundColor(geo3dml::Color(0.5, 0.5, 0.5));
				style.GetBackgroundColor();
				int count = style.GetLightCount();
				if (count > 0) {
					style.GetLightAt(count - 1);
				}
			}
		});
	}
	for (auto& worker : workers) {
		worker.join();
	}
	EXPECT_LE(style.GetLightCount(), 8);
}