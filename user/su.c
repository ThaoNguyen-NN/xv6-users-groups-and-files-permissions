#include "kernel/types.h"
#include "user/user.h"
#include "pwd.h"

int
main(int argc, char *argv[])
{
  char password[PWD_PASS_MAX];
  char *target;
  char *sh_argv[] = {"/bin/sh", 0};

  struct passwd *account;

  int ruid;
  int r;
  int authenticated;

  // Kiem tra so luong tham so
  if (argc > 2) {
    printf("Usage: su [user]\n");
    exit(1);
  }

  // Tai khoan dich mac dinh la root
  target = (argc == 2) ? argv[1] : "root";

  // Tra cuu tai khoan dich trong /etc/passwd
  account = getpwnam(target);

  // Tu choi neu tai khoan khong ton tai
  if (account == 0) {
    printf("su: unknown user %s\n", target);
    exit(1);
  }

  // Chi nguoi dung co UID thuc la 0 duoc bo qua xac thuc
  ruid = getruid();

  if (ruid != 0) {
    printf("Password: ");

    // Doc mat khau bang ham dung chung
    r = pwd_read_line(password, sizeof(password));

    // Xac thuc mat khau bang SHA-256
    authenticated = r == 0 && pwd_authenticate(account, password) == 0;

    // Xoa mat khau plaintext khoi bo nho
    pwd_clear_sensitive(password, sizeof(password));

    // Tu choi neu xac thuc that bai
    if (!authenticated) {
      printf("su: Authentication failed\n");
      exit(1);
    }
  }

  // Doi GID va UID sau khi xac thuc thanh cong
  if (pwd_set_identity(account) < 0) {
    printf("su: Cannot switch identity\n");
    exit(1);
  }

  // Chay shell duoi quyen cua tai khoan dich
  exec("/bin/sh", sh_argv);

  printf("su: exec shell failed\n");
  exit(1);
}
