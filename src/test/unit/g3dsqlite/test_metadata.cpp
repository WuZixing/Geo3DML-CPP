#include <gtest/gtest.h>

#include <g3dxml/XMLMetadataIO.h>
#include <filesystem>
#include <string>

#include "Container.h"
#include "MetadataStore.h"
#include "SQLiteConnection.h"
#include "TestEnv.h"

namespace {

	class MetadataStoreTest : public ::testing::Test {
	protected:
		void SetUp() override {
			filePath_ = (g3dtest::TempOutputDir() / (::testing::UnitTest::GetInstance()->current_test_info()->name() + std::string(".gpkg"))).string();
			std::filesystem::remove(filePath_);
			ASSERT_TRUE(container_.Create(filePath_)) << container_.Error();
		}

		void TearDown() override {
			container_.Close();
			std::filesystem::remove(filePath_);
		}

		int QueryInt(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnInt(0);
		}

		std::string QueryText(const std::string& sql) {
			g3dsqlite::SQLiteStatement statement;
			EXPECT_TRUE(container_.Connection().Prepare(sql, statement));
			EXPECT_EQ(statement.Step(), g3dsqlite::StepResult::Row);
			return statement.ColumnText(0);
		}

		geo3dml::ProjectMetadata MakeProjectMetadata() {
			geo3dml::ProjectMetadata metadata;
			metadata.SetDescription("示例工程<描述>&\"测试\"");
			metadata.SetProjectName("示例工程");
			metadata.SetProjectCode("P-2026-001");
			metadata.SetStartDate("2026-01-01");
			metadata.SetCompleteDate("2026-12-31");
			metadata.SetContractor("示例承包商");
			metadata.SetResponsibleIndividualName("张三");
			metadata.SetResponsibleOrganisationName("示例单位");
			metadata.SetContactPhone("010-12345678");
			metadata.SetContactAddress("北京市示例路1号");
			metadata.SetContactEmail("zhangsan@example.com");
			return metadata;
		}

		geo3dml::ModelMetadata MakeModelMetadata() {
			geo3dml::ModelMetadata metadata;
			metadata.SetDescription("示例模型");
			metadata.SetDateStamp("2013-11-13T14:20:33", true);
			metadata.SetVersion("1.0");
			metadata.SetToolName("示例建模工具");
			metadata.SetToolVersion("v2.0");
			metadata.SetTopicCategory("工程地质");
			metadata.SetCoordRefSysID("EPSG");
			metadata.SetCoordRefSysParam("4526");
			metadata.SetVerticalRefSysCategory("国家高程系");
			metadata.SetVerticalRefSysValue("1985年国家高程系");
			metadata.SetResponsibleIndividualName("李四");
			metadata.SetResponsibleOrganisationName("示例研究院");
			metadata.SetContactPhone("027-87654321");
			metadata.SetContactAddress("武汉市示例路2号");
			metadata.SetContactEmail("lisi@example.com");
			return metadata;
		}

		std::string filePath_;
		g3dsqlite::Container container_;
	};

