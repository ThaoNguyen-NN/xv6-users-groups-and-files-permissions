
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"
#include "pwd.h"
#include "sha256.h"

#define PASSWD_FILE "/etc/passwd"
#define LINE_MAX    512
#define READ_SIZE   64

// Vung nho luu ket qua tra cuu
static struct passwd result;

// Tach mot truong chuoi truoc dau ':'
static int
read_field(char **p, char *dest, int max)
{
  int i = 0;

  while (**p != ':' && **p != '\0') {
    if (i >= max - 1)
      return -1;

    dest[i++] = **p;
    (*p)++;
  }

  if (i == 0 || **p != ':')
    return -1;

  dest[i] = '\0';
  (*p)++;
  return 0;
}

// Chuyen UID hoac GID tu chuoi sang so
static int
read_number(char **p, int *value, int last)
{
  int n = 0;
  int digit;

  if (**p < '0' || **p > '9')
    return -1;

  while (**p >= '0' && **p <= '9') {
    digit = **p - '0';

    if (n > (2147483647 - digit) / 10)
      return -1;

    n = n * 10 + digit;
    (*p)++;
  }

  if (last) {
    if (**p != '\0')
      return -1;
  } else {
    if (**p != ':')
      return -1;
    (*p)++;
  }

  *value = n;
  return 0;
}

// Phan tich mot dong passwd
static int
parse_line(char *line, struct passwd *user)
{
  char *p = line;

  if (*p == '\0' || *p == '#')
    return -1;

  if (read_field(&p, user->pw_name, sizeof(user->pw_name)) < 0)
    return -1;

  if (read_field(&p, user->pw_passwd, sizeof(user->pw_passwd)) < 0)
    return -1;

  if (read_number(&p, &user->pw_uid, 0) < 0)
    return -1;

  if (read_number(&p, &user->pw_gid, 1) < 0)
    return -1;

  return 0;
}

// Kiem tra mot dong co khop yeu cau khong
// type = 0: ten, 1: UID, 2: GID
static int
match_line(char *line, int type, const char *name, int id)
{
  struct passwd temp;
  int match = 0;

  if (parse_line(line, &temp) < 0)
    return 0;

  if (type == 0)
    match = (strcmp(temp.pw_name, name) == 0);
  else if (type == 1)
    match = (temp.pw_uid == id);
  else if (type == 2)
    match = (temp.pw_gid == id);

  if (match)
    result = temp;

  return match;
}

// Ham tra cuu chung: doc file theo tung khoi
static struct passwd *
lookup(int type, const char *name, int id)
{
  int fd;
  int n;
  int used = 0;
  int too_long = 0;
  int i;
  char block[READ_SIZE];
  char line[LINE_MAX];

  fd = open(PASSWD_FILE, O_RDONLY);

  if (fd < 0)
    return 0;

  while ((n = read(fd, block, sizeof(block))) > 0) {
    for (i = 0; i < n; i++) {
      char c = block[i];

      if (c == '\r' || c == '\0') {
        too_long = 1;
        continue;
      }
      if (c == '\n') {
        if (!too_long) {
          line[used] = '\0';

          if (match_line(line, type, name, id)) {
            close(fd);
            return &result;
          }
        }

        used = 0;
        too_long = 0;
        continue;
      }

      if (!too_long) {
        if (used < LINE_MAX - 1)
          line[used++] = c;
        else
          too_long = 1;
      }
    }
  }

  // Xu ly dong cuoi khong co ky tu xuong dong
  if (n == 0 && !too_long && used > 0) {
    line[used] = '\0';

    if (match_line(line, type, name, id)) {
      close(fd);
      return &result;
    }
  }

  close(fd);
  return 0;
}

// Tim theo ten
struct passwd *
getpwnam(const char *name)
{
  if (name == 0)
    return 0;

  return lookup(0, name, 0);
}

// Tim theo UID
struct passwd *
getpwuid(int uid)
{
  if (uid < 0)
    return 0;

  return lookup(1, 0, uid);
}

// Tim user dau tien co GID tuong ung
struct passwd *
getpwgid(int gid)
{
  if (gid < 0)
    return 0;

  return lookup(2, 0, gid);
}

// Convert one lowercase hexadecimal character.
static int
hex_value(char c)
{
  if (c >= '0' && c <= '9')
    return c - '0';

  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;

  return -1;
}

