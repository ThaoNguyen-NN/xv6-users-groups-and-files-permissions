#ifndef USER_SHA256_H
#define USER_SHA256_H

#define SHA256_BLOCK_SIZE  64
#define SHA256_DIGEST_SIZE 32

typedef struct {
  unsigned int state[8];
  unsigned long long total;
  unsigned int used;
  unsigned char block[SHA256_BLOCK_SIZE];
} SHA256_CTX;

void sha256_init(SHA256_CTX *ctx);

void sha256_update(SHA256_CTX *ctx, const unsigned char *data,
                   unsigned int len);

void sha256_final(SHA256_CTX *ctx, unsigned char hash[SHA256_DIGEST_SIZE]);

#endif
