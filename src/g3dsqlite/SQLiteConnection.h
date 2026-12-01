// UTF-8编码
#pragma once

#include <cstdint>
#include <string>

struct sqlite3;
struct sqlite3_stmt;

namespace g3dsqlite {

	/// @brief SQLite语句的单步执行结果。
	enum class StepResult {
		Row,	///< 取得一行结果。
		Done,	///< 执行完成，无更多结果行。
		Error	///< 执行出错。
	};

	/// @brief SQLite预编译语句的RAII封装。绑定参数索引从1开始。
	class SQLiteStatement {
	public:
		SQLiteStatement();
		~SQLiteStatement();
		SQLiteStatement(const SQLiteStatement&) = delete;
		SQLiteStatement& operator=(const SQLiteStatement&) = delete;

		bool BindNull(int index);
		bool BindText(int index, const std::string& value);
		bool BindInt(int index, int value);
		bool BindInt64(int index, std::int64_t value);
		bool BindDouble(int index, double value);
		bool BindBlob(int index, const void* data, int size);

		StepResult Step();
		/// @brief 重置语句以便重新绑定参数并执行。
		bool Reset();

		bool IsColumnNull(int index) const;
		int ColumnInt(int index) const;
		std::int64_t ColumnInt64(int index) const;
		double ColumnDouble(int index) const;
		std::string ColumnText(int index) const;
		const void* ColumnBlob(int index, int& size) const;

		std::string Error() const;

	private:
		friend class SQLiteConnection;
		bool SetBindResult(int resultCode);

		sqlite3_stmt* stmt_;
		std::string errorMessage_;
	};

	/// @brief SQLite数据库连接的RAII封装。
	class SQLiteConnection {
	public:
		SQLiteConnection();
		~SQLiteConnection();
		SQLiteConnection(const SQLiteConnection&) = delete;
		SQLiteConnection& operator=(const SQLiteConnection&) = delete;

		/// @brief 打开数据库文件。
		/// @param filePath 数据库文件路径（UTF-8）。
		/// @param readOnly 是否只读打开。只读打开要求文件已存在。
		bool Open(const std::string& filePath, bool readOnly);
		void Close();
		bool IsOpen() const;

		/// @brief 执行一条或多条SQL语句（无结果集）。
		bool Execute(const std::string& sql);
		/// @brief 预编译SQL语句。
		bool Prepare(const std::string& sql, SQLiteStatement& statement);

		bool BeginTransaction();
		bool Commit();
		bool Rollback();

		/// @brief 最近一次INSERT产生的整型主键值（sqlite3_last_insert_rowid）。
		std::int64_t LastInsertRowId();

		std::string Error() const;
		/// @brief 底层sqlite3连接句柄。供注册SQL函数等场景使用，调用者不得关闭该句柄。
		sqlite3* Handle();

	private:
		sqlite3* db_;
		std::string errorMessage_;
	};

	/// @brief 事务的RAII封装：析构时若未提交则回滚。
	class SQLiteTransaction {
	public:
		explicit SQLiteTransaction(SQLiteConnection& connection);
		~SQLiteTransaction();
		SQLiteTransaction(const SQLiteTransaction&) = delete;
		SQLiteTransaction& operator=(const SQLiteTransaction&) = delete;

		bool Commit();
		bool IsActive() const;

	private:
		SQLiteConnection& connection_;
		bool active_;
	};
}
