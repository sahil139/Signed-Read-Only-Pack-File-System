#pragma once
#include <string>
#include <vector>
#include <array>
#include <cstdint>
#include "fs.hpp"

namespace manifest {
	struct Header { char magic[8]; uint64_t manifest_size; };
	bool read_exact(int fd, uint64_t off, void* buf, size_t n);
	bool parse_header(int fd, Header& h);
	bool parse_manifest_json(const std::string& json, PackManifest& m);
	bool read_sig_trailer(int fd, uint64_t after_offset, std::vector<uint8_t>& pubkey, std::vector<uint8_t>& signature);
}
