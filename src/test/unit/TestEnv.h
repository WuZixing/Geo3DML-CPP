#pragma once

#include <filesystem>
#include <fstream>
#include <string>

namespace g3dtest {

	inline std::filesystem::path DataDir() {
		return std::filesystem::path(TEST_DATA_DIR);
	}

	inline std::filesystem::path Example1Dir() {
		return DataDir() / "example-1";
	}

	inline std::filesystem::path TempOutputDir() {
		std::filesystem::path dir = std::filesystem::temp_directory_path() / "geo3dml-unit-test";
		std::filesystem::create_directories(dir);
		return dir;
	}

	inline std::string WriteTempFile(const std::string& fileName, const std::string& content) {
		std::filesystem::path filePath = TempOutputDir() / fileName;
		std::ofstream file(filePath, std::ios::binary | std::ios::trunc);
		file << content;
		file.close();
		return filePath.string();
	}
}