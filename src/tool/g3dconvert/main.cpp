// UTF-8编码

#include <g3dsqlite/Reader.h>
#include <g3dsqlite/Writer.h>
#include <g3dxml/XMLReader.h>
#include <geo3dml/Model.h>
#include <geo3dml/Project.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include "Container.h"
#include "Validator.h"
#include "XMLExport.h"

namespace {

	void PrintUsage() {
		std::cout << "用法:\n"
			<< "  g3dconvert xml2gpkg <input.xml> <output.gpkg> [选项]\n"
			<< "  g3dconvert gpkg2xml <input.gpkg> <output.xml>\n"
			<< "  g3dconvert validate <input.gpkg>\n"
			<< "\nxml2gpkg选项:\n"
			<< "  --schema-version <1.0|2.0|2.x>  源数据标准版本（缺省按文件命名空间探测）\n"
			<< "  --no-compress                   不启用BLOB压缩\n"
			<< "  --no-index                      不建立空间索引\n"
			<< "  --no-embed-textures             不内嵌纹理图片\n"
			<< "  --preview                       为TIN/MultiTIN写降级预览几何\n"
			<< "  --chunk-threshold-mb <N>        属性值BLOB分块阈值（缺省32）\n";
	}

	g3dxml::SchemaVersion DetectSchemaVersionFromXML(const std::string& xmlFilePath) {
		std::ifstream file(xmlFilePath, std::ios::binary);
		if (!file.is_open()) {
			return g3dxml::Schema_2_x;
		}
		char buffer[8192];
		file.read(buffer, sizeof(buffer));
		std::string header(buffer, static_cast<size_t>(file.gcount()));
		if (header.find("http://www.cgs.gov.cn/geo3dml") != std::string::npos
			|| header.find("https://www.cgs.gov.cn/geo3dml") != std::string::npos) {
			return g3dxml::Schema_1_0;
		}
		if (header.find("iheg.cgs.gov.cn/Standard/geo3dml/2.x") != std::string::npos) {
			return g3dxml::Schema_2_x;
		}
		if (header.find("iheg.cgs.gov.cn/Standard/geo3dml") != std::string::npos) {
			return g3dxml::Schema_2_0;
		}
		return g3dxml::Schema_2_x;
	}

	int ConvertXMLToGeoPackage(int argc, char** argv) {
		if (argc < 4) {
			PrintUsage();
			return 1;
		}
		std::string inputPath = argv[2];
		std::string outputPath = argv[3];
		g3dsqlite::WriteOptions options;
		options.schemaVersion = DetectSchemaVersionFromXML(inputPath);
		for (int i = 4; i < argc; ++i) {
			std::string argument = argv[i];
			if (argument == "--schema-version" && i + 1 < argc) {
				options.schemaVersion = g3dxml::StringToSchemaVersion(argv[++i]);
				if (options.schemaVersion == g3dxml::Schema_Unknown) {
					std::cerr << "非法的标准版本：" << argv[i] << std::endl;
					return 1;
				}
			} else if (argument == "--no-compress") {
				options.compressBlobs = false;
			} else if (argument == "--no-index") {
				options.buildSpatialIndex = false;
			} else if (argument == "--no-embed-textures") {
				options.embedTextures = false;
			} else if (argument == "--preview") {
				options.previewGeometry = true;
			} else if (argument == "--chunk-threshold-mb" && i + 1 < argc) {
				options.chunkThresholdMB = std::stoi(argv[++i]);
			} else {
				std::cerr << "无法识别的选项：" << argument << std::endl;
				PrintUsage();
				return 1;
			}
		}
		options.sourceDirectory = std::filesystem::path(inputPath).parent_path().string();
		g3dxml::XMLReader xmlReader;
		std::unique_ptr<geo3dml::Object> object(xmlReader.LoadXMLFile(inputPath));
		if (object == nullptr) {
			std::cerr << "读取XML失败：" << xmlReader.Error() << std::endl;
			return 1;
		}
		g3dsqlite::Writer writer;
		bool written = false;
		geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(object.get());
		geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(object.get());
		if (project != nullptr) {
			written = writer.WriteProject(*project, outputPath, options);
		} else if (model != nullptr) {
			written = writer.WriteModel(*model, outputPath, options);
		} else {
			std::cerr << "XML中无工程或模型对象" << std::endl;
			return 1;
		}
		if (!written) {
			std::cerr << "写入GeoPackage失败：" << writer.Error() << std::endl;
			return 1;
		}
		std::cout << "已写入 " << outputPath << std::endl;
		return 0;
	}

	int ConvertGeoPackageToXML(int argc, char** argv) {
		if (argc < 4) {
			PrintUsage();
			return 1;
		}
		std::string errorMessage;
		if (!g3dsqlite::ExportGeoPackageToXML(argv[2], argv[3], errorMessage)) {
			std::cerr << errorMessage << std::endl;
			return 1;
		}
		std::cout << "已写入 " << argv[3] << std::endl;
		return 0;
	}

	int ValidateGeoPackage(int argc, char** argv) {
		if (argc < 3) {
			PrintUsage();
			return 1;
		}
		g3dsqlite::Container container;
		if (!container.Open(argv[2], true)) {
			std::cerr << "打开GeoPackage失败：" << container.Error() << std::endl;
			return 1;
		}
		g3dsqlite::Validator validator(container);
		if (!validator.Validate()) {
			std::cerr << validator.Error() << std::endl;
			return 1;
		}
		std::cout << "合规校验通过" << std::endl;
		return 0;
	}

}

int main(int argc, char** argv) {
	if (argc < 2) {
		PrintUsage();
		return 1;
	}
	std::string command = argv[1];
	if (command == "xml2gpkg") {
		return ConvertXMLToGeoPackage(argc, argv);
	}
	if (command == "gpkg2xml") {
		return ConvertGeoPackageToXML(argc, argv);
	}
	if (command == "validate") {
		return ValidateGeoPackage(argc, argv);
	}
	PrintUsage();
	return 1;
}
