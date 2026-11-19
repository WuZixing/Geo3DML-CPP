#pragma once

#include <gtest/gtest.h>
#include <g3dxml/XMLReader.h>
#include <g3dxml/XMLWriter.h>
#include <geo3dml/ObjectFactory.h>
#include <geo3dml/Model.h>
#include <geo3dml/FeatureClass.h>
#include <geo3dml/Feature.h>
#include "../TestEnv.h"
#include "../GeometryCompare.h"

namespace g3dtest {

	inline geo3dml::Model* WrapGeometry(geo3dml::ObjectFactory& factory, geo3dml::Geometry* geometry, const std::string& name) {
		geo3dml::Model* model = factory.NewModel();
		model->SetName(name);
		geo3dml::FeatureClass* featureClass = factory.NewFeatureClass();
		featureClass->SetName(name + "-class");
		geo3dml::Feature* feature = factory.NewFeature();
		feature->SetName(name + "-feature");
		feature->SetGeometry(geometry);
		featureClass->AddFeature(feature);
		model->AddFeatureClass(featureClass);
		return model;
	}

	inline std::filesystem::path WriteModelToFile(geo3dml::Model* model, const std::string& fileName) {
		std::filesystem::path filePath = TempOutputDir() / fileName;
		g3dxml::XMLWriter writer;
		EXPECT_TRUE(writer.Write(model, filePath.string(), g3dxml::Schema_2_0)) << writer.Error();
		return filePath;
	}

	inline geo3dml::Model* LoadModelFromFile(const std::filesystem::path& filePath) {
		g3dxml::XMLReader reader;
		geo3dml::Object* loaded = reader.LoadXMLFile(filePath.string());
		EXPECT_TRUE(reader.IsOK()) << reader.Error();
		EXPECT_NE(loaded, nullptr);
		geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(loaded);
		if (model == nullptr) {
			delete loaded;
		}
		return model;
	}

	inline void ExpectModelRoundTrip(geo3dml::Model* model, const std::string& fileName) {
		std::filesystem::path filePath = WriteModelToFile(model, fileName);
		geo3dml::Model* reloaded = LoadModelFromFile(filePath);
		ASSERT_NE(reloaded, nullptr);
		ExpectSameModel(model, reloaded);
		delete reloaded;
	}
}