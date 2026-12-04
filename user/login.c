#include "kernel/types.h"
#include "user/user.h"
#include "pwd.h"

int
main(void)
{
  char username[PWD_NAME_MAX];
  char password[PWD_PASS_MAX];
  char *argv[] = {"sh", 0};
  struct passwd *account;
  int r;
  int authenticated;

  for (;;) {
    printf("login: ");

    r = pwd_read_line(username, sizeof(username));

    if (r == -1)
      exit(1);

    if (r != 0) {
      printf("Login incorrect\n");
      continue;
    }

    printf("Password: ");

    r = pwd_read_line(password, sizeof(password));

    if (r == -1)
      exit(1);

    if (r != 0) {
      printf("Login incorrect\n");
      continue;
    }

    // Tra cuu tai khoan trong /etc/passwd
    account = getpwnam(username);

    // Xac thuc mat khau bang ham dung chung
    authenticated = account != 0 && pwd_authenticate(account, password) == 0;

    // Xoa mat khau plaintext khoi bo nho
    pwd_clear_sensitive(password, sizeof(password));

    // Tu choi user khong ton tai hoac sai mat khau
    if (!authenticated) {
      printf("Login incorrect\n");
      continue;
    }

    // Doi GID va UID sau khi xac thuc thanh cong
    if (pwd_set_identity(account) < 0) {
      printf("login: cannot switch identity\n");
      exit(1);
    }

    // Chay shell duoi quyen user vua dang nhap
    exec("/bin/sh", argv);

    printf("login: exec sh failed\n");
    exit(1);
  }
}
