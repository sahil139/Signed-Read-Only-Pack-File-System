#pragma once
#include <string>
#include <vector>
#include <array>
#include <unordered_map>
#include <cstdint>
#include <deque>

struct BlobTableEntry {
	std::array<uint8_t, 32> blake3;
	uint64_t offset;
	uint64_t size;
	uint8_t zstd_flag;
};

struct PackFileEntry {
	std::string path;
	std::string mime;
	uint64_t size;
	std::array<uint8_t, 32> blake3;
	uint64_t blob_index;
};

struct PackManifest {
	std::string pack_id;
	std::string created_at;
	std::vector<PackFileEntry> files;
};

struct Window { uint64_t base=0; std::vector<uint8_t> data; };

struct OpenFileCache {
	bool decompressed=false;
	// LRU of 8 windows of 64 KiB per file
	std::deque<Window> windows;
};

struct FsState {
	std::string pack_path;
	std::unordered_map<std::string, size_t> path_to_index;
	std::vector<BlobTableEntry> table;
	std::vector<PackFileEntry> files;
	std::unordered_map<std::string, OpenFileCache> open_cache;
	std::string info_json;
	bool signed_ok=false;
	bool signed_present=false;
	bool require_signed=true;
	int fd = -1;
};

bool load_pack(const std::string& pack_file, FsState& out);
uint64_t stable_inode_for(const std::string& path);