// Decode hexadecimal characters into raw bytes.
static int
decode_hex(const char *hex, unsigned char *out, int len)
{
  int i;
  int high, low;

  for (i = 0; i < len; i++) {
    high = hex_value(hex[i * 2]);
    low = hex_value(hex[i * 2 + 1]);

    if (high < 0 || low < 0)
      return -1;

    out[i] = (unsigned char)((high << 4) | low);
  }

  return 0;
}

// Clear sensitive temporary data.
void
pwd_clear_sensitive(void *buf, unsigned int len)
{
  volatile unsigned char *p = buf;

  while (len > 0) {
    *p++ = 0;
    len--;
  }
}

// Return 0 on success, -1 on EOF/error,
// -2 on empty, oversized or invalid input.
int
pwd_read_line(char *buf, int max)
{
  char c;
  int n = 0;
  int invalid = 0;
  int pending_cr = 0;

  if (buf == 0 || max < 2)
    return -2;

  pwd_clear_sensitive(buf, max);

  for (;;) {
    int r = read(0, &c, 1);

    if (r <= 0) {
      pwd_clear_sensitive(buf, max);
      return -1;
    }

    if (c == '\n') {
      if (invalid || n == 0) {
        pwd_clear_sensitive(buf, max);
        return -2;
      }

      buf[n] = '\0';
      return 0;
    }

    // A CR is accepted only before LF.
    if (pending_cr)
      invalid = 1;

    if (c == '\r') {
      pending_cr = 1;
      continue;
    }

    // Reject embedded NUL bytes.
    if (c == '\0') {
      invalid = 1;
      continue;
    }

    // Drain the entire line on overflow.
    if (n < max - 1)
      buf[n++] = c;
    else
      invalid = 1;
  }
}
// Authenticate using SHA256(salt || password).
int
pwd_authenticate(const struct passwd *user, const char *password)
{
  SHA256_CTX ctx;

  unsigned char salt[PWD_SALT_SIZE];
  unsigned char expected[PWD_HASH_SIZE];
  unsigned char actual[PWD_HASH_SIZE];

  unsigned int password_len = 0;
  unsigned int field_len = 0;
  unsigned int diff = 0;
  int i;

  if (user == 0 || password == 0)
    return -1;

  // Reject empty, oversized or invalid passwords.
  while (password_len < PWD_PASS_MAX && password[password_len] != '\0') {
    if (password[password_len] == '\r' || password[password_len] == '\n')
      return -1;

    password_len++;
  }

  if (password_len == 0 || password_len >= PWD_PASS_MAX)
    return -1;

  // Validate the exact salt$hash format.
  while (field_len < PWD_PASS_MAX && user->pw_passwd[field_len] != '\0')
    field_len++;

  if (field_len != PWD_HASH_FIELD_LEN)
    return -1;

  if (user->pw_passwd[PWD_SALT_HEX_LEN] != '$')
    return -1;

  // Decode the salt and expected hash.
  if (decode_hex(user->pw_passwd, salt, PWD_SALT_SIZE) < 0)
    return -1;

  if (decode_hex(user->pw_passwd + PWD_SALT_HEX_LEN + 1, expected,
                 PWD_HASH_SIZE) < 0)
    return -1;

  // Hash the raw salt followed by the password.
  sha256_init(&ctx);

  sha256_update(&ctx, salt, PWD_SALT_SIZE);

  sha256_update(&ctx, (const unsigned char *)password, password_len);

  sha256_final(&ctx, actual);

  // Compare all digest bytes without early exit.
  for (i = 0; i < PWD_HASH_SIZE; i++)
    diff |= actual[i] ^ expected[i];

  pwd_clear_sensitive(&ctx, sizeof(ctx));
  pwd_clear_sensitive(actual, sizeof(actual));
  pwd_clear_sensitive(expected, sizeof(expected));
  pwd_clear_sensitive(salt, sizeof(salt));
  return diff == 0 ? 0 : -1;
}

int
pwd_set_identity(const struct passwd *user)
{
  if (user == 0)
    return -1;

  if (setgid(user->pw_gid) < 0)
    return -1;

  if (setuid(user->pw_uid) < 0)
    return -1;

  return 0;
}
