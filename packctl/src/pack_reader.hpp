#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <fstream>
#include <optional>
#include <unordered_map>

struct BlobTableEntry;
struct PackFileEntry;
struct PackManifest;

namespace packread {
	struct Header { char magic[8]; uint64_t manifest_size; };
	bool read_exact(std::ifstream& is, void* buf, size_t n);
	bool read_u64_le(std::ifstream& is, uint64_t& v);
	bool read_u8(std::ifstream& is, uint8_t& v);
	bool parse_header(std::ifstream& is, Header& h);
	bool parse_manifest_json(const std::string& json, PackManifest& m);
	bool parse_blob_table(std::ifstream& is, size_t entries, std::vector<BlobTableEntry>& out);
}
