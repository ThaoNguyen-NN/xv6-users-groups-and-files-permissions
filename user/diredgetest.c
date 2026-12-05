#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define DIR_PATH    "/edge-dir"
#define SOURCE_PATH "/edge-source"
#define CREATE_PATH "/edge-dir/newfile"
#define DELETE_PATH "/edge-dir/victim"
#define LINK_PATH   "/edge-dir/linked"

#define MODE_COUNT 4
#define OP_COUNT   3

#define CREATE_TEST 0
#define DELETE_TEST 1
#define LINK_TEST   2

struct dir_fixture {
  char *name;
  int mode;
};

static struct dir_fixture modes[MODE_COUNT] = {
  {"0500", 0500}, {"0300", 0300}, {"0200", 0200}, {"0700", 0700}};

static char *operations[OP_COUNT] = {"CREATE", "DELETE", "LINK"};

static int expected[MODE_COUNT][OP_COUNT] = {
  {0, 0, 0}, // 0500
  {1, 1, 1}, // 0300
  {0, 0, 0}, // 0200
  {1, 1, 1}  // 0700
};

static int total;
static int failures;

static void
record_result(int passed)
{
  total++;
  if (!passed)
    failures++;
}

static int
exists(char *path, struct stat *st)
{
  return stat(path, st) == 0;
}

// Root prepares the source file used in hard-link tests.
static int
prepare_source(void)
{
  int fd;

  unlink(SOURCE_PATH);

  fd = open(SOURCE_PATH, O_CREATE | O_WRONLY);
  if (fd < 0)
    return -1;

  close(fd);
  return 0;
}

// Remove a previous directory fixture.
// This function is always called by root.
static void
cleanup_directory(void)
{
  chmod(DIR_PATH, 0700);

  unlink(CREATE_PATH);
  unlink(DELETE_PATH);
  unlink(LINK_PATH);

  unlink(DIR_PATH);
}

// Prepare one directory test.
// The directory belongs to Alice (1000:100).
static int
prepare_directory(int mode, int operation)
{
  int fd;

  cleanup_directory();

  if (mkdir(DIR_PATH) < 0)
    return -1;

  if (chmod(DIR_PATH, 0700) < 0)
    return -1;

  // DELETE requires an existing file.
  if (operation == DELETE_TEST) {
    fd = open(DELETE_PATH, O_CREATE | O_WRONLY);
    if (fd < 0)
      return -1;
    close(fd);
  }

  if (chown(DIR_PATH, 1000, 100) < 0)
    return -1;

  if (chmod(DIR_PATH, mode) < 0)
    return -1;

  return 0;
}

// Execute a directory operation as Alice.
// 0 = operation succeeded, 1 = operation denied,
// 2 = process setup failed.
static int
run_as_alice(int operation)
{
  int pid;
  int status = -1;

  pid = fork();

  if (pid < 0)
    return -1;

  if (pid == 0) {
    int fd;
    int ret;

    if (setgid(100) < 0 || setuid(1000) < 0)
      exit(2);

    if (getuid() != 1000 || getgid() != 100)
      exit(2);

    if (operation == CREATE_TEST) {
      fd = open(CREATE_PATH, O_CREATE | O_WRONLY);

      if (fd < 0)
        exit(1);

      close(fd);
      exit(0);
    }

    if (operation == DELETE_TEST) {
      ret = unlink(DELETE_PATH);
      exit(ret == 0 ? 0 : 1);
    }

    if (operation == LINK_TEST) {
      ret = link(SOURCE_PATH, LINK_PATH);
      exit(ret == 0 ? 0 : 1);
    }

    exit(2);
  }

  if (wait(&status) != pid)
    return -1;

  if (status == 2)
    return -1;

  return status == 0 ? 1 : 0;
}

// Run one CREATE, DELETE or LINK test.
static void
run_directory_case(int mi, int operation)
{
  int want;
  int actual;
  int metadata_ok = 1;
  int passed;
  int source_nlink = -1;
  int final_nlink = -1;
  struct stat st;

  want = expected[mi][operation];

  if (prepare_directory(modes[mi].mode, operation) < 0) {
    printf("DIR mode=%s op=%s setup=ERROR FAIL\n", modes[mi].name,
           operations[operation]);
    cleanup_directory();
    record_result(0);
    return;
  }

  if (operation == LINK_TEST) {
    if (stat(SOURCE_PATH, &st) < 0) {
      cleanup_directory();
      record_result(0);
      printf("DIR mode=%s op=LINK source=ERROR FAIL\n", modes[mi].name);
      return;
    }

    source_nlink = st.nlink;
  }

  actual = run_as_alice(operation);

  // Verify filesystem state after the operation.
  if (operation == CREATE_TEST) {
    metadata_ok = exists(CREATE_PATH, &st) == want;
  } else if (operation == DELETE_TEST) {
    metadata_ok = exists(DELETE_PATH, &st) == !want;
  } else {
    int link_exists = exists(LINK_PATH, &st);

    if (stat(SOURCE_PATH, &st) < 0) {
      metadata_ok = 0;
    } else {
      final_nlink = st.nlink;

      metadata_ok = link_exists == want && final_nlink == source_nlink + want;
    }
  }

  passed = actual == want && metadata_ok;

  printf("DIR mode=%s op=%s "
         "Expected=%s Actual=%s Metadata=%s %s\n",
         modes[mi].name, operations[operation], want ? "ALLOW" : "DENY",
         actual < 0 ? "ERROR" : (actual ? "ALLOW" : "DENY"),
         metadata_ok ? "OK" : "BAD", passed ? "PASS" : "FAIL");

  if (operation == LINK_TEST) {
    printf("LINK mode=%s nlink_before=%d nlink_after=%d\n", modes[mi].name,
           source_nlink, final_nlink);
  }

  record_result(passed);
  cleanup_directory();
}

int
main(void)
{
  int mi;
  int op;

  printf("=== UGP-44 DIRECTORY PERMISSION TESTS ===\n");

  if (getuid() != 0 || getgid() != 0) {
    printf("ERROR: run diredgetest as root\n");
    exit(1);
  }

  if (prepare_source() < 0) {
    printf("ERROR: cannot prepare source file\n");
    exit(1);
  }

  for (mi = 0; mi < MODE_COUNT; mi++) {
    for (op = 0; op < OP_COUNT; op++) {
      run_directory_case(mi, op);
    }
  }

  unlink(SOURCE_PATH);

  printf("\n=== UGP-44 DIRECTORY SUMMARY ===\n");
  printf("Total: %d\n", total);
  printf("Passed: %d\n", total - failures);
  printf("Failed: %d\n", failures);

  if (failures == 0) {
    printf("UGP-44 DIR: ALL PASSED\n");
    exit(0);
  }

  printf("UGP-44 DIR: FAILED\n");
  exit(1);
}
