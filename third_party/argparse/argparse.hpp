#pragma once
#include <string>
#include <unordered_map>
#include <vector>

namespace tinyarg {
struct Args {
	std::unordered_map<std::string, std::string> kv;
	std::vector<std::string> positionals;
};

inline Args parse(int argc, char** argv) {
	Args a;
	for (int i = 1; i < argc; ++i) {
		std::string s(argv[i]);
		if (s.rfind("--", 0) == 0) {
			std::string key = s.substr(2);
			std::string val = "1";
			if (i + 1 < argc) {
				std::string next(argv[i+1]);
				if (next.rfind("--", 0) != 0) { val = next; ++i; }
			}
			a.kv[key] = val;
		} else {
			a.positionals.push_back(s);
		}
	}
	return a;
}

inline bool has(const Args& a, const std::string& k) { return a.kv.find(k) != a.kv.end(); }
inline std::string get(const Args& a, const std::string& k, const std::string& d="") {
	auto it = a.kv.find(k); return it==a.kv.end()?d:it->second;
}
}
