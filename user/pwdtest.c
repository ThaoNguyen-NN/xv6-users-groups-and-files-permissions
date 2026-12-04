#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "pwd.h"
#include "sha256.h"

static int failed = 0;
static int passed = 0;

// Ghi nhan ket qua cua tung ca kiem thu
static void
check(int condition, char *message)
{
  if (condition) {
    printf("PASS: %s\n", message);
    passed++;
  } else {
    printf("FAIL: %s\n", message);
    failed++;
  }
}

// Chuyen du lieu nhi phan sang chuoi hex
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

// Tao tai khoan gia lap de kiem thu xac thuc
static void
make_test_account(struct passwd *p, const char *password)
{
  SHA256_CTX ctx;
  unsigned char salt[PWD_SALT_SIZE];
  unsigned char hash[PWD_HASH_SIZE];

  memset(p, 0, sizeof(*p));

  // Salt co dinh chi dung trong du lieu kiem thu
  for (int i = 0; i < PWD_SALT_SIZE; i++)
    salt[i] = i + 1;

  strcpy(p->pw_name, "testuser");
  p->pw_uid = 3000;
  p->pw_gid = 300;

  sha256_init(&ctx);
  sha256_update(&ctx, salt, sizeof(salt));
  sha256_update(&ctx, (const unsigned char *)password, strlen(password));
  sha256_final(&ctx, hash);

  to_hex(salt, sizeof(salt), p->pw_passwd);

  p->pw_passwd[PWD_SALT_HEX_LEN] = '$';

  to_hex(hash, sizeof(hash), p->pw_passwd + PWD_SALT_HEX_LEN + 1);
}

// Kiem thu tra cuu tai khoan
static void
test_lookup(void)
{
  struct passwd *p;

  p = getpwnam("root");
  check(p != 0 && p->pw_uid == 0 && p->pw_gid == 0, "find root");

  p = getpwnam("alice");
  check(p != 0 && p->pw_uid == 1000 && p->pw_gid == 100, "find alice");

  p = getpwnam("carol");
  check(p != 0 && p->pw_uid == 1001 && p->pw_gid == 100, "find carol");

  p = getpwnam("bob");
  check(p != 0 && p->pw_uid == 1002 && p->pw_gid == 200, "find bob");

  p = getpwuid(1000);
  check(p != 0 && strcmp(p->pw_name, "alice") == 0,
        "getpwuid(1000) returns alice");

  check(getpwnam("unknown") == 0, "unknown user returns NULL");

  check(getpwuid(9999) == 0, "unknown UID returns NULL");

  p = getpwgid(100);
  check(p != 0 && p->pw_gid == 100, "find user by GID 100");

  p = getpwnam("carol");
  check(p != 0 && strlen(p->pw_passwd) == PWD_HASH_FIELD_LEN &&
          p->pw_passwd[PWD_SALT_HEX_LEN] == '$',
        "read hashed field across blocks");
}

// Kiem thu xac thuc mat khau
static void
test_authentication(void)
{
  struct passwd p;
  char longpass[PWD_PASS_MAX + 1];

  make_test_account(&p, "Test Pass");

  check(pwd_authenticate(&p, "Test Pass") == 0, "correct password");

  check(pwd_authenticate(&p, "wrong") < 0, "wrong password rejected");

  check(pwd_authenticate(&p, "") < 0, "empty password rejected");

  check(pwd_authenticate(&p, "test pass") < 0, "password is case sensitive");

  check(pwd_authenticate(&p, "TestPass") < 0, "spaces are preserved");

  check(pwd_authenticate(0, "Test Pass") < 0, "NULL account rejected");

  check(pwd_authenticate(&p, 0) < 0, "NULL password rejected");

  // Kiem tra mat khau dai 1 byte
  make_test_account(&p, "a");

  check(pwd_authenticate(&p, "a") == 0, "one-byte password accepted");

  // Kiem tra mat khau dai 255 byte
  memset(longpass, 'a', PWD_PASS_MAX - 1);
  longpass[PWD_PASS_MAX - 1] = '\0';

  make_test_account(&p, longpass);

  check(pwd_authenticate(&p, longpass) == 0, "255-byte password accepted");

  // Kiem tra mat khau dai 256 byte
  longpass[PWD_PASS_MAX - 1] = 'a';
  longpass[PWD_PASS_MAX] = '\0';

  check(pwd_authenticate(&p, longpass) < 0, "256-byte password rejected");

  // Kiem tra dinh dang salt va hash khong hop le
  make_test_account(&p, "Test Pass");
  p.pw_passwd[0] = 'z';

  check(pwd_authenticate(&p, "Test Pass") < 0, "invalid salt rejected");

  make_test_account(&p, "Test Pass");
  p.pw_passwd[PWD_SALT_HEX_LEN] = ':';

  check(pwd_authenticate(&p, "Test Pass") < 0, "invalid separator rejected");

  make_test_account(&p, "Test Pass");
  p.pw_passwd[PWD_HASH_FIELD_LEN - 1] = 'z';

  check(pwd_authenticate(&p, "Test Pass") < 0, "invalid hash rejected");

  make_test_account(&p, "Test Pass");
  p.pw_passwd[20] = '\0';

  check(pwd_authenticate(&p, "Test Pass") < 0, "truncated hash field rejected");

  // Khong cho phep xac thuc theo dinh dang cu
  strcpy(p.pw_passwd, "Test Pass");

  check(pwd_authenticate(&p, "Test Pass") < 0, "plaintext format rejected");

  pwd_clear_sensitive(longpass, sizeof(longpass));
  pwd_clear_sensitive(&p, sizeof(p));
}

int
main(void)
{
  struct stat st;

  printf("\n=== UGP-42 PWDTEST ===\n");

  if (stat("/etc/passwd", &st) < 0) {
    printf("FAIL: /etc/passwd does not exist\n");
    printf("pwdtest: FAILED\n");
    exit(1);
  }

  test_lookup();
  test_authentication();

  printf("\nRESULT: %d passed, %d failed\n", passed, failed);

  if (failed == 0) {
    printf("pwdtest: ALL PASSED\n");
    exit(0);
  }

  printf("pwdtest: FAILED\n");
  exit(1);
}
