#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define FILE_PATH "/ugp44_chmod_file"
#define DIR_PATH  "/ugp44_chmod_dir"

struct mode_case {
  char *name;
  int input;
  uint expected;
};

struct chmod_object {
  char *name;
  char *path;
  short type;
  uint baseline;
};

static struct mode_case cases[] = {{"normal_0755", 0755, 0755},
                                   {"setuid_04755", 04755, 04755},
                                   {"setgid_02755", 02755, 0755},
                                   {"sticky_01755", 01755, 0755},
                                   {"all_bits_07777", 07777, 04777},
                                   {"outside_only_010000", 010000, 0000},
                                   {"outside_plus_rwx_010755", 010755, 0755},
                                   {"outside_plus_all_017777", 017777, 04777},
                                   {"raw_negative_minus1", -1, 04777},
                                   {"int_max_2147483647", 2147483647, 04777}};

static struct chmod_object objects[] = {{"FILE", FILE_PATH, T_FILE, 0644},
                                        {"DIR", DIR_PATH, T_DIR, 0755}};

static int total;
static int failures;

// Convert a mode to a four-digit octal string.
// This avoids depending on whether printf supports %o.
static void
format_mode(uint mode, char *out)
{
  char reversed[16];
  int count = 0;
  int i;

  do {
    reversed[count++] = '0' + (mode & 7);
    mode >>= 3;
  } while (mode != 0 && count < 15);

  while (count < 4)
    reversed[count++] = '0';

  for (i = 0; i < count; i++)
    out[i] = reversed[count - 1 - i];

  out[count] = '\0';
}

static void
record_result(int passed)
{
  total++;

  if (!passed)
    failures++;
}

// Run chmod and verify the complete inode mode using stat().
static void
run_mode_case(struct chmod_object *object, struct mode_case *test)
{
  int ret;
  int stat_ok;
  int metadata_ok;
  int passed;
  int actual_uid = -1;
  int actual_gid = -1;
  uint actual_mode = 0;
  struct stat st;
  char expected_text[16];
  char actual_text[16];

  // Restore a known mode before each test.
  if (chmod(object->path, object->baseline) < 0) {
    printf("CHMOD object=%s case=%s setup=ERROR FAIL\n", object->name,
           test->name);
    record_result(0);
    return;
  }

  ret = chmod(object->path, test->input);
  stat_ok = stat(object->path, &st) == 0;

  if (stat_ok) {
    actual_mode = st.mode;
    actual_uid = st.uid;
    actual_gid = st.gid;
  }

  metadata_ok =
    stat_ok && st.type == object->type && actual_uid == 0 && actual_gid == 0;

  passed = ret == 0 && stat_ok && actual_mode == test->expected && metadata_ok;

  format_mode(test->expected, expected_text);

  if (stat_ok)
    format_mode(actual_mode, actual_text);
  else
    strcpy(actual_text, "STAT_ERROR");

  printf("CHMOD object=%s case=%s input=%d "
         "Expected(ret=0 mode=%s uid=0 gid=0) "
         "Actual(ret=%d mode=%s uid=%d gid=%d) %s\n",
         object->name, test->name, test->input, expected_text, ret, actual_text,
         actual_uid, actual_gid, passed ? "PASS" : "FAIL");

  record_result(passed);
}

// A non-owner must not change the mode, even with an unusual input.
static void
run_nonowner_case(void)
{
  int pid;
  int status = -1;
  int stat_ok;
  int passed;
  struct stat st;
  uint actual_mode = 0;

  if (chmod(FILE_PATH, 0644) < 0) {
    printf("CHMOD case=nonowner setup=ERROR FAIL\n");
    record_result(0);
    return;
  }

  pid = fork();

  if (pid < 0) {
    printf("CHMOD case=nonowner fork=ERROR FAIL\n");
    record_result(0);
    return;
  }

  if (pid == 0) {
    int ret;

    if (setgid(100) < 0 || setuid(1000) < 0)
      exit(2);

    ret = chmod(FILE_PATH, 010755);

    // Success means the unauthorized chmod was denied.
    exit(ret == -1 ? 0 : 1);
  }

  if (wait(&status) != pid)
    status = -1;

  stat_ok = stat(FILE_PATH, &st) == 0;

  if (stat_ok)
    actual_mode = st.mode;

  passed =
    status == 0 && stat_ok && st.uid == 0 && st.gid == 0 && actual_mode == 0644;

  printf("CHMOD case=nonowner_high_mode "
         "Expected(ret=-1 mode=0644) "
         "Actual(child_status=%d mode=%d) %s\n",
         status, actual_mode, passed ? "PASS" : "FAIL");

  record_result(passed);
}

static int
prepare_fixtures(void)
{
  int fd;

  fd = open(FILE_PATH, O_CREATE | O_WRONLY);
  if (fd < 0)
    return -1;

  close(fd);

  if (mkdir(DIR_PATH) < 0)
    return -1;

  return 0;
}

static void
cleanup_fixtures(void)
{
  chmod(FILE_PATH, 0644);
  unlink(FILE_PATH);

  chmod(DIR_PATH, 0700);
  unlink(DIR_PATH);
}

int
main(void)
{
  int i;
  int j;
  int case_count = sizeof(cases) / sizeof(cases[0]);
  int object_count = sizeof(objects) / sizeof(objects[0]);

  printf("=== UGP-44 CHMOD BOUNDARY TESTS ===\n");

  if (getuid() != 0 || getgid() != 0) {
    printf("ERROR: run chmodedgetest as root\n");
    exit(1);
  }

  if (prepare_fixtures() < 0) {
    printf("ERROR: cannot prepare chmod fixtures\n");
    exit(1);
  }

  for (i = 0; i < object_count; i++) {
    printf("\n=== CHMOD OBJECT: %s ===\n", objects[i].name);

    for (j = 0; j < case_count; j++)
      run_mode_case(&objects[i], &cases[j]);
  }

  printf("\n=== CHMOD PERMISSION TEST ===\n");
  run_nonowner_case();

  printf("\n=== UGP-44 CHMOD SUMMARY ===\n");
  printf("Total: %d\n", total);
  printf("Passed: %d\n", total - failures);
  printf("Failed: %d\n", failures);

  cleanup_fixtures();

  if (failures == 0) {
    printf("UGP-44 CHMOD: ALL PASSED\n");
    exit(0);
  }

  printf("UGP-44 CHMOD: FAILED\n");
  exit(1);
}
