#include "pack_writer.hpp"
#include "pack_reader.hpp"
#include "crypto.hpp"
#include "trailer.hpp"
#include <filesystem>
#include <iostream>

using namespace std;
namespace fs = std::filesystem;

static bool read_file_bytes(const fs::path& p, std::vector<uint8_t>& out) {
	std::ifstream is(p, std::ios::binary);
	if (!is) return false;
	is.seekg(0, std::ios::end);
	std::streamsize n = is.tellg();
	is.seekg(0, std::ios::beg);
	out.resize((size_t)n);
	if (n>0) is.read((char*)out.data(), n);
	return is.good() || (n==0);
}

static bool read_text_file(const fs::path& p, std::string& out) {
	std::ifstream is(p, std::ios::binary);
	if (!is) return false;
	out.assign((std::istreambuf_iterator<char>(is)), std::istreambuf_iterator<char>());
	return true;
}

int cmd_build(const std::string& in_dir, const std::string& out_file) {
	vector<PackFileEntry> files;
	vector<vector<uint8_t>> payloads;
	vector<BlobTableEntry> table;

	for (auto& entry : fs::recursive_directory_iterator(in_dir)) {
		if (!entry.is_regular_file()) continue;
		auto rel = fs::relative(entry.path(), in_dir).generic_string();
		std::string pack_path = "/" + rel;
		vector<uint8_t> bytes;
		if (!read_file_bytes(entry.path(), bytes)) {
			cerr << "Failed to read: " << entry.path() << "\n";
			return 1;
		}
		PackFileEntry fe;
		fe.path = pack_path;
		fe.mime = packio::detect_mime_by_ext(pack_path);
		fe.size = (uint64_t)bytes.size();
		fe.blake3 = packio::blake3_bytes(bytes);
		fe.blob_index = files.size();
		bool compressed=false;
		auto payload = packio::maybe_compress(bytes, compressed);
		BlobTableEntry be{};
		be.blake3 = fe.blake3;
		be.offset = 0; // will fill later
		be.size = (uint64_t)payload.size();
		be.zstd_flag = compressed ? 1 : 0;
		files.push_back(std::move(fe));
		payloads.push_back(std::move(payload));
		table.push_back(be);
	}

	PackManifest manifest{};
	manifest.created_at = packio::now_iso8601();
	manifest.files = files;
	auto pack_id_bytes = packio::blake3_concat_sorted(files);
	manifest.pack_id = packio::hex32(pack_id_bytes);

	// Build manifest JSON
	std::ostringstream mj;
	mj << "{\n";
	mj << "  \"pack_id\": \"" << manifest.pack_id << "\",\n";
	mj << "  \"created_at\": \"" << manifest.created_at << "\",\n";
	mj << "  \"files\": [\n";
	for (size_t i=0;i<manifest.files.size();++i) {
		auto& f = manifest.files[i];
		mj << "    {\"path\":\"" << f.path << "\",\"mime\":\"" << f.mime << "\",\"size\":" << f.size << ",\"blake3\":\"" << packio::hex32(f.blake3) << "\",\"blob_index\":" << f.blob_index << "}";
		if (i+1<manifest.files.size()) mj << ",";
		mj << "\n";
	}
	mj << "  ]\n";
	mj << "}\n";
	std::string manifest_json = mj.str();

	// Compute offsets: header(16) + manifest + table
	uint64_t header_size = 16;
	uint64_t manifest_size = (uint64_t)manifest_json.size();
	uint64_t table_entry_size = 32 + 8 + 8 + 1;
	uint64_t table_size = table_entry_size * table.size();
	uint64_t payloads_offset = header_size + manifest_size + table_size;
	uint64_t cur = payloads_offset;
	for (size_t i=0;i<table.size();++i) { table[i].offset = cur; cur += table[i].size; }

	std::ofstream os(out_file, std::ios::binary);
	if (!os) { cerr<<"Failed to open output: "<<out_file<<"\n"; return 1; }

	// Header
	char magic[8] = {'P','A','C','K','F','S','1','\0'};
	packio::write_all(os, magic, 8);
	packio::write_u64_le(os, manifest_size);
	// Manifest
	packio::write_all(os, manifest_json.data(), manifest_json.size());
	// Blob table
	for (auto& be : table) {
		packio::write_all(os, be.blake3.data(), be.blake3.size());
		packio::write_u64_le(os, be.offset);
		packio::write_u64_le(os, be.size);
		packio::write_u8(os, be.zstd_flag);
	}
	// Payloads
	for (auto& p : payloads) {
		packio::write_all(os, p.data(), p.size());
	}
	cout << "Wrote pack with "<<files.size()<<" files to "<<out_file<<" (pack_id="<<manifest.pack_id<<")\n";
	return 0;
}

