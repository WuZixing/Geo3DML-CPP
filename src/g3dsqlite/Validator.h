// UTF-8编码
#pragma once

#include "Container.h"

#include <string>
#include <vector>

namespace g3dsqlite {

	/// @brief GeoPackage容器合规校验器。
	/// 实现 doc/geopackage/geopackage-storage-design.md 第15.1节校验清单：
	/// 容器PRAGMA与必备表、要素表登记、扩展注册完整性、跨表引用与ID唯一性、
	/// 属性场value_count一致性、几何BLOB自洽与Requirement 152空几何编码、
	/// RTree 1.4触发器组与索引包络覆盖、RTE登记一致性。
	/// 校验收集全部问题，不短路（连接级失败除外）。
	class Validator {
	public:
		explicit Validator(Container& container);

		/// @brief 执行全部校验。无问题时返回true。
		bool Validate();
		bool IsOK() const;
		/// @brief 全部问题描述（每条形如"检查项: 描述"）。
		const std::vector<std::string>& Issues() const;
		std::string Error() const;

	private:
		bool CheckFeatureTables();
		bool CheckExtensions();
		bool CheckReferences();
		bool CheckProperties();
		bool CheckGeometryBlobs();
		bool CheckIndexes();
		bool CheckRTE();
		bool TableExists(const std::string& tableName);
		bool TriggerExists(const std::string& triggerName);
		void AddIssue(const std::string& check, const std::string& message);
		std::vector<std::string> FeatureTableNames();

		Container& container_;
		std::vector<std::string> issues_;
	};
}
