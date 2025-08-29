#include "pack_writer.hpp"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <cstring>
extern "C" {
#include <blake3.h>
}

#ifdef PACKFS_HAVE_ZSTD
#include <zstd.h>
#endif

namespace packio {

bool write_u64_le(std::ofstream& os, uint64_t v) {
	uint8_t b[8];
	for (int i=0;i<8;++i) b[i] = (uint8_t)((v >> (8*i)) & 0xFF);
	os.write((const char*)b, 8);
	return os.good();
}

bool write_u8(std::ofstream& os, uint8_t v) {
	os.put((char)v);
	return os.good();
}

bool write_all(std::ofstream& os, const void* data, size_t len) {
	os.write((const char*)data, (std::streamsize)len);
	return os.good();
}

std::string hex32(const std::array<uint8_t,32>& h) {
	std::ostringstream oss; oss<<std::hex<<std::setfill('0');
	for (auto b: h) oss<<std::setw(2)<<(int)b;
	return oss.str();
}

std::array<uint8_t,32> blake3_bytes(const std::string& data) {
	std::array<uint8_t,32> out{}; blake3(data.data(), data.size(), out.data()); return out;
}
std::array<uint8_t,32> blake3_bytes(const std::vector<uint8_t>& data) {
	std::array<uint8_t,32> out{}; if (!data.empty()) blake3(data.data(), data.size(), out.data()); else blake3("",0,out.data()); return out;
}

std::array<uint8_t,32> blake3_concat_sorted(const std::vector<PackFileEntry>& files) {
	std::vector<uint8_t> buf; buf.reserve(files.size()*32);
	std::vector<const PackFileEntry*> fps; fps.reserve(files.size());
	for (auto& f: files) fps.push_back(&f);
	std::sort(fps.begin(), fps.end(), [](auto a, auto b){return a->path < b->path;});
	for (auto f: fps) buf.insert(buf.end(), f->blake3.begin(), f->blake3.end());
	return blake3_bytes(buf);
}

std::string now_iso8601() {
	std::time_t t = std::time(nullptr);
	std::tm tm{};
#if defined(_WIN32)
	gmtime_s(&tm, &t);
#else
	gmtime_r(&t, &tm);
#endif
	char buf[32];
	std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
	return std::string(buf);
}

std::string detect_mime_by_ext(const std::string& path) {
	auto dot = path.find_last_of('.');
	if (dot == std::string::npos) return "application/octet-stream";
	std::string ext = path.substr(dot+1);
	if (ext == "txt") return "text/plain";
	if (ext == "md") return "text/markdown";
	if (ext == "html" || ext=="htm") return "text/html";
	if (ext == "json") return "application/json";
	return "application/octet-stream";
}

std::vector<uint8_t> maybe_compress(const std::vector<uint8_t>& input, bool& compressed) {
	compressed = false;
	if (input.size() <= 8192) return input;
#ifdef PACKFS_HAVE_ZSTD
	std::vector<uint8_t> out;
	size_t cap = ZSTD_compressBound(input.size());
	out.resize(cap);
	size_t n = ZSTD_compress(out.data(), out.size(), input.data(), input.size(), 10);
	if (ZSTD_isError(n)) { return input; }
	out.resize(n);
	compressed = true;
	return out;
#else
	return input;
#endif
}

} // namespace packio
