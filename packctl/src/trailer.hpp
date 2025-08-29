#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <optional>

struct SigTrailer { std::vector<uint8_t> pubkey; std::vector<uint8_t> signature; };

bool write_sig_trailer(std::ofstream& os, const std::vector<uint8_t>& pubkey, const std::vector<uint8_t>& signature);
std::optional<SigTrailer> read_sig_trailer(std::ifstream& is);
