#include <argparse.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <sqlite3.h>
#include "indexer.hpp"
#include "http.hpp"

static std::vector<std::string> split(const std::string& s, char sep) {
	std::vector<std::string> out; std::string cur; for (char c: s) { if (c==sep) { if(!cur.empty()) out.push_back(cur); cur.clear(); } else cur.push_back(c);} if(!cur.empty()) out.push_back(cur); return out;
}

static std::string expand_home(const std::string& p) {
	if (!p.empty() && p[0]=='~') {
		const char* home = getenv("HOME");
		if (!home) home = ".";
		if (p.size()==1) return std::string(home);
		if (p.size()>1 && p[1]=='/') return std::string(home) + p.substr(1);
	}
	return p;
}

int main(int argc, char** argv) {
	auto a = tinyarg::parse(argc, argv);
	std::string scan = tinyarg::get(a, "scan", "/mnt/wiki");
	std::string dbpath = tinyarg::get(a, "db", std::string(getenv("HOME")?getenv("HOME"):".")+"/.packfs/index.db");
	dbpath = expand_home(dbpath);
	std::string listen = tinyarg::get(a, "listen", "127.0.0.1:8765");
	bool reindex = tinyarg::has(a, "reindex");
	std::vector<std::string> roots = split(scan, ',');
	sqlite3* db=nullptr; if (!db_open(dbpath, &db)) { std::cerr<<"db open failed\n"; return 1; }
	if (!db_init(db)) { std::cerr<<"db init failed\n"; return 1; }
	if (!scan_roots_and_index(db, roots, reindex)) { std::cerr<<"scan failed\n"; return 1; }
	auto pos = listen.find(':'); std::string host = listen.substr(0,pos); int port = std::stoi(listen.substr(pos+1));
	if (!run_http(host, port, db, roots)) { std::cerr<<"http failed\n"; return 1; }
	return 0;
}
