#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define PATH_BUFFER   160
#define MAXPATH_VALUE 128

#define DOT_PARENT "/edge-dot"
#define DOT_CHILD  "/edge-dot/child"

#define CWD_PATH   "/edge-cwd"
#define CWD_VICTIM "/edge-cwd/victim"
#define CWD_NEW    "/edge-cwd/newfile"

#define LONG_ROOT "/edge-longx"

enum {
  DOT_STAT_CURRENT,
  DOT_STAT_PARENT,
  DOT_COMBINED_PATH,
  DOT_CHDIR_CURRENT,
  DOT_CHDIR_PARENT,
  DOT_ROOT_CLAMP
};

enum { CWD_CREATE, CWD_STAT, CWD_DOT, CWD_PARENT, CWD_ABSOLUTE_ROOT };

static int total;
static int failures;

static void
report_result(char *group, char *name, int expected, int actual)
{
  int passed = actual == expected;

  printf("%s case=%s Expected=%s Actual=%s %s\n", group, name,
         expected ? "ALLOW" : "DENY",
         actual < 0 ? "ERROR" : (actual ? "ALLOW" : "DENY"),
         passed ? "PASS" : "FAIL");

  total++;
  if (!passed)
    failures++;
}

static int
wait_actual(int pid)
{
  int status = -1;

  if (wait(&status) != pid)
    return -1;

  if (status == 2)
    return -1;

  return status == 0 ? 1 : 0;
}

static int
child_as_alice(void)
{
  if (setgid(100) < 0 || setuid(1000) < 0)
    return -1;

  if (getuid() != 1000 || getgid() != 100)
    return -1;

  return 0;
}

// Build a directory tree whose complete path is exactly 127 bytes.
// MAXPATH is 128, so the terminating NUL occupies byte 128.
static int
build_long_path(char *valid_path, char *overlong_path)
{
  int len;

  strcpy(valid_path, LONG_ROOT);

  if (mkdir(valid_path) < 0)
    return -1;

  while ((int)strlen(valid_path) + 2 < MAXPATH_VALUE) {
    len = strlen(valid_path);

    valid_path[len] = '/';
    valid_path[len + 1] = 'a';
    valid_path[len + 2] = '\0';

    if (mkdir(valid_path) < 0)
      return -1;
  }

  if (strlen(valid_path) != MAXPATH_VALUE - 1)
    return -1;

  strcpy(overlong_path, valid_path);

  len = strlen(overlong_path);
  overlong_path[len] = '/';
  overlong_path[len + 1] = '\0';

  return strlen(overlong_path) == MAXPATH_VALUE ? 0 : -1;
}

// Test whether Alice can resolve a path.
static void
run_long_path_case(char *name, char *path, int expected)
{
  int pid;
  int actual;
  struct stat st;

  pid = fork();

  if (pid < 0) {
    report_result("PATH", name, expected, -1);
    return;
  }

  if (pid == 0) {
    if (child_as_alice() < 0)
      exit(2);

    actual = stat(path, &st) == 0;
    exit(actual ? 0 : 1);
  }

  actual = wait_actual(pid);
  report_result("PATH", name, expected, actual);
}

static int
prepare_dot_tree(uint *root_ino, uint *parent_ino, uint *child_ino)
{
  struct stat st;

  if (mkdir(DOT_PARENT) < 0)
    return -1;

  if (mkdir(DOT_CHILD) < 0)
    return -1;

  if (chown(DOT_PARENT, 1000, 100) < 0 || chown(DOT_CHILD, 1000, 100) < 0)
    return -1;

  if (chmod(DOT_PARENT, 0700) < 0 || chmod(DOT_CHILD, 0700) < 0)
    return -1;

  if (stat("/", &st) < 0)
    return -1;
  *root_ino = st.ino;

  if (stat(DOT_PARENT, &st) < 0)
    return -1;
  *parent_ino = st.ino;

  if (stat(DOT_CHILD, &st) < 0)
    return -1;
  *child_ino = st.ino;

  return 0;
}

