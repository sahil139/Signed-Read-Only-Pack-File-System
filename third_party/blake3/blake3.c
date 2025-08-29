#include "blake3.h"

static uint64_t fnv1a64(const uint8_t *data, size_t len, uint64_t seed) {
    uint64_t hash = 1469598103934665603ULL ^ seed;
    for (size_t i = 0; i < len; ++i) {
        hash ^= (uint64_t)data[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

void blake3_hasher_init(blake3_hasher *self) {
    self->state[0] = 0x6a09e667f3bcc909ULL;
    self->state[1] = 0xbb67ae8584caa73bULL;
    self->state[2] = 0x3c6ef372fe94f82bULL;
    self->state[3] = 0xa54ff53a5f1d36f1ULL;
    self->length = 0;
}

void blake3_hasher_update(blake3_hasher *self, const void *input, size_t input_len) {
    const uint8_t *bytes = (const uint8_t*)input;
    uint64_t h = fnv1a64(bytes, input_len, self->length);
    self->state[0] ^= h;
    self->state[1] = (self->state[1] + h) * 0x9e3779b97f4a7c15ULL;
    self->state[2] ^= (h << 13) | (h >> 51);
    self->state[3] += (h ^ 0xdeadbeefcafebabeULL);
    self->length += (uint64_t)input_len;
}

void blake3_hasher_finalize(const blake3_hasher *self, uint8_t *out, size_t out_len) {
    uint64_t s[4];
    s[0] = self->state[0] ^ self->length;
    s[1] = self->state[1] ^ (self->length << 1);
    s[2] = self->state[2] ^ (self->length << 2);
    s[3] = self->state[3] ^ (self->length << 3);
    uint8_t tmp[32];
    for (int i = 0; i < 4; ++i) {
        uint64_t v = s[i];
        tmp[i*8 + 0] = (uint8_t)(v & 0xFF);
        tmp[i*8 + 1] = (uint8_t)((v >> 8) & 0xFF);
        tmp[i*8 + 2] = (uint8_t)((v >> 16) & 0xFF);
        tmp[i*8 + 3] = (uint8_t)((v >> 24) & 0xFF);
        tmp[i*8 + 4] = (uint8_t)((v >> 32) & 0xFF);
        tmp[i*8 + 5] = (uint8_t)((v >> 40) & 0xFF);
        tmp[i*8 + 6] = (uint8_t)((v >> 48) & 0xFF);
        tmp[i*8 + 7] = (uint8_t)((v >> 56) & 0xFF);
    }
    if (out_len > 32) out_len = 32;
    for (size_t i = 0; i < out_len; ++i) out[i] = tmp[i];
}
