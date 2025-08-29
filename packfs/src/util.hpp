#pragma once
#include <string>
#include <array>
#include <cstdint>
#include <vector>
#include <functional>
extern "C" {
#include <blake3.h>
}

inline std::array<uint8_t,32> blake3_bytes(const void* data, size_t n) {
	std::array<uint8_t,32> out{}; blake3(data, n, out.data()); return out;
}

inline uint64_t stable_hash64(const std::string& s) {
	auto h = blake3_bytes(s.data(), s.size());
	uint64_t v=0; for (int i=0;i<8;++i) v |= ((uint64_t)h[i]) << (8*i); return v;
}
