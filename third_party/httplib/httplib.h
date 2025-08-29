#pragma once
#include <functional>
#include <string>
#include <unordered_map>
#include <thread>
#include <atomic>

namespace httplib {
struct Request { std::string path; std::unordered_map<std::string,std::string> params; };
struct Response { int status=200; std::string body; std::unordered_map<std::string,std::string> headers; };
using Handler = std::function<void(const Request&, Response&)>;

class Server {
public:
	void Get(const std::string& /*pattern*/, Handler h) { get_ = std::move(h); }
	bool listen(const char* host, int port) {
		(void)host; (void)port; // placeholder: not a real TCP server
		listening_ = true; return true;
	}
	bool is_running() const { return listening_; }
	// For testing, provide a way to serve a request directly
	Response serve(const std::string& path, const std::unordered_map<std::string,std::string>& params) {
		Request req; req.path = path; req.params = params; Response res; if (get_) get_(req,res); return res;
	}
private:
	std::atomic<bool> listening_{false};
	Handler get_;
};
}
