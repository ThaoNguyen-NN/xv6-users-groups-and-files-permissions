#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"
#include "pwd.h"

#define INT_MAX_VALUE 2147483647
#define OWNER_PATH    "/edgecase-owner"

static int total;
static int failures;

static void
count_result(int passed)
{
  total++;
  if (!passed)
    failures++;
}

static char *
mode_name(uint mode)
{
  if (mode == 04755)
    return "4755";
  if (mode == 0755)
    return "0755";
  return "OTHER";
}

// Run each setuid test in a separate child process.
static void
run_setuid_case(char *name, int value, int expected_ret, int expected_uid,
                int expected_ruid, int expected_gid, int nonroot)
{
  int pid;
  int status = -1;

  pid = fork();

  if (pid < 0) {
    printf("SETUID case=%s ERROR=fork FAIL\n", name);
    count_result(0);
    return;
  }

  if (pid == 0) {
    int ret;
    int actual_uid;
    int actual_ruid;
    int actual_gid;
    int passed;

    if (nonroot && setuid(1000) < 0)
      exit(2);

    ret = setuid(value);
    actual_uid = getuid();
    actual_ruid = getruid();
    actual_gid = getgid();

    passed = ret == expected_ret && actual_uid == expected_uid &&
             actual_ruid == expected_ruid && actual_gid == expected_gid;

    printf("SETUID case=%s value=%d "
           "Expected(ret=%d uid=%d ruid=%d gid=%d) "
           "Actual(ret=%d uid=%d ruid=%d gid=%d) %s\n",
           name, value, expected_ret, expected_uid, expected_ruid, expected_gid,
           ret, actual_uid, actual_ruid, actual_gid, passed ? "PASS" : "FAIL");

    exit(passed ? 0 : 1);
  }

  if (wait(&status) != pid)
    status = -1;

  count_result(status == 0);

  if (status == 2 || status == -1)
    printf("SETUID case=%s setup/wait error FAIL\n", name);
}

// Run each setgid test in a separate child process.
static void
run_setgid_case(char *name, int value, int expected_ret, int expected_uid,
                int expected_ruid, int expected_gid, int nonroot)
{
  int pid;
  int status = -1;

  pid = fork();

  if (pid < 0) {
    printf("SETGID case=%s ERROR=fork FAIL\n", name);
    count_result(0);
    return;
  }

  if (pid == 0) {
    int ret;
    int actual_uid;
    int actual_ruid;
    int actual_gid;
    int passed;

    if (nonroot && setuid(1000) < 0)
      exit(2);

    ret = setgid(value);
    actual_uid = getuid();
    actual_ruid = getruid();
    actual_gid = getgid();

    passed = ret == expected_ret && actual_uid == expected_uid &&
             actual_ruid == expected_ruid && actual_gid == expected_gid;

    printf("SETGID case=%s value=%d "
           "Expected(ret=%d uid=%d ruid=%d gid=%d) "
           "Actual(ret=%d uid=%d ruid=%d gid=%d) %s\n",
           name, value, expected_ret, expected_uid, expected_ruid, expected_gid,
           ret, actual_uid, actual_ruid, actual_gid, passed ? "PASS" : "FAIL");

    exit(passed ? 0 : 1);
  }

  if (wait(&status) != pid)
    status = -1;

  count_result(status == 0);

  if (status == 2 || status == -1)
    printf("SETGID case=%s setup/wait error FAIL\n", name);
}

// Check UID/GID lookup separately from numeric identity syscalls.
static void
run_passwd_lookup(char *kind, int value, int expected_found)
{
  struct passwd *pw = 0;
  int actual_found;
  int passed;

  if (strcmp(kind, "UID") == 0)
    pw = getpwuid(value);
  else
    pw = getpwgid(value);

  actual_found = pw != 0;

  if (expected_found && pw != 0) {
    if (strcmp(kind, "UID") == 0)
      passed = pw->pw_uid == value;
    else
      passed = pw->pw_gid == value;
  } else {
    passed = actual_found == expected_found;
  }

  printf("PASSWD lookup=%s value=%d Expected=%s Actual=%s %s\n", kind, value,
         expected_found ? "FOUND" : "NOT_FOUND",
         actual_found ? "FOUND" : "NOT_FOUND", passed ? "PASS" : "FAIL");

  count_result(passed);
}

// Prepare a root-owned file with the Setuid bit enabled.
static int
reset_owner_fixture(void)
{
  int fd;
  struct stat st;

  if (stat(OWNER_PATH, &st) < 0) {
    fd = open(OWNER_PATH, O_CREATE | O_WRONLY);
    if (fd < 0)
      return -1;
    close(fd);
  }

  if (chown(OWNER_PATH, 0, 0) < 0)
    return -1;

  if (chmod(OWNER_PATH, 04755) < 0)
    return -1;

  return 0;
}

// Test chown and verify the inode metadata using stat().
static void
run_chown_case(char *name, int uid, int gid, int expected_ret, int expected_uid,
               int expected_gid, uint expected_mode)
{
  int ret;
  int actual_uid = -1;
  int actual_gid = -1;
  uint actual_mode = 0;
  int stat_ok;
  int passed;
  struct stat st;

  if (reset_owner_fixture() < 0) {
    printf("CHOWN case=%s fixture setup error FAIL\n", name);
    count_result(0);
    return;
  }

  ret = chown(OWNER_PATH, uid, gid);
  stat_ok = stat(OWNER_PATH, &st) == 0;

  if (stat_ok) {
    actual_uid = st.uid;
    actual_gid = st.gid;
    actual_mode = st.mode & 07777;
  }

  passed = ret == expected_ret && stat_ok && actual_uid == expected_uid &&
           actual_gid == expected_gid && actual_mode == expected_mode;

  printf("CHOWN case=%s requested=%d:%d "
         "Expected(ret=%d owner=%d:%d mode=%s) "
         "Actual(ret=%d owner=%d:%d mode=%s) %s\n",
         name, uid, gid, expected_ret, expected_uid, expected_gid,
         mode_name(expected_mode), ret, actual_uid, actual_gid,
         stat_ok ? mode_name(actual_mode) : "STAT_ERROR",
         passed ? "PASS" : "FAIL");

  count_result(passed);
}

