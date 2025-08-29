#include "pack_reader.hpp"
#include "pack_writer.hpp"
#include "trailer.hpp"
#include "crypto.hpp"
#include <iostream>
#include <filesystem>

using namespace std;

#ifdef PACKFS_HAVE_ZSTD
#include <zstd.h>
#endif

namespace fs = std::filesystem;

static bool read_exact_at(ifstream& is, uint64_t off, vector<uint8_t>& out, size_t n) {
	out.resize(n);
	is.seekg((std::ifstream::pos_type)off, ios::beg);
	if (!is) return false;
	is.read((char*)out.data(), (std::streamsize)n);
	return (size_t)is.gcount() == n;
}

static bool decompress_if_needed(const vector<uint8_t>& in, bool compressed, vector<uint8_t>& out) {
	if (!compressed) { out = in; return true; }
#ifdef PACKFS_HAVE_ZSTD
	unsigned long long const rsize = ZSTD_getFrameContentSize(in.data(), in.size());
	if (rsize == ZSTD_CONTENTSIZE_ERROR || rsize == ZSTD_CONTENTSIZE_UNKNOWN) return false;
	out.resize((size_t)rsize);
	size_t n = ZSTD_decompress(out.data(), out.size(), in.data(), in.size());
	if (ZSTD_isError(n)) return false;
	out.resize(n);
	return true;
#else
	return false;
#endif
}

int cmd_verify(const std::string& file) {
	ifstream is(file, ios::binary);
	if (!is) { cerr<<"Failed to open: "<<file<<"\n"; return 1; }
	packread::Header h{};
	if (!packread::parse_header(is, h)) { cerr<<"Bad header\n"; return 1; }
	string manifest_json; manifest_json.resize((size_t)h.manifest_size);
	if (!packread::read_exact(is, manifest_json.data(), manifest_json.size())) { cerr<<"Bad manifest read\n"; return 1; }
	PackManifest manifest{};
	if (!packread::parse_manifest_json(manifest_json, manifest)) { cerr<<"Bad manifest JSON\n"; return 1; }
	vector<BlobTableEntry> table; table.reserve(manifest.files.size());
	if (!packread::parse_blob_table(is, manifest.files.size(), table)) { cerr<<"Bad blob table\n"; return 1; }
	// Verify all files
	uint64_t total_bytes = 0;
	for (auto& f : manifest.files) {
		total_bytes += f.size;
		auto idx = (size_t)f.blob_index;
		if (idx >= table.size()) { cerr<<"blob_index OOB for "<<f.path<<"\n"; return 1; }
		auto& be = table[idx];
		vector<uint8_t> enc;
		if (!read_exact_at(is, be.offset, enc, (size_t)be.size)) { cerr<<"read payload failed: "<<f.path<<"\n"; return 1; }
		vector<uint8_t> plain;
		if (!decompress_if_needed(enc, be.zstd_flag==1, plain)) { cerr<<"decompress failed: "<<f.path<<"\n"; return 1; }
		auto hbytes = packio::blake3_bytes(plain);
		if (hbytes != f.blake3) { cerr<<"hash mismatch: "<<f.path<<"\n"; return 1; }
	}
	// Try read signature trailer
	bool sig_present=false, sig_valid=false;
	{
		// Position stream to end of payloads and try read trailer
		is.clear();
		// We don't have table end; approximate by last blob end
		uint64_t end_off = 16 + h.manifest_size + (uint64_t)manifest.files.size()*(32+8+8+1);
		for (auto& be: table) end_off = std::max(end_off, be.offset + be.size);
		is.seekg((std::ifstream::pos_type)end_off, ios::beg);
		auto t = read_sig_trailer(is);
		if (t.has_value()) { sig_present = true; sig_valid = verify_manifest(manifest_json, t->signature, t->pubkey); }
	}
	cout<<"pack_id="<<manifest.pack_id<<" files="<<manifest.files.size()<<" bytes="<<total_bytes<<" signature="<<(sig_present?(sig_valid?"valid":"invalid"):"absent")<<"\n";
	return sig_present && !sig_valid ? 2 : 0;
}
