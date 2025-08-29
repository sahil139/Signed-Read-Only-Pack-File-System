#include "indexer.hpp"
#include <filesystem>
#include <fstream>
#include <regex>
#include <iostream>
#include <chrono>

namespace fs = std::filesystem;

static std::string read_file(const fs::path& p) {
	std::ifstream is(p, std::ios::binary);
	if (!is) return {};
	return std::string((std::istreambuf_iterator<char>(is)), std::istreambuf_iterator<char>());
}

static std::string strip_html(const std::string& s) {
	static std::regex tags("<[^>]+>");
	return std::regex_replace(s, tags, " ");
}

static long long to_unix_time(const fs::file_time_type& tp) {
	auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(tp - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
	return (long long)std::chrono::duration_cast<std::chrono::seconds>(sctp.time_since_epoch()).count();
}

bool db_open(const std::string& path, sqlite3** db) {
	std::error_code ec; fs::create_directories(fs::path(path).parent_path(), ec);
	int rc = sqlite3_open(path.c_str(), db);
	if (rc != SQLITE_OK) {
		std::cerr << "sqlite3_open failed (rc=" << rc << "): " << sqlite3_errmsg(*db) << " path=" << path << "\n";
		if (*db) sqlite3_close(*db), *db = nullptr;
		return false;
	}
	return true;
}

bool db_init(sqlite3* db) {
	const char* sql =
		"CREATE TABLE IF NOT EXISTS docs(path TEXT PRIMARY KEY, pack_id TEXT, bytes INT, mtime INT);"
		"CREATE VIRTUAL TABLE IF NOT EXISTS fts USING fts5(text, path UNINDEXED, tokenize='porter');";
	char* err=nullptr; int rc=sqlite3_exec(db, sql, nullptr, nullptr, &err);
	if (rc!=SQLITE_OK) { if (err) sqlite3_free(err); return false; }
	return true;
}

bool db_clear(sqlite3* db) {
	const char* sql = "DELETE FROM fts; DELETE FROM docs;";
	char* err=nullptr; int rc=sqlite3_exec(db, sql, nullptr, nullptr, &err);
	if (rc!=SQLITE_OK) { if (err) sqlite3_free(err); return false; }
	return true;
}

bool db_upsert_doc(sqlite3* db, const std::string& path, const std::string& pack_id, long long bytes, long long mtime, const std::string& text) {
	sqlite3_stmt* up=nullptr; sqlite3_prepare_v2(db, "INSERT INTO docs(path,pack_id,bytes,mtime) VALUES(?,?,?,?) ON CONFLICT(path) DO UPDATE SET pack_id=excluded.pack_id,bytes=excluded.bytes,mtime=excluded.mtime;", -1, &up, nullptr);
	sqlite3_bind_text(up,1,path.c_str(),-1,SQLITE_TRANSIENT);
	sqlite3_bind_text(up,2,pack_id.c_str(),-1,SQLITE_TRANSIENT);
	sqlite3_bind_int64(up,3,bytes);
	sqlite3_bind_int64(up,4,mtime);
	int rc = sqlite3_step(up); sqlite3_finalize(up); if (rc!=SQLITE_DONE) return false;
	sqlite3_stmt* del=nullptr; sqlite3_prepare_v2(db, "DELETE FROM fts WHERE path=?;", -1, &del, nullptr);
	sqlite3_bind_text(del,1,path.c_str(),-1,SQLITE_TRANSIENT); sqlite3_step(del); sqlite3_finalize(del);
	sqlite3_stmt* ins=nullptr; sqlite3_prepare_v2(db, "INSERT INTO fts(text,path) VALUES(?,?);", -1, &ins, nullptr);
	sqlite3_bind_text(ins,1,text.c_str(),-1,SQLITE_TRANSIENT);
	sqlite3_bind_text(ins,2,path.c_str(),-1,SQLITE_TRANSIENT);
	rc = sqlite3_step(ins); sqlite3_finalize(ins);
	return rc==SQLITE_DONE;
}

bool db_get_doc_meta(sqlite3* db, const std::string& path, long long& bytes, long long& mtime) {
	sqlite3_stmt* st=nullptr; sqlite3_prepare_v2(db, "SELECT bytes,mtime FROM docs WHERE path=?;", -1, &st, nullptr);
	sqlite3_bind_text(st,1,path.c_str(),-1,SQLITE_TRANSIENT);
	int rc = sqlite3_step(st);
	if (rc==SQLITE_ROW) { bytes = sqlite3_column_int64(st,0); mtime = sqlite3_column_int64(st,1); sqlite3_finalize(st); return true; }
	sqlite3_finalize(st); return false;
}

bool db_stats(sqlite3* db, IndexStats& out) {
	sqlite3_stmt* st=nullptr; sqlite3_prepare_v2(db, "SELECT COUNT(*), COALESCE(SUM(bytes),0) FROM docs;", -1, &st, nullptr);
	if (sqlite3_step(st)==SQLITE_ROW) { out.docs = sqlite3_column_int64(st,0); out.size_bytes = sqlite3_column_int64(st,1); }
	sqlite3_finalize(st);
	return true;
}

bool db_search(sqlite3* db, const std::string& query, int k, std::vector<std::pair<std::string,std::string>>& results) {
	sqlite3_stmt* st=nullptr; sqlite3_prepare_v2(db, ("SELECT path, text FROM fts WHERE fts MATCH ? ORDER BY bm25(fts) LIMIT "+std::to_string(k)+";").c_str(), -1, &st, nullptr);
	sqlite3_bind_text(st,1,query.c_str(),-1,SQLITE_TRANSIENT);
	while (sqlite3_step(st)==SQLITE_ROW) {
		std::string path((const char*)sqlite3_column_text(st,0));
		std::string text((const char*)sqlite3_column_text(st,1));
		std::string snip = text.substr(0, 160);
		results.emplace_back(std::move(path), std::move(snip));
	}
	sqlite3_finalize(st); return true;
}

bool scan_roots_and_index(sqlite3* db, const std::vector<std::string>& roots, bool reindex) {
	if (reindex) { if (!db_clear(db)) return false; }
	for (auto& r : roots) {
		for (auto& e : fs::recursive_directory_iterator(r)) {
			if (!e.is_regular_file()) continue;
			auto ext = e.path().extension().string();
			for (auto& c: ext) c = (char)tolower(c);
			if (!(ext==".txt" || ext==".md" || ext==".html" || ext==".htm")) continue;
			std::string data = read_file(e.path());
			std::string text = (ext==".html"||ext==".htm") ? strip_html(data) : data;
			auto fstat = fs::last_write_time(e.path());
			long long mtime = to_unix_time(fstat);
			long long bytes = (long long)fs::file_size(e.path());
			long long ob=0, om=0;
			if (!reindex && db_get_doc_meta(db, e.path().string(), ob, om)) {
				if (ob==bytes && om==mtime) continue; // unchanged
			}
			if (!db_upsert_doc(db, e.path().string(), "", bytes, mtime, text)) return false;
		}
	}
	return true;
}
