// negtest: negative cases and setuid rules for link, chmod, chown, exec and
// directory access by root. Run as root. Each case prints PASS or FAIL.

#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "kernel/stat.h"
#include "user/user.h"

#define SUID 04000

static int failed;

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

static int
getmode(char *path)
{
  struct stat st;

  if (stat(path, &st) < 0)
    return -1;
  return st.mode;
}

static int
getuidof(char *path)
{
  struct stat st;

  if (stat(path, &st) < 0)
    return -1;
  return st.uid;
}

// Create (or truncate) a file with content, then set owner and mode.
// chown comes first because it clears the setuid bit.
static int
mkfile(char *path, char *content, int uid, int gid, int mode)
{
  int fd;

  fd = open(path, O_CREATE | O_RDWR | O_TRUNC);
  if (fd < 0)
    return -1;
  if (content && write(fd, content, strlen(content)) < 0) {
    close(fd);
    return -1;
  }
  close(fd);
  if (chown(path, uid, gid) < 0 || chmod(path, mode) < 0)
    return -1;
  return 0;
}

// Copy src to dst as root (used to get an ELF file we can give a mode).
static int
copyfile(char *src, char *dst)
{
  char buf[512];
  int in, out, n;

  in = open(src, O_RDONLY);
  out = open(dst, O_CREATE | O_WRONLY | O_TRUNC);
  if (in < 0 || out < 0) {
    if (in >= 0)
      close(in);
    if (out >= 0)
      close(out);
    return -1;
  }
  while ((n = read(in, buf, sizeof(buf))) > 0) {
    if (write(out, buf, n) != n) {
      close(in);
      close(out);
      return -1;
    }
  }
  close(in);
  close(out);
  return n < 0 ? -1 : 0;
}

// ---- children run with a lowered identity ----

static int
c_link(void)
{
  return link("/negtest.src", "/negtest.d/x") == 0 ? 0 : 1;
}

static int
c_root_dir(void)
{
  int fd;

  if (chdir("/negtest.d") < 0)
    return 1;
  fd = open("/negtest.d/r", O_CREATE | O_RDWR);
  if (fd < 0)
    return 2;
  close(fd);
  if (unlink("/negtest.d/r") < 0)
    return 3;
  return 0;
}

static int
c_chmod_other(void)
{
  return chmod("/negtest.f", 0777) < 0 ? 0 : 1;
}

static int
c_chown_other(void)
{
  return chown("/negtest.f", 1002, 200) < 0 ? 0 : 1;
}

static int
c_chmod_owner(void)
{
  return chmod("/negtest.f", 0600) == 0 ? 0 : 1;
}

static int
c_chown_owner(void)
{
  // Even the owner may not chown (only root can).
  return chown("/negtest.f", 1000, 100) < 0 ? 0 : 1;
}

static int
c_write_w(void)
{
  int fd = open("/negtest.w", O_WRONLY);

  if (fd < 0)
    return 1;
  if (write(fd, "b", 1) != 1)
    return 2;
  close(fd);
  return 0;
}

static int
c_write_o(void)
{
  int fd = open("/negtest.o", O_WRONLY);

  if (fd < 0)
    return 1;
  if (write(fd, "b", 1) != 1)
    return 2;
  close(fd);
  return 0;
}

static int
c_trunc_w(void)
{
  int fd = open("/negtest.t", O_WRONLY | O_TRUNC);

  if (fd < 0)
    return 1;
  close(fd);
  return 0;
}

// Fork, drop to (uid, gid), exec path with --probe and the identity the
// program should see. Returns the child's exit status:
//   0 = exec ran and the identity matched   1 = exec ran, identity differs
//   2 = exec was refused, uid unchanged     3 = exec refused, uid changed
static int
try_exec(int uid, int gid, char *path, char *eu, char *ru, char *eg)
{
  char *av[6];
  int pid, st = -1;

  pid = fork();
  if (pid < 0)
    return -1;
  if (pid == 0) {
    if (setgid(gid) < 0 || setuid(uid) < 0)
      exit(99);
    av[0] = path;
    av[1] = "--probe";
    av[2] = eu;
    av[3] = ru;
    av[4] = eg;
    av[5] = 0;
    exec(path, av);
    exit(getuid() == uid ? 2 : 3);
  }
  wait(&st);
  return st;
}

static void
cleanup(void)
{
  chmod("/negtest.d", 0755);
  unlink("/negtest.d/x");
  unlink("/negtest.d/r");
  unlink("/negtest.d");
  unlink("/negtest.src");
  unlink("/negtest.f");
  unlink("/negtest.s");
  unlink("/negtest.w");
  unlink("/negtest.o");
  unlink("/negtest.t");
  unlink("/negtest.bin");
  unlink("/negtest.txt");
}

