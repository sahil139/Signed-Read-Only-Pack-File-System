#include "trailer.hpp"
#include <fstream>
#include <cstdint>

static void write_u32_le(std::ofstream& os, uint32_t v) { uint8_t b[4]; for(int i=0;i<4;++i) b[i] = (uint8_t)((v>>(8*i))&0xFF); os.write((const char*)b,4); }
static bool read_u32_le(std::ifstream& is, uint32_t& v) { uint8_t b[4]; if(!is.read((char*)b,4)) return false; v=0; for(int i=0;i<4;++i) v |= (uint32_t)b[i]<<(8*i); return true; }

bool write_sig_trailer(std::ofstream& os, const std::vector<uint8_t>& pubkey, const std::vector<uint8_t>& signature) {
	uint32_t magic = 0x4E474953; // 'SIGN' little endian stored number for readability; spec states 0x5349474E
	const char hdr[4] = {'S','I','G','1'};
	write_u32_le(os, 0x5349474E);
	os.write(hdr, 4);
	write_u32_le(os, (uint32_t)pubkey.size());
	os.write((const char*)pubkey.data(), (std::streamsize)pubkey.size());
	write_u32_le(os, (uint32_t)signature.size());
	os.write((const char*)signature.data(), (std::streamsize)signature.size());
	return os.good();
}

std::optional<SigTrailer> read_sig_trailer(std::ifstream& is) {
	// Read from end: we don't know sizes; simplest approach is to scan from current pos
	// For MVP, attempt reading magic at current pos assuming caller positioned to start of trailer
	std::streampos cur = is.tellg();
	uint32_t magic=0; if (!read_u32_le(is, magic)) { is.clear(); is.seekg(cur); return std::nullopt; }
	if (magic != 0x5349474E) { is.clear(); is.seekg(cur); return std::nullopt; }
	char hdr[4]; if (!is.read(hdr,4)) { is.clear(); is.seekg(cur); return std::nullopt; }
	if (!(hdr[0]=='S'&&hdr[1]=='I'&&hdr[2]=='G'&&hdr[3]=='1')) { is.clear(); is.seekg(cur); return std::nullopt; }
	uint32_t pklen=0; if (!read_u32_le(is, pklen)) { is.clear(); is.seekg(cur); return std::nullopt; }
	SigTrailer t; t.pubkey.resize(pklen);
	if (!is.read((char*)t.pubkey.data(), pklen)) { is.clear(); is.seekg(cur); return std::nullopt; }
	uint32_t siglen=0; if (!read_u32_le(is, siglen)) { is.clear(); is.seekg(cur); return std::nullopt; }
	t.signature.resize(siglen);
	if (!is.read((char*)t.signature.data(), siglen)) { is.clear(); is.seekg(cur); return std::nullopt; }
	return t;
}
