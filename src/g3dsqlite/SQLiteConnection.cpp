#include "SQLiteConnection.h"

#include <sqlite3.h>

namespace g3dsqlite {

	SQLiteStatement::SQLiteStatement() : stmt_(nullptr) {
	}

	SQLiteStatement::~SQLiteStatement() {
		if (stmt_ != nullptr) {
			sqlite3_finalize(stmt_);
		}
	}

	bool SQLiteStatement::SetBindResult(int resultCode) {
		if (resultCode != SQLITE_OK) {
			errorMessage_ = sqlite3_errstr(resultCode);
			return false;
		}
		return true;
	}

	bool SQLiteStatement::BindNull(int index) {
		return SetBindResult(sqlite3_bind_null(stmt_, index));
	}

	bool SQLiteStatement::BindText(int index, const std::string& value) {
		return SetBindResult(sqlite3_bind_text(stmt_, index, value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT));
	}

	bool SQLiteStatement::BindInt(int index, int value) {
		return SetBindResult(sqlite3_bind_int(stmt_, index, value));
	}

	bool SQLiteStatement::BindInt64(int index, std::int64_t value) {
		return SetBindResult(sqlite3_bind_int64(stmt_, index, value));
	}

	bool SQLiteStatement::BindDouble(int index, double value) {
		return SetBindResult(sqlite3_bind_double(stmt_, index, value));
	}

	bool SQLiteStatement::BindBlob(int index, const void* data, int size) {
		return SetBindResult(sqlite3_bind_blob(stmt_, index, data, size, SQLITE_TRANSIENT));
	}

	StepResult SQLiteStatement::Step() {
		int resultCode = sqlite3_step(stmt_);
		if (resultCode == SQLITE_ROW) {
			return StepResult::Row;
		}
		if (resultCode == SQLITE_DONE) {
			return StepResult::Done;
		}
		errorMessage_ = sqlite3_errmsg(sqlite3_db_handle(stmt_));
		return StepResult::Error;
	}

	bool SQLiteStatement::Reset() {
		int resultCode = sqlite3_reset(stmt_);
		sqlite3_clear_bindings(stmt_);
		return SetBindResult(resultCode);
	}

	bool SQLiteStatement::IsColumnNull(int index) const {
		return sqlite3_column_type(stmt_, index) == SQLITE_NULL;
	}

	int SQLiteStatement::ColumnInt(int index) const {
		return sqlite3_column_int(stmt_, index);
	}

	std::int64_t SQLiteStatement::ColumnInt64(int index) const {
		return sqlite3_column_int64(stmt_, index);
	}

	double SQLiteStatement::ColumnDouble(int index) const {
		return sqlite3_column_double(stmt_, index);
	}

	std::string SQLiteStatement::ColumnText(int index) const {
		const unsigned char* text = sqlite3_column_text(stmt_, index);
		if (text == nullptr) {
			return std::string();
		}
		return std::string(reinterpret_cast<const char*>(text), sqlite3_column_bytes(stmt_, index));
	}

	const void* SQLiteStatement::ColumnBlob(int index, int& size) const {
		size = sqlite3_column_bytes(stmt_, index);
		return sqlite3_column_blob(stmt_, index);
	}

	std::string SQLiteStatement::Error() const {
		return errorMessage_;
	}

	SQLiteConnection::SQLiteConnection() : db_(nullptr) {
	}

	SQLiteConnection::~SQLiteConnection() {
		Close();
	}

	bool SQLiteConnection::Open(const std::string& filePath, bool readOnly) {
		Close();
		int flags = readOnly ? SQLITE_OPEN_READONLY : (SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
		int resultCode = sqlite3_open_v2(filePath.c_str(), &db_, flags, nullptr);
		if (resultCode != SQLITE_OK) {
			errorMessage_ = (db_ != nullptr) ? sqlite3_errmsg(db_) : sqlite3_errstr(resultCode);
			if (db_ != nullptr) {
				sqlite3_close(db_);
				db_ = nullptr;
			}
			return false;
		}
		if (!Execute("PRAGMA foreign_keys = ON;")) {
			Close();
			return false;
		}
		errorMessage_.clear();
		return true;
	}

	void SQLiteConnection::Close() {
		if (db_ != nullptr) {
			sqlite3_close_v2(db_);
			db_ = nullptr;
		}
	}

	bool SQLiteConnection::IsOpen() const {
		return db_ != nullptr;
	}

	bool SQLiteConnection::Execute(const std::string& sql) {
		char* sqliteError = nullptr;
		int resultCode = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &sqliteError);
		if (resultCode != SQLITE_OK) {
			errorMessage_ = (sqliteError != nullptr) ? sqliteError : sqlite3_errstr(resultCode);
			if (sqliteError != nullptr) {
				sqlite3_free(sqliteError);
			}
			return false;
		}
		return true;
	}

	bool SQLiteConnection::Prepare(const std::string& sql, SQLiteStatement& statement) {
		if (statement.stmt_ != nullptr) {
			sqlite3_finalize(statement.stmt_);
			statement.stmt_ = nullptr;
		}
		statement.errorMessage_.clear();
		int resultCode = sqlite3_prepare_v2(db_, sql.c_str(), static_cast<int>(sql.size()), &statement.stmt_, nullptr);
		if (resultCode != SQLITE_OK) {
			errorMessage_ = sqlite3_errmsg(db_);
			statement.errorMessage_ = errorMessage_;
			return false;
		}
		return true;
	}

	bool SQLiteConnection::BeginTransaction() {
		return Execute("BEGIN TRANSACTION;");
	}

	bool SQLiteConnection::Commit() {
		return Execute("COMMIT;");
	}

	bool SQLiteConnection::Rollback() {
		return Execute("ROLLBACK;");
	}

	std::int64_t SQLiteConnection::LastInsertRowId() {
		return sqlite3_last_insert_rowid(db_);
	}

	std::string SQLiteConnection::Error() const {
		return errorMessage_;
	}

	sqlite3* SQLiteConnection::Handle() {
		return db_;
	}

	SQLiteTransaction::SQLiteTransaction(SQLiteConnection& connection) : connection_(connection) {
		active_ = connection_.BeginTransaction();
	}

	SQLiteTransaction::~SQLiteTransaction() {
		if (active_) {
			connection_.Rollback();
		}
	}

	bool SQLiteTransaction::Commit() {
		if (!active_) {
			return false;
		}
		if (!connection_.Commit()) {
			return false;
		}
		active_ = false;
		return true;
	}

	bool SQLiteTransaction::IsActive() const {
		return active_;
	}
}
