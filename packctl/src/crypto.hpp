#pragma once
#include <string>
#include <vector>
#include <cstdint>

bool sign_manifest(const std::string& manifest_bytes, const std::string& private_key_pem, std::vector<uint8_t>& signature, std::vector<uint8_t>& pubkey);
bool verify_manifest(const std::string& manifest_bytes, const std::vector<uint8_t>& signature, const std::vector<uint8_t>& pubkey);
