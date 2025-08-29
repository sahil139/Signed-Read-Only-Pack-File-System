#include <argparse.hpp>
#include <sqlite3.h>
#include <iostream>
#include <vector>
#include <string>

static bool search(sqlite3* db, const std::string& q, int k, std::vector<std::pair<std::string,std::string>>& out) {
	sqlite3_stmt* st=nullptr; std::string sql = "SELECT path,text FROM fts WHERE fts MATCH ? ORDER BY bm25(fts) LIMIT "+std::to_string(k)+";";
	if (sqlite3_prepare_v2(db, sql.c_str(), -1, &st, nullptr) != SQLITE_OK) return false;
	sqlite3_bind_text(st,1,q.c_str(),-1,SQLITE_TRANSIENT);
	while (sqlite3_step(st)==SQLITE_ROW) {
		std::string path((const char*)sqlite3_column_text(st,0));
		std::string text((const char*)sqlite3_column_text(st,1));
		out.emplace_back(std::move(path), text.substr(0,160));
	}
	sqlite3_finalize(st); return true;
}

int main(int argc, char** argv) {
	auto a = tinyarg::parse(argc, argv);
	if (a.positionals.empty()) { std::cerr<<"Usage: packgrep \"query\" --top 10 --db ~/.packfs/index.db\n"; return 2; }
	std::string q = a.positionals[0];
	int top = 10; if (auto it=a.kv.find("top"); it!=a.kv.end()) top = std::stoi(it->second);
	std::string dbpath = tinyarg::get(a, "db", std::string(getenv("HOME")?getenv("HOME"):".")+"/.packfs/index.db");
	sqlite3* db=nullptr; if (sqlite3_open(dbpath.c_str(), &db) != SQLITE_OK) { std::cerr<<"db open failed\n"; return 1; }
	std::vector<std::pair<std::string,std::string>> hits; if (!search(db, q, top, hits)) { std::cerr<<"query failed\n"; return 1; }
	if (hits.empty()) { return 1; }
	for (auto& h : hits) std::cout<<h.first<<"\n  "<<h.second<<"\n";
	return 0;
}