int cmd_build_sign(const std::string& in_dir, const std::string& out_file, const std::string& key_path) {
	// First build normally to memory for manifest computation and offsets
	// Reuse cmd_build logic but add signature trailer
	// Simple approach: run same as cmd_build but keep manifest_json around and append trailer after payloads
	int rc = 0;
	// Duplicate code path for brevity: call cmd_build but we need to write trailer; so inline similar logic
	vector<PackFileEntry> files;
	vector<vector<uint8_t>> payloads;
	vector<BlobTableEntry> table;
	for (auto& entry : fs::recursive_directory_iterator(in_dir)) {
		if (!entry.is_regular_file()) continue;
		auto rel = fs::relative(entry.path(), in_dir).generic_string();
		std::string pack_path = "/" + rel;
		vector<uint8_t> bytes; if (!read_file_bytes(entry.path(), bytes)) { cerr<<"Failed to read: "<<entry.path()<<"\n"; return 1; }
		PackFileEntry fe; fe.path=pack_path; fe.mime=packio::detect_mime_by_ext(pack_path); fe.size=(uint64_t)bytes.size(); fe.blake3=packio::blake3_bytes(bytes); fe.blob_index=files.size();
		bool compressed=false; auto payload = packio::maybe_compress(bytes, compressed);
		BlobTableEntry be{}; be.blake3=fe.blake3; be.offset=0; be.size=(uint64_t)payload.size(); be.zstd_flag=compressed?1:0;
		files.push_back(std::move(fe)); payloads.push_back(std::move(payload)); table.push_back(be);
	}
	PackManifest manifest{}; manifest.created_at=packio::now_iso8601(); manifest.files=files; auto pack_id_bytes=packio::blake3_concat_sorted(files); manifest.pack_id=packio::hex32(pack_id_bytes);
	std::ostringstream mj; mj<<"{\n"<<"  \"pack_id\": \""<<manifest.pack_id<<"\",\n"<<"  \"created_at\": \""<<manifest.created_at<<"\",\n"<<"  \"files\": [\n"; for (size_t i=0;i<manifest.files.size();++i){auto& f=manifest.files[i]; mj<<"    {\"path\":\""<<f.path<<"\",\"mime\":\""<<f.mime<<"\",\"size\":"<<f.size<<",\"blake3\":\""<<packio::hex32(f.blake3)<<"\",\"blob_index\":"<<f.blob_index<<"}"; if(i+1<manifest.files.size()) mj<<","; mj<<"\n";} mj<<"  ]\n"<<"}\n"; std::string manifest_json = mj.str();
	uint64_t header_size=16, manifest_size=(uint64_t)manifest_json.size(); uint64_t table_entry_size=32+8+8+1; uint64_t table_size=table_entry_size*table.size(); uint64_t payloads_offset=header_size+manifest_size+table_size; uint64_t cur=payloads_offset; for(size_t i=0;i<table.size();++i){table[i].offset=cur; cur+=table[i].size;}
	std::ofstream os(out_file, std::ios::binary); if(!os){ cerr<<"Failed to open output: "<<out_file<<"\n"; return 1; }
	char magic[8]={'P','A','C','K','F','S','1','\0'}; packio::write_all(os, magic, 8); packio::write_u64_le(os, manifest_size); packio::write_all(os, manifest_json.data(), manifest_json.size()); for(auto& be:table){ packio::write_all(os, be.blake3.data(), be.blake3.size()); packio::write_u64_le(os, be.offset); packio::write_u64_le(os, be.size); packio::write_u8(os, be.zstd_flag);} for(auto& p:payloads){ packio::write_all(os, p.data(), p.size()); }
	std::string key_pem; if(!read_text_file(key_path, key_pem)){ cerr<<"Failed to read key: "<<key_path<<"\n"; return 1; }
	std::vector<uint8_t> sig, pub; if(!sign_manifest(manifest_json, key_pem, sig, pub)){ cerr<<"Signing failed\n"; return 1; }
	if(!write_sig_trailer(os, pub, sig)){ cerr<<"Writing signature trailer failed\n"; return 1; }
	cout<<"Wrote signed pack (pack_id="<<manifest.pack_id<<") to "<<out_file<<"\n";
	return 0;
}
