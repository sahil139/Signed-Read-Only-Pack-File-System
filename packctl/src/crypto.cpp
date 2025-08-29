#include "crypto.hpp"
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/err.h>
#include <vector>
#include <memory>

static std::string openssl_err() {
	char buf[256]; unsigned long e = ERR_get_error(); ERR_error_string_n(e, buf, sizeof(buf)); return std::string(buf);
}

bool sign_manifest(const std::string& manifest_bytes, const std::string& private_key_pem, std::vector<uint8_t>& signature, std::vector<uint8_t>& pubkey) {
	BIO* bio = BIO_new_mem_buf(private_key_pem.data(), (int)private_key_pem.size());
	if (!bio) return false;
	EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
	BIO_free(bio);
	if (!pkey) return false;
	// Extract raw public key
	size_t publen=0; EVP_PKEY_get_raw_public_key(pkey, nullptr, &publen); pubkey.resize(publen);
	if (EVP_PKEY_get_raw_public_key(pkey, pubkey.data(), &publen) != 1) { EVP_PKEY_free(pkey); return false; }
	EVP_MD_CTX* mdctx = EVP_MD_CTX_new(); if (!mdctx) { EVP_PKEY_free(pkey); return false; }
	bool ok=false;
	do {
		if (EVP_DigestSignInit(mdctx, nullptr, nullptr, nullptr, pkey) != 1) break;
		if (EVP_DigestSign(mdctx, nullptr, &publen, (const unsigned char*)manifest_bytes.data(), manifest_bytes.size()) != 1) break;
		size_t siglen=0;
		if (EVP_DigestSign(mdctx, nullptr, &siglen, (const unsigned char*)manifest_bytes.data(), manifest_bytes.size()) != 1) break;
		signature.resize(siglen);
		if (EVP_DigestSign(mdctx, signature.data(), &siglen, (const unsigned char*)manifest_bytes.data(), manifest_bytes.size()) != 1) break;
		signature.resize(siglen);
		ok = true;
	} while(false);
	EVP_MD_CTX_free(mdctx);
	EVP_PKEY_free(pkey);
	return ok;
}

bool verify_manifest(const std::string& manifest_bytes, const std::vector<uint8_t>& signature, const std::vector<uint8_t>& pubkey) {
	EVP_PKEY* pkey = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, pubkey.data(), pubkey.size());
	if (!pkey) return false;
	EVP_MD_CTX* mdctx = EVP_MD_CTX_new(); if (!mdctx) { EVP_PKEY_free(pkey); return false; }
	bool ok=false;
	do {
		if (EVP_DigestVerifyInit(mdctx, nullptr, nullptr, nullptr, pkey) != 1) break;
		if (EVP_DigestVerify(mdctx, signature.data(), signature.size(), (const unsigned char*)manifest_bytes.data(), manifest_bytes.size()) != 1) break;
		ok = true;
	} while(false);
	EVP_MD_CTX_free(mdctx);
	EVP_PKEY_free(pkey);
	return ok;
}
