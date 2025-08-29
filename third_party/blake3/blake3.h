#ifndef THIRD_PARTY_BLAKE3_H
#define THIRD_PARTY_BLAKE3_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BLAKE3_OUT_LEN 32

typedef struct {
    uint64_t state[4];
    uint64_t length;
} blake3_hasher;

void blake3_hasher_init(blake3_hasher *self);
void blake3_hasher_update(blake3_hasher *self, const void *input, size_t input_len);
void blake3_hasher_finalize(const blake3_hasher *self, uint8_t *out, size_t out_len);

static inline void blake3(const void *input, size_t len, uint8_t out[BLAKE3_OUT_LEN]) {
    blake3_hasher h; blake3_hasher_init(&h); blake3_hasher_update(&h, input, len); blake3_hasher_finalize(&h, out, BLAKE3_OUT_LEN);
}

#ifdef __cplusplus
}
#endif

#endif // THIRD_PARTY_BLAKE3_H