	TEST_F(MetadataStoreTest, EnsureSchemaCreatesTablesAndRegistration) {
		g3dsqlite::MetadataStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN ('gpkg_metadata', 'gpkg_metadata_reference');"), 2);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'gpkg_metadata' AND column_name IS NULL AND extension_name = 'gpkg_metadata' AND scope = 'read-write';"), 1);
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE table_name = 'gpkg_metadata_reference' AND column_name IS NULL AND extension_name = 'gpkg_metadata' AND scope = 'read-write';"), 1);
		EXPECT_TRUE(store.EnsureSchema());
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_extensions WHERE extension_name = 'gpkg_metadata';"), 2);
	}

	TEST_F(MetadataStoreTest, ProjectMetadataRoundTrip) {
		g3dsqlite::MetadataStore store(container_);
		geo3dml::ProjectMetadata original = MakeProjectMetadata();
		std::int64_t metadataId = 0;
		ASSERT_TRUE(store.WriteProjectMetadata(original, g3dxml::Schema_2_x, metadataId)) << store.Error();
		EXPECT_GT(metadataId, 0);
		EXPECT_EQ(QueryText("SELECT md_scope FROM gpkg_metadata WHERE id = " + std::to_string(metadataId) + ";"), "dataset");
		EXPECT_EQ(QueryText("SELECT mime_type FROM gpkg_metadata WHERE id = " + std::to_string(metadataId) + ";"), "text/xml");
		EXPECT_EQ(QueryText("SELECT md_standard_uri FROM gpkg_metadata WHERE id = " + std::to_string(metadataId) + ";"), "http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x");
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_metadata_reference WHERE reference_scope = 'geopackage' AND table_name IS NULL AND row_id_value IS NULL AND md_parent_id IS NULL AND md_file_id = " + std::to_string(metadataId) + ";"), 1);
		std::string timestamp = QueryText("SELECT timestamp FROM gpkg_metadata_reference WHERE md_file_id = " + std::to_string(metadataId) + ";");
		ASSERT_EQ(timestamp.size(), 24u);
		EXPECT_EQ(timestamp[10], 'T');
		EXPECT_EQ(timestamp[23], 'Z');
		std::string fragment = QueryText("SELECT metadata FROM gpkg_metadata WHERE id = " + std::to_string(metadataId) + ";");
		EXPECT_EQ(fragment.substr(0, 16), "<Metadata xmlns=");

		geo3dml::ProjectMetadata restored;
		ASSERT_TRUE(store.ReadProjectMetadata(restored)) << store.Error();
		EXPECT_EQ(restored.GetDescription(), original.GetDescription());
		EXPECT_EQ(restored.GetProjectName(), original.GetProjectName());
		EXPECT_EQ(restored.GetProjectCode(), original.GetProjectCode());
		EXPECT_EQ(restored.GetStartDate(), original.GetStartDate());
		EXPECT_EQ(restored.GetCompleteDate(), original.GetCompleteDate());
		EXPECT_EQ(restored.GetContractor(), original.GetContractor());
		EXPECT_EQ(restored.GetResponsibleIndividualName(), original.GetResponsibleIndividualName());
		EXPECT_EQ(restored.GetResponsibleOrganisationName(), original.GetResponsibleOrganisationName());
		EXPECT_EQ(restored.GetContactPhone(), original.GetContactPhone());
		EXPECT_EQ(restored.GetContactAddress(), original.GetContactAddress());
		EXPECT_EQ(restored.GetContactEmail(), original.GetContactEmail());
	}

	TEST_F(MetadataStoreTest, ModelMetadataRoundTripWithParent) {
		g3dsqlite::MetadataStore store(container_);
		std::int64_t projectMetadataId = 0;
		ASSERT_TRUE(store.WriteProjectMetadata(MakeProjectMetadata(), g3dxml::Schema_2_x, projectMetadataId)) << store.Error();
		geo3dml::ModelMetadata original = MakeModelMetadata();
		std::int64_t modelMetadataId = 0;
		ASSERT_TRUE(store.WriteModelMetadata(original, g3dxml::Schema_2_x, 7, projectMetadataId, modelMetadataId)) << store.Error();
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_metadata_reference WHERE reference_scope = 'row' AND table_name = 'g3d_model' AND row_id_value = 7 AND md_file_id = " + std::to_string(modelMetadataId) + " AND md_parent_id = " + std::to_string(projectMetadataId) + ";"), 1);

		geo3dml::ModelMetadata restored;
		ASSERT_TRUE(store.ReadModelMetadata(7, restored)) << store.Error();
		EXPECT_EQ(restored.GetDescription(), original.GetDescription());
		bool isDateTime = false;
		EXPECT_EQ(restored.GetDateStamp(isDateTime), original.GetDateStamp(isDateTime));
		EXPECT_TRUE(isDateTime);
		EXPECT_EQ(restored.GetVersion(), original.GetVersion());
		EXPECT_EQ(restored.GetToolName(), original.GetToolName());
		EXPECT_EQ(restored.GetToolVersion(), original.GetToolVersion());
		EXPECT_EQ(restored.GetTopicCategory(), original.GetTopicCategory());
		EXPECT_EQ(restored.GetCoordRefSysID(), original.GetCoordRefSysID());
		EXPECT_EQ(restored.GetCoordRefSysParam(), original.GetCoordRefSysParam());
		EXPECT_EQ(restored.GetVerticalRefSysCategory(), original.GetVerticalRefSysCategory());
		EXPECT_EQ(restored.GetVerticalRefSysValue(), original.GetVerticalRefSysValue());
		EXPECT_EQ(restored.GetResponsibleIndividualName(), original.GetResponsibleIndividualName());
		EXPECT_EQ(restored.GetResponsibleOrganisationName(), original.GetResponsibleOrganisationName());
		EXPECT_EQ(restored.GetContactPhone(), original.GetContactPhone());
		EXPECT_EQ(restored.GetContactAddress(), original.GetContactAddress());
		EXPECT_EQ(restored.GetContactEmail(), original.GetContactEmail());
	}

	TEST_F(MetadataStoreTest, StandaloneModelHasNullParent) {
		g3dsqlite::MetadataStore store(container_);
		std::int64_t modelMetadataId = 0;
		ASSERT_TRUE(store.WriteModelMetadata(MakeModelMetadata(), g3dxml::Schema_1_0, 1, 0, modelMetadataId)) << store.Error();
		EXPECT_EQ(QueryText("SELECT md_standard_uri FROM gpkg_metadata WHERE id = " + std::to_string(modelMetadataId) + ";"), "http://www.cgs.gov.cn/geo3dml");
		EXPECT_EQ(QueryInt("SELECT COUNT(*) FROM gpkg_metadata_reference WHERE md_file_id = " + std::to_string(modelMetadataId) + " AND md_parent_id IS NULL;"), 1);
		geo3dml::ModelMetadata restored;
		ASSERT_TRUE(store.ReadModelMetadata(1, restored)) << store.Error();
		EXPECT_EQ(restored.GetCoordRefSysParam(), "4526");
		EXPECT_EQ(restored.GetVerticalRefSysValue(), "1985年国家高程系");
	}

	TEST_F(MetadataStoreTest, DateOnlyStampRoundTrip) {
		g3dsqlite::MetadataStore store(container_);
		geo3dml::ModelMetadata original;
		original.SetDateStamp("2013-11-13", false);
		std::int64_t modelMetadataId = 0;
		ASSERT_TRUE(store.WriteModelMetadata(original, g3dxml::Schema_2_x, 1, 0, modelMetadataId)) << store.Error();
		geo3dml::ModelMetadata restored;
		ASSERT_TRUE(store.ReadModelMetadata(1, restored)) << store.Error();
		bool isDateTime = true;
		EXPECT_EQ(restored.GetDateStamp(isDateTime), "2013-11-13");
		EXPECT_FALSE(isDateTime);
	}

	TEST_F(MetadataStoreTest, ReadAbsentMetadataKeepsObjectUnchanged) {
		g3dsqlite::MetadataStore store(container_);
		ASSERT_TRUE(store.EnsureSchema()) << store.Error();
		geo3dml::ProjectMetadata projectMetadata;
		EXPECT_TRUE(store.ReadProjectMetadata(projectMetadata));
		EXPECT_TRUE(projectMetadata.IsEmpty());
		geo3dml::ModelMetadata modelMetadata;
		EXPECT_TRUE(store.ReadModelMetadata(999, modelMetadata));
		EXPECT_TRUE(modelMetadata.IsEmpty());
	}

	TEST_F(MetadataStoreTest, DenormalizedColumnsExtraction) {
		g3dsqlite::ProjectMetadataColumns projectColumns = g3dsqlite::ExtractProjectMetadataColumns(MakeProjectMetadata());
		EXPECT_EQ(projectColumns.projectName, "示例工程");
		EXPECT_EQ(projectColumns.projectCode, "P-2026-001");
		EXPECT_EQ(projectColumns.startDate, "2026-01-01");
		EXPECT_EQ(projectColumns.completeDate, "2026-12-31");
		EXPECT_EQ(projectColumns.contractor, "示例承包商");
		EXPECT_EQ(projectColumns.responsibleIndividual, "张三");
		EXPECT_EQ(projectColumns.responsibleOrganisation, "示例单位");
		EXPECT_EQ(projectColumns.contactPhone, "010-12345678");
		EXPECT_EQ(projectColumns.contactAddress, "北京市示例路1号");
		EXPECT_EQ(projectColumns.contactEmail, "zhangsan@example.com");

		g3dsqlite::ModelMetadataColumns modelColumns = g3dsqlite::ExtractModelMetadataColumns(MakeModelMetadata());
		EXPECT_EQ(modelColumns.dateStamp, "2013-11-13T14:20:33");
		EXPECT_EQ(modelColumns.dateStampIsDateTime, 1);
		EXPECT_EQ(modelColumns.version, "1.0");
		EXPECT_EQ(modelColumns.toolName, "示例建模工具");
		EXPECT_EQ(modelColumns.toolVersion, "v2.0");
		EXPECT_EQ(modelColumns.topicCategory, "工程地质");
		EXPECT_EQ(modelColumns.crsId, "EPSG");
		EXPECT_EQ(modelColumns.description, "示例模型");
		EXPECT_EQ(modelColumns.responsibleIndividual, "李四");
	}

	TEST_F(MetadataStoreTest, FragmentParsesStandaloneViaXMLMetadataIO) {
		g3dxml::XMLMetadataIO metadataIO;
		std::string fragment;
		ASSERT_TRUE(metadataIO.WriteModelMetadataFragment(MakeModelMetadata(), g3dxml::Schema_2_x, fragment)) << metadataIO.Error();
		geo3dml::ModelMetadata restored;
		ASSERT_TRUE(metadataIO.ReadModelMetadataFragment(fragment, restored)) << metadataIO.Error();
		EXPECT_EQ(restored.GetToolName(), "示例建模工具");
		EXPECT_EQ(restored.GetTopicCategory(), "工程地质");

		std::string projectFragment;
		ASSERT_TRUE(metadataIO.WriteProjectMetadataFragment(MakeProjectMetadata(), g3dxml::Schema_1_0, projectFragment)) << metadataIO.Error();
		geo3dml::ProjectMetadata restoredProject;
		ASSERT_TRUE(metadataIO.ReadProjectMetadataFragment(projectFragment, restoredProject)) << metadataIO.Error();
		EXPECT_EQ(restoredProject.GetProjectName(), "示例工程");
		EXPECT_EQ(restoredProject.GetResponsibleIndividualName(), "张三");

		geo3dml::ModelMetadata badFragment;
		EXPECT_FALSE(metadataIO.ReadModelMetadataFragment("<NotMetadata/>", badFragment));
	}
}
