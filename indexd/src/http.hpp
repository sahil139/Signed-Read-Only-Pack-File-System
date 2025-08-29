#pragma once
#include <string>
#include <vector>
#include <sqlite3.h>

bool run_http(const std::string& host, int port, sqlite3* db, const std::vector<std::string>& roots);
