#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <sqlite3.h>

struct IndexStats { long long docs=0; long long size_bytes=0; std::vector<std::string> roots; };

bool db_open(const std::string& path, sqlite3** db);
bool db_init(sqlite3* db);
bool db_clear(sqlite3* db);
bool db_upsert_doc(sqlite3* db, const std::string& path, const std::string& pack_id, long long bytes, long long mtime, const std::string& text);
bool db_get_doc_meta(sqlite3* db, const std::string& path, long long& bytes, long long& mtime);
bool db_stats(sqlite3* db, IndexStats& out);
bool db_search(sqlite3* db, const std::string& query, int k, std::vector<std::pair<std::string,std::string>>& results);

bool scan_roots_and_index(sqlite3* db, const std::vector<std::string>& roots, bool reindex);
