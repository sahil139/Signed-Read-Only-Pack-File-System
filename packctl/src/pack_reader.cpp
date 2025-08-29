#include "pack_reader.hpp"
#include "pack_writer.hpp"
#include <cstring>
#include <sstream>

namespace packread {

bool read_exact(std::ifstream& is, void* buf, size_t n) {
	is.read((char*)buf, (std::streamsize)n);
	return (size_t)is.gcount() == n;
}

bool read_u64_le(std::ifstream& is, uint64_t& v) {
	uint8_t b[8]; if (!read_exact(is, b, 8)) return false; v=0; for (int i=0;i<8;++i) v |= (uint64_t)b[i] << (8*i); return true;
}

bool read_u8(std::ifstream& is, uint8_t& v) {
	char c; if (!is.get(c)) return false; v=(uint8_t)c; return true;
}

bool parse_header(std::ifstream& is, Header& h) {
	if (!read_exact(is, &h, sizeof(h))) return false;
	if (std::memcmp(h.magic, "PACKFS1\0", 8) != 0) return false;
	return true;
}

static bool parse_uint64(const std::string& s, uint64_t& out) {
	try { out = std::stoull(s); return true; } catch(...) { return false; }
}

bool parse_manifest_json(const std::string& json, PackManifest& m) {
	auto find = [&](const std::string& key){ return json.find("\""+key+"\""); };
	size_t pos_pack = find("pack_id"); if (pos_pack==std::string::npos) return false;
	size_t q1 = json.find('"', json.find(':', pos_pack)+1);
	size_t q2 = json.find('"', q1+1);
	m.pack_id = json.substr(q1+1, q2-q1-1);
	size_t pos_created = find("created_at"); if (pos_created==std::string::npos) return false;
	q1 = json.find('"', json.find(':', pos_created)+1);
	q2 = json.find('"', q1+1);
	m.created_at = json.substr(q1+1, q2-q1-1);
	size_t pos_files = find("files"); if (pos_files==std::string::npos) return false;
	size_t arr_start = json.find('[', pos_files);
	size_t arr_end = json.find(']', arr_start);
	if (arr_start==std::string::npos || arr_end==std::string::npos) return false;
	std::string arr = json.substr(arr_start+1, arr_end-arr_start-1);
	size_t cur = 0;
	while (true) {
		size_t obj_start = arr.find('{', cur);
		if (obj_start==std::string::npos) break;
		size_t obj_end = arr.find('}', obj_start);
		if (obj_end==std::string::npos) break;
		std::string obj = arr.substr(obj_start+1, obj_end-obj_start-1);
		PackFileEntry f{};
		size_t p = obj.find("\"path\""); if (p==std::string::npos) return false; size_t q = obj.find('"', obj.find(':', p)+1); size_t r = obj.find('"', q+1); f.path = obj.substr(q+1, r-q-1);
		p = obj.find("\"mime\""); if (p==std::string::npos) return false; q = obj.find('"', obj.find(':', p)+1); r = obj.find('"', q+1); f.mime = obj.substr(q+1, r-q-1);
		p = obj.find("\"size\""); if (p==std::string::npos) return false; q = obj.find(':', p)+1; size_t qend = obj.find_first_of(",}\n\r\t ", q); std::string num = obj.substr(q, qend-q); uint64_t sizev=0; if (!parse_uint64(num, sizev)) return false; f.size = sizev;
		p = obj.find("\"blake3\""); if (p==std::string::npos) return false; q = obj.find('"', obj.find(':', p)+1); r = obj.find('"', q+1); std::string hex = obj.substr(q+1, r-q-1); 
		for (int i=0;i<32;++i) { unsigned int byte=0; sscanf(hex.substr(i*2,2).c_str(), "%02x", &byte); f.blake3[i] = (uint8_t)byte; }
		p = obj.find("\"blob_index\""); if (p==std::string::npos) return false; q = obj.find(':', p)+1; qend = obj.find_first_of(",}\n\r\t ", q); num = obj.substr(q, qend-q); uint64_t idx=0; if (!parse_uint64(num, idx)) return false; f.blob_index = idx;
		m.files.push_back(std::move(f));
		cur = obj_end+1;
	}
	return true;
}

bool parse_blob_table(std::ifstream& is, size_t entries, std::vector<BlobTableEntry>& out) {
	out.resize(entries);
	for (size_t i=0;i<entries;++i) {
		if (!read_exact(is, out[i].blake3.data(), 32)) return false;
		if (!read_u64_le(is, out[i].offset)) return false;
		if (!read_u64_le(is, out[i].size)) return false;
		uint8_t f=0; if (!read_u8(is, f)) return false; out[i].zstd_flag = f;
	}
	return true;
}

} // namespace packread