int
main(int argc, char *argv[])
{
  struct stat st;
  int fd;

  // Probe mode: used by exec cases below, exits 0 if the identity matches.
  if (argc >= 5 && strcmp(argv[1], "--probe") == 0) {
    int ok = getuid() == atoi(argv[2]) && getruid() == atoi(argv[3]) &&
             getgid() == atoi(argv[4]);
    exit(ok ? 0 : 1);
  }

  if (getuid() != 0) {
    printf("negtest: must run as root\n");
    exit(1);
  }

  cleanup();
  printf("\n=== NEGTEST ===\n");

  // ---- link needs WRITE+SEARCH on the target directory ----
  check("setup dir and source", mkdir("/negtest.d") == 0 &&
                                  mkfile("/negtest.src", "s", 0, 0, 0644) == 0);
  check("link into dir without write permission is denied",
        as_user(1000, 100, c_link) == 1);
  check("denied link left no name behind", stat("/negtest.d/x", &st) < 0);
  check("denied link did not change nlink",
        stat("/negtest.src", &st) == 0 && st.nlink == 1);
  unlink("/negtest.d/x"); // before the fix the denied link above succeeded
  chmod("/negtest.d", 0777);
  check("link into writable dir is allowed", as_user(1000, 100, c_link) == 0);
  unlink("/negtest.d/x");

  // ---- root may use a directory that has no execute bit ----
  chmod("/negtest.d", 0600);
  check("root chdir/create/unlink in 0600 dir", as_user(0, 0, c_root_dir) == 0);
  chmod("/negtest.d", 0755);

  // ---- chmod ----
  check("setup file owned by 1000",
        mkfile("/negtest.f", "f", 1000, 100, 0644) == 0);
  check("chmod by non-owner is denied", as_user(1002, 200, c_chmod_other) == 0);
  check("denied chmod left mode unchanged",
        (getmode("/negtest.f") & 07777) == 0644);
  check("chmod by owner is allowed", as_user(1000, 100, c_chmod_owner) == 0);
  check("owner chmod changed mode", (getmode("/negtest.f") & 07777) == 0600);
  check("root chmod keeps only 04777",
        chmod("/negtest.f", 07777) == 0 &&
          (getmode("/negtest.f") & 07777) == 04777);
  check("chmod of missing path fails", chmod("/negtest.none", 0644) < 0);

  // ---- chown ----
  check("chown by non-root is denied", as_user(1002, 200, c_chown_other) == 0);
  check("chown by the owner is denied too",
        as_user(1000, 100, c_chown_owner) == 0);
  check("denied chown left owner unchanged", getuidof("/negtest.f") == 1000);
  check("chown of missing path fails", chown("/negtest.none", 0, 0) < 0);
  check("chown with negative uid fails", chown("/negtest.f", -1, 0) < 0);
  check("chown with negative gid fails", chown("/negtest.f", 0, -1) < 0);
  check("root chown works",
        chown("/negtest.f", 1002, 200) == 0 && getuidof("/negtest.f") == 1002);

  // ---- setuid bit rules ----
  check("setup setuid file", mkfile("/negtest.s", "s", 0, 0, 04755) == 0);
  check("setuid bit set", (getmode("/negtest.s") & SUID) != 0);
  check("chown clears setuid", chown("/negtest.s", 1000, 100) == 0 &&
                                 (getmode("/negtest.s") & SUID) == 0);
  check("chown keeps the 9 permission bits",
        (getmode("/negtest.s") & 0777) == 0755);

  check("setup setuid file writable by all",
        mkfile("/negtest.w", "w", 0, 0, 04666) == 0);
  check("write by non-root succeeds", as_user(1000, 100, c_write_w) == 0);
  check("write by non-root clears setuid", (getmode("/negtest.w") & SUID) == 0);
  check("write kept the 9 permission bits",
        (getmode("/negtest.w") & 0777) == 0666);

  check("setup setuid file again", mkfile("/negtest.w", "w", 0, 0, 04666) == 0);
  fd = open("/negtest.w", O_WRONLY);
  check("root opens setuid file", fd >= 0);
  if (fd >= 0) {
    check("root write succeeds", write(fd, "r", 1) == 1);
    close(fd);
  }
  check("write by root keeps setuid", (getmode("/negtest.w") & SUID) != 0);

  check("setup setuid file owned by 1000",
        mkfile("/negtest.o", "o", 1000, 100, 04755) == 0);
  check("owner (non-root) write succeeds", as_user(1000, 100, c_write_o) == 0);
  check("owner (non-root) write clears setuid",
        (getmode("/negtest.o") & SUID) == 0);

  check("setup setuid file for O_TRUNC",
        mkfile("/negtest.t", "t", 0, 0, 04666) == 0);
  check("O_TRUNC by non-root succeeds", as_user(1000, 100, c_trunc_w) == 0);
  check("O_TRUNC by non-root clears setuid",
        (getmode("/negtest.t") & SUID) == 0);

  // ---- exec: permission and setuid owner ----
  check("copy an ELF file", copyfile("/bin/negtest", "/negtest.bin") == 0);
  check("write non-ELF file",
        mkfile("/negtest.txt", "hello", 1002, 200, 04755) == 0);

  chown("/negtest.bin", 1002, 200);
  chmod("/negtest.bin", 04755);
  check("setuid exec: uid becomes the file owner, ruid and gid unchanged",
        try_exec(1000, 100, "/negtest.bin", "1002", "1000", "100") == 0);

  chmod("/negtest.bin", 0755);
  check("plain exec keeps uid",
        try_exec(1000, 100, "/negtest.bin", "1000", "1000", "100") == 0);

  chmod("/negtest.bin", 04644);
  check("setuid file without execute bit is refused, uid unchanged",
        try_exec(1000, 100, "/negtest.bin", "1002", "1000", "100") == 2);

  chmod("/negtest.bin", 0700);
  check("exec of another user's 0700 file is refused",
        try_exec(1000, 100, "/negtest.bin", "1000", "1000", "100") == 2);

  chmod("/negtest.bin", 0644);
  check("root exec of a file with no execute bit is refused",
        try_exec(0, 0, "/negtest.bin", "0", "0", "0") == 2);

  chmod("/negtest.bin", 0755);
  check("root exec of an executable file works",
        try_exec(0, 0, "/negtest.bin", "0", "0", "0") == 0);

  check("failed setuid exec (not an ELF) leaves uid unchanged",
        try_exec(1000, 100, "/negtest.txt", "1002", "1000", "100") == 2);

  cleanup();
  printf("negtest: %s\n", failed ? "FAILED" : "ALL PASSED");
  exit(failed);
}
