#include "fs.hpp"
#include "manifest.hpp"
#include "util.hpp"
#include "mmap_file.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <cerrno>
#include <cstring>
#include <vector>
#include <iostream>
#include <openssl/evp.h>

using namespace std;

namespace manifest {
	bool read_exact(int fd, uint64_t off, void* buf, size_t n) {
		size_t want = n; char* p = (char*)buf; size_t got = 0;
		while (got < want) {
			ssize_t r = ::pread(fd, p+got, want-got, (off_t)(off+got));
			if (r <= 0) return false; got += (size_t)r;
		}
		return true;
	}
	bool parse_header(int fd, Header& h) {
		if (!read_exact(fd, 0, &h, sizeof(h))) return false;
		if (memcmp(h.magic, "PACKFS1\0", 8) != 0) return false;
		return true;
	}
	static bool parse_uint64(const std::string& s, uint64_t& out) {
		try {
			out = std::stoull(s);
			return true;
		} catch(...) { return false; }
	}
	bool parse_manifest_json(const std::string& json, PackManifest& m) {
		auto find = [&](const std::string& key){ return json.find("\""+key+"\""); };
		size_t pos_pack = find("pack_id"); if (pos_pack==string::npos) return false;
		size_t q1 = json.find('"', json.find(':', pos_pack)+1);
		size_t q2 = json.find('"', q1+1);
		m.pack_id = json.substr(q1+1, q2-q1-1);
		size_t pos_created = find("created_at"); if (pos_created==string::npos) return false;
		q1 = json.find('"', json.find(':', pos_created)+1);
		q2 = json.find('"', q1+1);
		m.created_at = json.substr(q1+1, q2-q1-1);
		size_t pos_files = find("files"); if (pos_files==string::npos) return false;
		size_t arr_start = json.find('[', pos_files);
		size_t arr_end = json.find(']', arr_start);
		if (arr_start==string::npos || arr_end==string::npos) return false;
		string arr = json.substr(arr_start+1, arr_end-arr_start-1);
		size_t cur = 0;
		while (true) {
			size_t obj_start = arr.find('{', cur);
			if (obj_start==string::npos) break;
			size_t obj_end = arr.find('}', obj_start);
			if (obj_end==string::npos) break;
			string obj = arr.substr(obj_start+1, obj_end-obj_start-1);
			PackFileEntry f{};
			size_t p = obj.find("\"path\""); if (p==string::npos) return false; size_t q = obj.find('"', obj.find(':', p)+1); size_t r = obj.find('"', q+1); f.path = obj.substr(q+1, r-q-1);
			p = obj.find("\"mime\""); if (p==string::npos) return false; q = obj.find('"', obj.find(':', p)+1); r = obj.find('"', q+1); f.mime = obj.substr(q+1, r-q-1);
			p = obj.find("\"size\""); if (p==string::npos) return false; q = obj.find(':', p)+1; size_t qend = obj.find_first_of(",}\n\r\t ", q); string num = obj.substr(q, qend-q); uint64_t sizev=0; if (!parse_uint64(num, sizev)) return false; f.size = sizev;
			p = obj.find("\"blake3\""); if (p==string::npos) return false; q = obj.find('"', obj.find(':', p)+1); r = obj.find('"', q+1); string hex = obj.substr(q+1, r-q-1); 
			for (int i=0;i<32;++i) { unsigned int byte=0; sscanf(hex.substr(i*2,2).c_str(), "%02x", &byte); f.blake3[i] = (uint8_t)byte; }
			p = obj.find("\"blob_index\""); if (p==string::npos) return false; q = obj.find(':', p)+1; qend = obj.find_first_of(",}\n\r\t ", q); num = obj.substr(q, qend-q); uint64_t idx=0; if (!parse_uint64(num, idx)) return false; f.blob_index = idx;
			m.files.push_back(std::move(f));
			cur = obj_end+1;
		}
		return true;
	}
	bool read_sig_trailer(int fd, uint64_t after_offset, std::vector<uint8_t>& pubkey, std::vector<uint8_t>& signature) {
		uint32_t magic=0; if (!read_exact(fd, after_offset, &magic, 4)) return false; if (magic != 0x5349474E) return false;
		char hdr[4]; if (!read_exact(fd, after_offset+4, hdr, 4)) return false; if (!(hdr[0]=='S'&&hdr[1]=='I'&&hdr[2]=='G'&&hdr[3]=='1')) return false;
		uint32_t pklen=0; if (!read_exact(fd, after_offset+8, &pklen, 4)) return false;
		pubkey.resize(pklen); if (!read_exact(fd, after_offset+12, pubkey.data(), pklen)) return false;
		uint32_t siglen=0; if (!read_exact(fd, after_offset+12+pklen, &siglen, 4)) return false;
		signature.resize(siglen); if (!read_exact(fd, after_offset+16+pklen, signature.data(), siglen)) return false;
		return true;
	}
}

