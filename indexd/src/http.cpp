#include "http.hpp"
#include "indexer.hpp"
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string>
#include <sstream>
#include <vector>
#include <cstring>

static std::string url_decode(const std::string& s) {
	std::string o; o.reserve(s.size());
	for (size_t i=0;i<s.size();++i) {
		if (s[i]=='%' && i+2<s.size()) { int v=0; std::stringstream ss; ss<<std::hex<<s.substr(i+1,2); ss>>v; o.push_back((char)v); i+=2; }
		else if (s[i]=='+') o.push_back(' ');
		else o.push_back(s[i]);
	}
	return o;
}

static std::string json_escape(const std::string& s) {
	std::string o; o.reserve(s.size()+8);
	for (unsigned char c : s) {
		if (c=='"' || c=='\\') { o.push_back('\\'); o.push_back((char)c); }
		else if (c=='\n') { o += "\\n"; }
		else if (c=='\r') { o += "\\r"; }
		else { o.push_back((char)c); }
	}
	return o;
}

static std::string to_json_search(const std::vector<std::pair<std::string,std::string>>& hits) {
	std::ostringstream oss; oss<<"["; bool first=true; for (auto& h : hits) { if (!first) oss<<","; first=false; oss<<"{\"path\":\""<<json_escape(h.first)<<"\",\"snippet\":\""<<json_escape(h.second)<<"\"}"; } oss<<"]"; return oss.str();
}

static std::string to_json_stats(sqlite3* db, const std::vector<std::string>& roots) {
	IndexStats st; db_stats(db, st); const_cast<IndexStats&>(st).roots = roots;
	std::ostringstream oss; oss<<"{\"docs\":"<<st.docs<<",\"size_bytes\":"<<st.size_bytes<<",\"roots\":["; for (size_t i=0;i<roots.size();++i){ if(i)oss<<","; oss<<"\""<<json_escape(roots[i])<<"\"";} oss<<"]}"; return oss.str();
}

static bool handle_request(int client_fd, sqlite3* db, const std::vector<std::string>& roots) {
	char buf[4096]; ssize_t n = recv(client_fd, buf, sizeof(buf)-1, 0); if (n<=0) return false; buf[n]=0;
	std::string req(buf);
	// Parse first line
	size_t sp1 = req.find(' '), sp2 = req.find(' ', sp1+1); if (sp1==std::string::npos||sp2==std::string::npos) return false;
	std::string method = req.substr(0, sp1);
	std::string target = req.substr(sp1+1, sp2-sp1-1);
	std::string path = target, query;
	size_t qpos = target.find('?'); if (qpos!=std::string::npos) { path = target.substr(0,qpos); query = target.substr(qpos+1); }
	std::unordered_map<std::string,std::string> kv;
	size_t cur=0; while (cur<query.size()) { size_t amp = query.find('&', cur); if (amp==std::string::npos) amp=query.size(); size_t eq=query.find('=', cur); if (eq!=std::string::npos && eq<amp) { kv[url_decode(query.substr(cur, eq-cur))] = url_decode(query.substr(eq+1, amp-eq-1)); } cur = amp+1; }
	std::string body;
	int status=200;
	std::string content_type = "application/json";
	if (method=="GET" && path=="/search") {
		auto it = kv.find("q"); if (it==kv.end()) { status=400; body="{}"; }
		else { int k=20; if (auto ik=kv.find("k"); ik!=kv.end()) k = std::max(1, std::stoi(ik->second)); std::vector<std::pair<std::string,std::string>> hits; db_search(db, it->second, k, hits); body = to_json_search(hits); }
	} else if (method=="GET" && path=="/stats") {
		body = to_json_stats(db, roots);
	} else {
		status=404; content_type = "text/plain"; body = "not found";
	}
	std::ostringstream resp;
	resp<<"HTTP/1.1 "<<status<<" OK\r\nContent-Type: "<<content_type<<"\r\nContent-Length: "<<body.size()<<"\r\nConnection: close\r\n\r\n"<<body;
	send(client_fd, resp.str().c_str(), resp.str().size(), 0);
	return true;
}

bool run_http(const std::string& host, int port, sqlite3* db, const std::vector<std::string>& roots) {
	int fd = socket(AF_INET, SOCK_STREAM, 0); if (fd<0) return false;
	int yes=1; setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
	sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_port=htons(port); addr.sin_addr.s_addr = inet_addr(host.c_str());
	if (bind(fd, (sockaddr*)&addr, sizeof(addr))<0) { close(fd); return false; }
	if (listen(fd, 16)<0) { close(fd); return false; }
	for (;;) {
		int c = accept(fd, nullptr, nullptr); if (c<0) break;
		handle_request(c, db, roots);
		close(c);
	}
	close(fd);
	return true;
}