// Execute one test involving "." or "..".
static void
run_dot_case(char *name, int operation, uint root_ino, uint parent_ino,
             uint child_ino)
{
  int pid;
  int actual;
  struct stat st;

  pid = fork();

  if (pid < 0) {
    report_result("PATH", name, 1, -1);
    return;
  }

  if (pid == 0) {
    if (child_as_alice() < 0)
      exit(2);

    if (chdir(DOT_CHILD) < 0)
      exit(2);

    switch (operation) {
    case DOT_STAT_CURRENT:
      actual = stat(".", &st) == 0 && st.ino == child_ino;
      break;

    case DOT_STAT_PARENT:
      actual = stat("..", &st) == 0 && st.ino == parent_ino;
      break;

    case DOT_COMBINED_PATH:
      actual = stat("/edge-dot/./child/..", &st) == 0 && st.ino == parent_ino;
      break;

    case DOT_CHDIR_CURRENT:
      actual = chdir(".") == 0;
      break;

    case DOT_CHDIR_PARENT:
      actual = chdir("..") == 0 && stat(".", &st) == 0 && st.ino == parent_ino;
      break;

    case DOT_ROOT_CLAMP:
      actual = chdir("/") == 0 && chdir("../../../..") == 0 &&
               stat(".", &st) == 0 && st.ino == root_ino;
      break;

    default:
      exit(2);
    }

    exit(actual ? 0 : 1);
  }

  actual = wait_actual(pid);
  report_result("PATH", name, 1, actual);
}

// Remove the previous CWD fixture.
static void
cleanup_cwd(void)
{
  chmod(CWD_PATH, 0700);
  unlink(CWD_NEW);
  unlink(CWD_VICTIM);
  unlink(CWD_PATH);
}

// Create a directory owned by Alice.
// The child will change its own CWD permissions.
static int
prepare_cwd(int need_victim)
{
  int fd;

  cleanup_cwd();

  if (mkdir(CWD_PATH) < 0)
    return -1;

  if (chmod(CWD_PATH, 0700) < 0)
    return -1;

  if (need_victim) {
    fd = open(CWD_VICTIM, O_CREATE | O_WRONLY);
    if (fd < 0)
      return -1;
    close(fd);
  }

  if (chown(CWD_PATH, 1000, 100) < 0)
    return -1;

  if (chmod(CWD_PATH, 0700) < 0)
    return -1;

  return 0;
}

// Test operations after the current directory loses permissions.
static void
run_cwd_case(char *name, char *mode_name, int mode, int operation, int expected)
{
  int pid;
  int actual;
  int metadata_ok = 1;
  int passed;
  int fd;
  struct stat st;

  if (prepare_cwd(operation == CWD_STAT) < 0) {
    printf("CWD mode=%s case=%s setup=ERROR FAIL\n", mode_name, name);
    total++;
    failures++;
    cleanup_cwd();
    return;
  }

  pid = fork();

  if (pid < 0) {
    printf("CWD mode=%s case=%s fork=ERROR FAIL\n", mode_name, name);
    total++;
    failures++;
    cleanup_cwd();
    return;
  }

  if (pid == 0) {
    if (child_as_alice() < 0)
      exit(2);

    if (chdir(CWD_PATH) < 0)
      exit(2);

    // Alice revokes permissions while remaining in this directory.
    if (chmod(".", mode) < 0)
      exit(2);

    switch (operation) {
    case CWD_CREATE:
      fd = open("newfile", O_CREATE | O_WRONLY);
      if (fd >= 0)
        close(fd);
      actual = fd >= 0;
      break;

    case CWD_STAT:
      actual = stat("victim", &st) == 0;
      break;

    case CWD_DOT:
      actual = chdir(".") == 0;
      break;

    case CWD_PARENT:
      actual = chdir("..") == 0;
      break;

    case CWD_ABSOLUTE_ROOT:
      actual = chdir("/") == 0;
      break;

    default:
      exit(2);
    }

    exit(actual ? 0 : 1);
  }

  actual = wait_actual(pid);

  // Verify that a denied CREATE did not leave a file behind.
  if (operation == CWD_CREATE) {
    int exists = stat(CWD_NEW, &st) == 0;

    if (actual >= 0)
      metadata_ok = exists == actual;
    else
      metadata_ok = 0;
  }

  passed = actual == expected && metadata_ok;

  printf("CWD mode=%s case=%s Expected=%s Actual=%s Metadata=%s %s\n",
         mode_name, name, expected ? "ALLOW" : "DENY",
         actual < 0 ? "ERROR" : (actual ? "ALLOW" : "DENY"),
         metadata_ok ? "OK" : "BAD", passed ? "PASS" : "FAIL");

  total++;
  if (!passed)
    failures++;

  cleanup_cwd();
}