uint64_t stable_inode_for(const std::string& path) {
	return stable_hash64(path);
}

static bool ed25519_verify(const std::string& manifest_json, const std::vector<uint8_t>& sig, const std::vector<uint8_t>& pub) {
	EVP_PKEY* pkey = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, pub.data(), pub.size()); if (!pkey) return false;
	EVP_MD_CTX* mdctx = EVP_MD_CTX_new(); if (!mdctx) { EVP_PKEY_free(pkey); return false; }
	bool ok=false; do { if (EVP_DigestVerifyInit(mdctx, nullptr, nullptr, nullptr, pkey) != 1) break; if (EVP_DigestVerify(mdctx, sig.data(), sig.size(), (const unsigned char*)manifest_json.data(), manifest_json.size()) != 1) break; ok=true; } while(false);
	EVP_MD_CTX_free(mdctx); EVP_PKEY_free(pkey); return ok;
}

bool load_pack(const std::string& pack_file, FsState& out) {
	int fd = ::open(pack_file.c_str(), O_RDONLY);
	if (fd < 0) return false;
	manifest::Header h{};
	if (!manifest::parse_header(fd, h)) { ::close(fd); return false; }
	std::string mj; mj.resize((size_t)h.manifest_size);
	if (!manifest::read_exact(fd, 16, mj.data(), mj.size())) { ::close(fd); return false; }
	PackManifest m{};
	if (!manifest::parse_manifest_json(mj, m)) { ::close(fd); return false; }
	// Read blob table next
	size_t nfiles = m.files.size();
	std::vector<BlobTableEntry> table; table.resize(nfiles);
	uint64_t off = 16 + h.manifest_size;
	for (size_t i=0;i<nfiles;++i) {
		if (!manifest::read_exact(fd, off, table[i].blake3.data(), 32)) { ::close(fd); return false; } off+=32;
		if (!manifest::read_exact(fd, off, &table[i].offset, 8)) { ::close(fd); return false; } off+=8;
		if (!manifest::read_exact(fd, off, &table[i].size, 8)) { ::close(fd); return false; } off+=8;
		if (!manifest::read_exact(fd, off, &table[i].zstd_flag, 1)) { ::close(fd); return false; } off+=1;
	}
	uint64_t after = off; for (auto& be : table) after = std::max(after, be.offset + be.size);
	std::vector<uint8_t> pub, sig; bool sig_ok=false, sig_present=false;
	if (manifest::read_sig_trailer(fd, after, pub, sig)) { sig_present=true; sig_ok = ed25519_verify(mj, sig, pub); }
	out.pack_path = pack_file;
	out.fd = fd;
	out.files = std::move(m.files);
	out.table = std::move(table);
	out.path_to_index.clear();
	for (size_t i=0;i<out.files.size();++i) out.path_to_index[out.files[i].path] = i;
	out.signed_present = sig_present;
	out.signed_ok = sig_ok;
	// Build info.json
	uint64_t total_bytes=0; for (auto& f: out.files) total_bytes += f.size;
	out.info_json = std::string("{\"pack_id\":\"") + m.pack_id + "\",\"created_at\":\"" + m.created_at + "\",\"signed\":" + (out.signed_present && out.signed_ok ? "true":"false") + ",\"file_count\":" + std::to_string(out.files.size()) + ",\"total_bytes\":" + std::to_string(total_bytes) + "}";
	return true;
}
