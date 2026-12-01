// UTF-8编码
#pragma once

#include <string>

#include "SQLiteConnection.h"

namespace g3dsqlite {

	/// @brief GeoPackage容器管理：创建、打开、合规校验与扩展注册。
	/// 容器规范见 doc/geo3dml-3d-extension.md 与 doc/geopackage/geopackage-storage-design.md。
	class Container {
	public:
		/// @brief PRAGMA application_id取值（"GPKG"）。
		static constexpr int ApplicationId = 0x47504B47;
		/// @brief PRAGMA user_version取值（GeoPackage 1.4.0）。
		static constexpr int UserVersion = 10400;

		static const std::string ExtensionName;
		static const std::string ExtensionVersion;
		static const std::string ExtensionDefinitionURI;
		static const std::string MetadataExtensionDefinitionURI;
		static const std::string SchemaExtensionDefinitionURI;
		static const std::string CRSWKTExtensionDefinitionURI;
		static const std::string RTreeExtensionDefinitionURI;
		static const std::string RelatedTablesExtensionDefinitionURI;

		Container();
		~Container();

		/// @brief 创建GeoPackage容器：设置PRAGMA、建核心表、预置CRS行、写g3d_info并注册扩展。
		/// 全流程单事务，失败时删除半成品文件。目标文件已存在时报错。
		bool Create(const std::string& filePath);
		/// @brief 打开已有容器并执行合规校验。
		bool Open(const std::string& filePath, bool readOnly = true);
		/// @brief 容器合规校验（容器级检查项，见设计文档15.1）。
		bool Validate();
		void Close();

		bool IsOK() const;
		std::string Error() const;

		SQLiteConnection& Connection();

		/// @brief 在gpkg_extensions登记扩展。columnName为空串表示登记到表级（column_name为NULL）。
		bool RegisterExtension(const std::string& tableName, const std::string& columnName,
			const std::string& extensionName, const std::string& scope, const std::string& definition);
		/// @brief 查询扩展是否已登记。columnName为空串表示查询表级登记。
		bool IsExtensionRegistered(const std::string& tableName, const std::string& columnName,
			const std::string& extensionName);

	private:
		bool CreateCoreSchema();
		bool SeedSpatialReferenceSystems();
		bool CreateExtensionInfo();
		bool RegisterBuiltinExtensions();
		bool CheckRequiredTables();
		bool CheckRequiredSpatialReferenceSystems();
		bool CheckExtensionInfo();
		bool CheckIntegrity();
		bool TableExists(const std::string& tableName);
		bool QueryInt(const std::string& sql, int& value);
		bool QueryText(const std::string& sql, std::string& value);
		void SetStatus(bool isOK, const std::string& message = "");

		SQLiteConnection connection_;
		bool isOK_;
		std::string errorMessage_;
	};
}
