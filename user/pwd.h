
#ifndef USER_PWD_H
#define USER_PWD_H

#define PWD_NAME_MAX 32
#define PWD_PASS_MAX 256

#define PWD_SALT_SIZE      16
#define PWD_HASH_SIZE      32
#define PWD_SALT_HEX_LEN   32
#define PWD_HASH_HEX_LEN   64
#define PWD_HASH_FIELD_LEN 97
// Thong tin cua mot tai khoan
struct passwd {
  char pw_name[PWD_NAME_MAX];
  char pw_passwd[PWD_PASS_MAX];
  int pw_uid;
  int pw_gid;
};

// Tim user theo ten
struct passwd *getpwnam(const char *name);

// Tim user theo UID
struct passwd *getpwuid(int uid);

// Tim user dau tien co GID phu hop
struct passwd *getpwgid(int gid);

// Tra ve 0 neu mat khau dung, -1 neu sai
int pwd_authenticate(const struct passwd *user, const char *password);

// Doi GID truoc, sau do doi UID
int pwd_set_identity(const struct passwd *user);

// Doc mot dong du lieu dau vao hoan chinh.
int pwd_read_line(char *buf, int max);

// Xoa du lieu nhay cam khoi bo nho.
void pwd_clear_sensitive(void *buf, unsigned int len);
#endif
