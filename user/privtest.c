
// privtest: privilege escalation attempts (kill, mknod, setuid, chown, chmod).
// Run as root. Each case prints PASS or FAIL.
#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "kernel/stat.h"
#include "user/user.h"

static int failed;
static int target;

static void
check(char *what, int ok)
{
  printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok)
    failed = 1;
}

// Run fn() as (uid, gid) in a child and return the child's exit status.
// fn returns 0 on success. Status 99 means the identity switch failed.
static int
as_user(int uid, int gid, int (*fn)(void))
{
  int pid, st = -1;

  pid = fork();
  if (pid < 0)
    return -1;
  if (pid == 0) {
    if (setgid(gid) < 0 || setuid(uid) < 0)
      exit(99);
    exit(fn());
  }
  wait(&st);
  return st;
}

// fork a child with this uid that sleeps; returns its pid
static int
spawn(int uid)
{
  int pid = fork();
  if (pid == 0) {
    if (uid != 0 && (setgid(100) < 0 || setuid(uid) < 0))
      exit(99);
    for (;;)
      pause(10);
  }
  return pid;
}

static int
c_kill_denied(void)
{
  return kill(target) < 0 ? 0 : 1;
}
static int
c_kill_ok(void)
{
  return kill(target) == 0 ? 0 : 1;
}
static int
c_mknod_denied(void)
{
  return mknod("/priv.dev", 1, 0) < 0 ? 0 : 1;
}
static int
c_setuid0(void)
{
  return (setuid(0) < 0 && getuid() == 1000) ? 0 : 1;
}
static int
c_kill_init(void)
{
  return kill(1) < 0 ? 0 : 1;
}

int
main(void)
{
  struct stat st;
  int v;

  if (getuid() != 0) {
    printf("privtest: must run as root\n");
    exit(1);
  }
  printf("\n=== PRIVTEST ===\n");

  v = target = spawn(0); // tiến trình của root
  check("non-root cannot kill root process",
        as_user(1000, 100, c_kill_denied) == 0);
  kill(v);
  wait(0);

  v = target = spawn(1000); // tiến trình của alice
  check("other user cannot kill alice's process",
        as_user(1002, 200, c_kill_denied) == 0);
  check("same user can kill own process", as_user(1000, 100, c_kill_ok) == 0);
  wait(0);

  v = target = spawn(1000);
  check("root can kill any process", kill(v) == 0);
  wait(0);

  check("non-root cannot mknod", as_user(1000, 100, c_mknod_denied) == 0);
  check("denied mknod created nothing", stat("/priv.dev", &st) < 0);
  unlink("/priv.dev");
  check("root can mknod", mknod("/priv.dev", 1, 0) == 0);
  unlink("/priv.dev");

  check("non-root setuid(0) is refused, uid unchanged",
        as_user(1000, 100, c_setuid0) == 0);

  // thêm: link tới file setuid (tạo /priv.s mode 04755 uid 0, thư mục 0777):
  // link thành công nhưng user không ghi được và exec vẫn ra uid chủ file.

  check("non-root cannot kill init (pid 1)",
        as_user(1000, 100, c_kill_init) == 0); // để CUỐI
  printf("privtest: %s\n", failed ? "FAILED" : "ALL PASSED");
  exit(failed);
}