int
main(void)
{
  char valid_path[PATH_BUFFER];
  char overlong_path[PATH_BUFFER];
  uint root_ino;
  uint parent_ino;
  uint child_ino;

  printf("=== UGP-44 PATH AND CWD EDGE TESTS ===\n");

  if (getuid() != 0 || getgid() != 0) {
    printf("ERROR: run pathedgetest as root\n");
    exit(1);
  }

  // Group 1: MAXPATH boundary.
  printf("\n=== MAXPATH TESTS ===\n");

  if (build_long_path(valid_path, overlong_path) < 0) {
    printf("ERROR: cannot build long path fixture\n");
    exit(1);
  }

  printf("Valid path length: %d\n", (int)strlen(valid_path));
  printf("Overlong path length: %d\n", (int)strlen(overlong_path));

  run_long_path_case("MAXPATH_VALID_127", valid_path, 1);

  run_long_path_case("MAXPATH_OVER_128", overlong_path, 0);

  // Group 2: "." and "..".
  printf("\n=== DOT AND DOTDOT TESTS ===\n");

  if (prepare_dot_tree(&root_ino, &parent_ino, &child_ino) < 0) {
    printf("ERROR: cannot prepare dot/dotdot fixtures\n");
    exit(1);
  }

  run_dot_case("STAT_DOT", DOT_STAT_CURRENT, root_ino, parent_ino, child_ino);

  run_dot_case("STAT_DOTDOT", DOT_STAT_PARENT, root_ino, parent_ino, child_ino);

  run_dot_case("COMBINED_DOT_PATH", DOT_COMBINED_PATH, root_ino, parent_ino,
               child_ino);

  run_dot_case("CHDIR_DOT", DOT_CHDIR_CURRENT, root_ino, parent_ino, child_ino);

  run_dot_case("CHDIR_DOTDOT", DOT_CHDIR_PARENT, root_ino, parent_ino,
               child_ino);

  run_dot_case("ROOT_DOTDOT_CLAMP", DOT_ROOT_CLAMP, root_ino, parent_ino,
               child_ino);

  // Group 3: current working directory after permission revocation.
  printf("\n=== CWD PERMISSION REVOCATION TESTS ===\n");

  // 0500: execute remains, write is revoked.
  run_cwd_case("CREATE_WITHOUT_W", "0500", 0500, CWD_CREATE, 0);

  run_cwd_case("CHDIR_DOT_WITHOUT_W", "0500", 0500, CWD_DOT, 1);

  run_cwd_case("CHDIR_PARENT_WITHOUT_W", "0500", 0500, CWD_PARENT, 1);

  // 0200: write remains, execute is revoked.
  run_cwd_case("STAT_WITHOUT_X", "0200", 0200, CWD_STAT, 0);

  run_cwd_case("CHDIR_DOT_WITHOUT_X", "0200", 0200, CWD_DOT, 0);

  run_cwd_case("CHDIR_PARENT_WITHOUT_X", "0200", 0200, CWD_PARENT, 0);

  run_cwd_case("ABSOLUTE_ROOT_WITHOUT_X", "0200", 0200, CWD_ABSOLUTE_ROOT, 1);

  printf("\n=== UGP-44 PATH/CWD SUMMARY ===\n");
  printf("Total: %d\n", total);
  printf("Passed: %d\n", total - failures);
  printf("Failed: %d\n", failures);

  if (failures == 0) {
    printf("UGP-44 PATH: ALL PASSED\n");
    exit(0);
  }

  printf("UGP-44 PATH: FAILED\n");
  exit(1);
}
