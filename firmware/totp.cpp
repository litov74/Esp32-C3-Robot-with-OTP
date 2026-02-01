#include "totp.h"
#include <string.h>
#include <ctype.h>

static const char* SECRET_BASE32 = "SECRET_KEY";

static uint8_t key[64];
static uint8_t keyLen;

typedef struct {
  uint32_t state[5];
  uint64_t count;
  uint8_t buffer[64];
} SHA1_CTX;

#define ROL32(a,b) (((a) << (b)) | ((a) >> (32-(b))))

static void SHA1Transform(uint32_t state[5], const uint8_t buffer[64]) {
  uint32_t a,b,c,d,e,t,W[80];

  for (int i = 0; i < 16; i++) {
    W[i]  = (uint32_t)buffer[i*4+0] << 24;
    W[i] |= (uint32_t)buffer[i*4+1] << 16;
    W[i] |= (uint32_t)buffer[i*4+2] << 8;
    W[i] |= (uint32_t)buffer[i*4+3];
  }

  for (int i = 16; i < 80; i++)
    W[i] = ROL32(W[i-3] ^ W[i-8] ^ W[i-14] ^ W[i-16], 1);

  a = state[0];
  b = state[1];
  c = state[2];
  d = state[3];
  e = state[4];

  for (int i = 0; i < 80; i++) {
    if (i < 20)
      t = ((b & c) | ((~b) & d)) + 0x5A827999;
    else if (i < 40)
      t = (b ^ c ^ d) + 0x6ED9EBA1;
    else if (i < 60)
      t = ((b & c) | (b & d) | (c & d)) + 0x8F1BBCDC;
    else
      t = (b ^ c ^ d) + 0xCA62C1D6;

    t += ROL32(a,5) + e + W[i];
    e = d;
    d = c;
    c = ROL32(b,30);
    b = a;
    a = t;
  }

  state[0] += a;
  state[1] += b;
  state[2] += c;
  state[3] += d;
  state[4] += e;
}

static void SHA1Init(SHA1_CTX *ctx) {
  ctx->state[0] = 0x67452301;
  ctx->state[1] = 0xEFCDAB89;
  ctx->state[2] = 0x98BADCFE;
  ctx->state[3] = 0x10325476;
  ctx->state[4] = 0xC3D2E1F0;
  ctx->count = 0;
}

static void SHA1Update(SHA1_CTX *ctx, const uint8_t *data, size_t len) {
  size_t i, j = (ctx->count >> 3) & 63;
  ctx->count += ((uint64_t)len) << 3;

  for (i = 0; i < len; i++) {
    ctx->buffer[j++] = data[i];
    if (j == 64) {
      SHA1Transform(ctx->state, ctx->buffer);
      j = 0;
    }
  }
}

static void SHA1Final(uint8_t digest[20], SHA1_CTX *ctx) {
  uint8_t finalcount[8];
  for (int i = 0; i < 8; i++)
    finalcount[i] = (uint8_t)((ctx->count >> ((7 - i) * 8)) & 255);

  SHA1Update(ctx, (uint8_t*)"\200", 1);
  while ((ctx->count & 504) != 448)
    SHA1Update(ctx, (uint8_t*)"\0", 1);

  SHA1Update(ctx, finalcount, 8);

  for (int i = 0; i < 20; i++)
    digest[i] = (uint8_t)((ctx->state[i >> 2] >> ((3 - (i & 3)) * 8)) & 255);
}

static void hmac_sha1(
  const uint8_t *key, size_t keyLen,
  const uint8_t *msg, size_t msgLen,
  uint8_t *digest
) {
  uint8_t k0[64] = {0};
  uint8_t ipad[64], opad[64];

  if (keyLen > 64) {
    SHA1_CTX t;
    SHA1Init(&t);
    SHA1Update(&t, key, keyLen);
    SHA1Final(k0, &t);
  } else {
    memcpy(k0, key, keyLen);
  }

  for (int i = 0; i < 64; i++) {
    ipad[i] = k0[i] ^ 0x36;
    opad[i] = k0[i] ^ 0x5C;
  }

  uint8_t innerHash[20];
  SHA1_CTX ctx;

  SHA1Init(&ctx);
  SHA1Update(&ctx, ipad, 64);
  SHA1Update(&ctx, msg, msgLen);
  SHA1Final(innerHash, &ctx);

  SHA1Init(&ctx);
  SHA1Update(&ctx, opad, 64);
  SHA1Update(&ctx, innerHash, 20);
  SHA1Final(digest, &ctx);
}

static uint8_t base32_decode(const char *input, uint8_t *output) {
  const char *alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
  int buffer = 0, bitsLeft = 0, count = 0;

  for (; *input; input++) {
    char c = toupper(*input);
    if (c == '=') break;

    const char *p = strchr(alphabet, c);
    if (!p) continue;

    buffer = (buffer << 5) | (p - alphabet);
    bitsLeft += 5;

    if (bitsLeft >= 8) {
      output[count++] = (buffer >> (bitsLeft - 8)) & 0xFF;
      bitsLeft -= 8;
    }
  }
  return count;
}


static uint32_t generateTOTP(uint64_t unixTime) {
  uint64_t counter = unixTime / 30;
  uint8_t msg[8];

  for (int i = 7; i >= 0; i--) {
    msg[i] = counter & 0xFF;
    counter >>= 8;
  }

  uint8_t hash[20];
  hmac_sha1(key, keyLen, msg, 8, hash);

  int offset = hash[19] & 0x0F;
  uint32_t bin =
    ((hash[offset] & 0x7F) << 24) |
    ((hash[offset + 1] & 0xFF) << 16) |
    ((hash[offset + 2] & 0xFF) << 8) |
    (hash[offset + 3] & 0xFF);

  return bin % 1000000;
}


void totpInit() {
  keyLen = base32_decode(SECRET_BASE32, key);
}

uint32_t getTOTP(uint64_t unixTime) {
  return generateTOTP(unixTime);
}
