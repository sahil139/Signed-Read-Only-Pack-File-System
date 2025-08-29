#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <fstream>
#include <optional>
#include <array>

struct PackFileEntry {
	std::string path;
	std::string mime;
	uint64_t size;
	std::array<uint8_t, 32> blake3;
	uint64_t blob_index;
};

struct BlobTableEntry {
	std::array<uint8_t, 32> blake3;
	uint64_t offset;
	uint64_t size;
	uint8_t zstd_flag;
};

struct PackManifest {
	std::string pack_id;
	std::string created_at;
	std::vector<PackFileEntry> files;
};

namespace packio {
	bool write_u64_le(std::ofstream& os, uint64_t v);
	bool write_u8(std::ofstream& os, uint8_t v);
	bool write_all(std::ofstream& os, const void* data, size_t len);
	std::string hex32(const std::array<uint8_t,32>& h);
	std::array<uint8_t,32> blake3_bytes(const std::string& data);
	std::array<uint8_t,32> blake3_bytes(const std::vector<uint8_t>& data);
	std::array<uint8_t,32> blake3_concat_sorted(const std::vector<PackFileEntry>& files);
	std::string now_iso8601();
	std::string detect_mime_by_ext(const std::string& path);
	std::vector<uint8_t> maybe_compress(const std::vector<uint8_t>& input, bool& compressed);
}
