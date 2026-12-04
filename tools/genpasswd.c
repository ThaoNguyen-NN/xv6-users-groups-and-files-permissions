#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

#include "user/sha256.h"
#include "user/pwd.h"

#define SALT_SIZE 16

// Convert bytes to lowercase hexadecimal.
static void
to_hex(const unsigned char *data, int len, char *out)
{
  const char hex[] = "0123456789abcdef";

  for (int i = 0; i < len; i++) {
    out[i * 2] = hex[data[i] >> 4];
    out[i * 2 + 1] = hex[data[i] & 15];
  }

  out[len * 2] = '\0';
}

// Generate a random salt for each account.
static int
generate_salt(unsigned char salt[SALT_SIZE])
{
  FILE *fp = fopen("/dev/urandom", "rb");

  if (fp == NULL)
    return -1;

  size_t n = fread(salt, 1, SALT_SIZE, fp);
  fclose(fp);

  return n == SALT_SIZE ? 0 : -1;
}

// Validate UID or GID.
static int
valid_id(const char *s)
{
  char *end;
  long value;

  if (*s == '\0')
    return 0;

  for (const char *p = s; *p; p++) {
    if (*p < '0' || *p > '9')
      return 0;
  }

  errno = 0;
  value = strtol(s, &end, 10);

  return errno == 0 && *end == '\0' && value >= 0 && value <= INT_MAX;
}

// Process one account record.
static int
process_line(char *line, FILE *out)
{
  char *name;
  char *password;
  char *uid;
  char *gid;
  char *p;

  unsigned char salt[SALT_SIZE];
  unsigned char hash[SHA256_DIGEST_SIZE];

  char salt_hex[SALT_SIZE * 2 + 1];
  char hash_hex[SHA256_DIGEST_SIZE * 2 + 1];

  SHA256_CTX ctx;

  name = line;

  p = strchr(name, ':');
  if (p == NULL)
    return -1;

  *p = '\0';
  password = p + 1;

  p = strchr(password, ':');
  if (p == NULL)
    return -1;

  *p = '\0';
  uid = p + 1;

  p = strchr(uid, ':');
  if (p == NULL)
    return -1;

  *p = '\0';
  gid = p + 1;

  // Validate account fields.
  if (strlen(name) == 0 || strlen(name) >= PWD_NAME_MAX)
    return -1;

  // Reject empty or oversized passwords.
  size_t password_len = strlen(password);

  if (password_len == 0 || password_len >= PWD_PASS_MAX)
    return -1;

  if (!valid_id(uid) || !valid_id(gid))
    return -1;

  if (generate_salt(salt) < 0)
    return -1;

  // SHA256(salt_bytes || password_bytes).
  sha256_init(&ctx);

  sha256_update(&ctx, salt, SALT_SIZE);

  sha256_update(&ctx, (const unsigned char *)password,
                (unsigned int)password_len);

  sha256_final(&ctx, hash);

  to_hex(salt, SALT_SIZE, salt_hex);
  to_hex(hash, SHA256_DIGEST_SIZE, hash_hex);

  // Preserve the four-field passwd format.
  if (fprintf(out, "%s:%s$%s:%s:%s\n", name, salt_hex, hash_hex, uid, gid) < 0)
    return -1;

  return 0;
}

int
main(int argc, char *argv[])
{
  FILE *in;
  FILE *out;

  char *line = NULL;
  size_t capacity = 0;
  ssize_t n;

  unsigned int line_number = 0;
  unsigned int accounts = 0;
  int failed = 0;

  if (argc != 3) {
    fprintf(stderr, "Usage: genpasswd input output\n");
    return 1;
  }

  in = fopen(argv[1], "rb");

  if (in == NULL) {
    perror("genpasswd: input");
    return 1;
  }

  out = fopen(argv[2], "w");

  if (out == NULL) {
    perror("genpasswd: output");
    fclose(in);
    return 1;
  }

  while ((n = getline(&line, &capacity, in)) >= 0) {
    line_number++;

    // Reject embedded NUL bytes.
    if (memchr(line, '\0', (size_t)n) != NULL) {
      failed = 1;
      break;
    }

    // Remove LF or CRLF line endings.
    if (n > 0 && line[n - 1] == '\n')
      line[--n] = '\0';

    if (n > 0 && line[n - 1] == '\r')
      line[--n] = '\0';

    // Reject unexpected CR inside a record.
    if (strchr(line, '\r') != NULL) {
      failed = 1;
      break;
    }

    // Skip blank lines and comments.
    if (line[0] == '\0' || line[0] == '#')
      continue;

    if (process_line(line, out) < 0) {
      failed = 1;
      break;
    }

    accounts++;
  }

  if (!feof(in) || ferror(in) || accounts == 0)
    failed = 1;

  free(line);
  fclose(in);

  if (fclose(out) != 0)
    failed = 1;

  if (failed) {
    fprintf(stderr, "genpasswd: invalid input or I/O error at line %u\n",
            line_number);

    remove(argv[2]);
    return 1;
  }

  printf("genpasswd: generated %u accounts\n", accounts);

  return 0;
}