// A non-root process must not be able to change file ownership.
static void
run_nonroot_chown_case(void)
{
  int pid;
  int status = -1;
  int actual_uid = -1;
  int actual_gid = -1;
  uint actual_mode = 0;
  int stat_ok;
  int passed;
  struct stat st;

  if (reset_owner_fixture() < 0) {
    printf("CHOWN case=nonroot fixture setup error FAIL\n");
    count_result(0);
    return;
  }

  pid = fork();

  if (pid < 0) {
    printf("CHOWN case=nonroot fork error FAIL\n");
    count_result(0);
    return;
  }

  if (pid == 0) {
    int ret;

    if (setuid(1000) < 0)
      exit(2);

    ret = chown(OWNER_PATH, 1000, 100);

    // Exit 0 only when chown was denied as expected.
    exit(ret == -1 && getuid() == 1000 ? 0 : 1);
  }

  if (wait(&status) != pid)
    status = -1;

  stat_ok = stat(OWNER_PATH, &st) == 0;

  if (stat_ok) {
    actual_uid = st.uid;
    actual_gid = st.gid;
    actual_mode = st.mode & 07777;
  }

  passed = status == 0 && stat_ok && actual_uid == 0 && actual_gid == 0 &&
           actual_mode == 04755;

  printf("CHOWN case=nonroot Expected(ret=-1 owner=0:0 mode=4755) "
         "Actual(ret=%s owner=%d:%d mode=%s) %s\n",
         status == 0 ? "-1" : "UNEXPECTED", actual_uid, actual_gid,
         stat_ok ? mode_name(actual_mode) : "STAT_ERROR",
         passed ? "PASS" : "FAIL");

  count_result(passed);
}

static void
test_setuid_boundaries(void)
{
  printf("\n=== SETUID BOUNDARIES ===\n");

  run_setuid_case("root_zero", 0, 0, 0, 0, 0, 0);
  run_setuid_case("negative", -1, -1, 0, 0, 0, 0);
  run_setuid_case("int_max", INT_MAX_VALUE, 0, INT_MAX_VALUE, INT_MAX_VALUE, 0,
                  0);
  run_setuid_case("unknown_uid", 9999, 0, 9999, 9999, 0, 0);

  // A non-root process cannot switch its UID back to root.
  run_setuid_case("nonroot_denied", 0, -1, 1000, 1000, 0, 1);
}

static void
test_setgid_boundaries(void)
{
  printf("\n=== SETGID BOUNDARIES ===\n");

  run_setgid_case("root_zero", 0, 0, 0, 0, 0, 0);
  run_setgid_case("negative", -1, -1, 0, 0, 0, 0);
  run_setgid_case("int_max", INT_MAX_VALUE, 0, 0, 0, INT_MAX_VALUE, 0);
  run_setgid_case("unknown_gid", 9999, 0, 0, 0, 9999, 0);

  // A non-root process cannot change its GID.
  run_setgid_case("nonroot_denied", 100, -1, 1000, 1000, 0, 1);
}

static void
test_passwd_boundaries(void)
{
  printf("\n=== PASSWD LOOKUP BOUNDARIES ===\n");

  run_passwd_lookup("UID", 1000, 1);
  run_passwd_lookup("GID", 100, 1);
  run_passwd_lookup("UID", 9999, 0);
  run_passwd_lookup("GID", 9999, 0);
  run_passwd_lookup("UID", INT_MAX_VALUE, 0);
  run_passwd_lookup("UID", -1, 0);
}

static void
test_chown_boundaries(void)
{
  printf("\n=== CHOWN BOUNDARIES ===\n");

  run_chown_case("root_zero", 0, 0, 0, 0, 0, 0755);

  run_chown_case("negative_uid", -1, 100, -1, 0, 0, 04755);

  run_chown_case("negative_gid", 1000, -1, -1, 0, 0, 04755);

  run_chown_case("int_max", INT_MAX_VALUE, INT_MAX_VALUE, 0, INT_MAX_VALUE,
                 INT_MAX_VALUE, 0755);

  run_chown_case("unknown_ids", 9999, 9999, 0, 9999, 9999, 0755);

  run_nonroot_chown_case();
}

int
main(void)
{
  printf("=== UGP-44 PART 1: UID/GID/CHOWN ===\n");

  if (getuid() != 0 || getgid() != 0) {
    printf("ERROR: run edgecasetest as root\n");
    exit(1);
  }

  test_setuid_boundaries();
  test_setgid_boundaries();
  test_passwd_boundaries();
  test_chown_boundaries();

  printf("\n=== UGP-44 PART 1 SUMMARY ===\n");
  printf("Total: %d\n", total);
  printf("Passed: %d\n", total - failures);
  printf("Failed: %d\n", failures);

  if (failures == 0) {
    printf("UGP-44 PART1: ALL PASSED\n");
    exit(0);
  }

  printf("UGP-44 PART1: FAILED\n");
  exit(1);
}
