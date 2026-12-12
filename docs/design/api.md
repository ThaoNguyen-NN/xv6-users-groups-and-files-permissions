## Process identity (UGP-17)

Mỗi process có ba trường định danh trong `struct proc`
(`kernel/proc.h`):

| Trường | Ý nghĩa |
|---|---|
| `uid` | Effective UID, dùng để kiểm tra quyền |
| `gid` | Primary GID của process |
| `ruid` | Real UID, UID thực của người gọi |

Quy tắc khởi tạo và kế thừa:

- `allocproc()`: khởi tạo `uid = 0`, `gid = 0`, `ruid = 0`.
- `kfork()`: tiến trình con kế thừa cả ba trường.
- `exec()` thông thường giữ nguyên các trường định danh.
- Khi thực thi file có bit setuid `04000`, `kexec()`
  cập nhật `uid` thành UID chủ file sau khi nạp ELF thành công.
  `ruid` và `gid` không thay đổi.

### System calls

| Syscall | Số | Chức năng | Điều kiện lỗi |
|---|---:|---|---|
| `getuid()` | 23 | Lấy UID hiện tại | Không |
| `getgid()` | 24 | Lấy GID hiện tại | Không |
| `setuid(uid)` | 25 | Thay UID và RUID | Không phải root hoặc UID âm |
| `setgid(gid)` | 26 | Thay GID | Không phải root hoặc GID âm |
| `chmod(path, mode)` | 27 | Thay quyền file | Không tìm thấy file hoặc không đủ quyền |
| `chown(path, uid, gid)` | 28 | Thay chủ sở hữu và nhóm | UID/GID âm, không tìm thấy file hoặc không phải root |
| `getruid()` | 29 | Lấy Real UID | Không |

Quy tắc:

- Chỉ process có `uid = 0` được gọi `setuid()` và `setgid()`.
- `setuid()` khi thành công cập nhật cả `uid` và `ruid`.
- `setgid()` chỉ cập nhật `gid`.
- `chmod()` cho phép root hoặc chủ file thay đổi mode,
  sử dụng mask `mode & 04777`.
- `chown()` chỉ cho root; khi đổi chủ sở hữu, kernel xóa
  bit setuid `04000`.
- Khi hạ quyền, phải gọi `setgid()` trước `setuid()`,
  vì sau khi `uid` chuyển thành user thường thì
  `setgid()` sẽ bị từ chối.

Các chương trình `whoami`, `id` và `uidtest` được sử dụng
để kiểm tra thông tin định danh và các quy tắc trên.

## File metadata (UGP-12)

### 1. Cấu trúc dữ liệu

Các trường metadata được bổ sung vào:

- `struct dinode` trong `kernel/fs.h`: lưu metadata trên đĩa.
- `struct inode` trong `kernel/file.h`: lưu metadata trong bộ nhớ.
- `struct stat` trong `kernel/stat.h`: cung cấp metadata cho chương trình người dùng.

`struct dinode` có kích thước 128 byte. Các trường `mode`, `uid`, `gid` được lưu cùng inode; vùng `reserved[13]` được giữ lại để bảo đảm kích thước đã thống nhất.

### 2. Ý nghĩa các trường

| Trường | Ý nghĩa |
|---|---|
| `mode` | 9 bit quyền Read/Write/Execute và bit setuid `04000`; biểu diễn bằng bát phân |
| `uid` | ID người sở hữu file |
| `gid` | ID nhóm sở hữu file |

Bit setuid được sử dụng khi thực thi chương trình.
`chmod()` giữ lại 9 bit quyền và bit setuid bằng mask
`mode & 04777`. Bit setgid `02000` và sticky `01000`
chưa được hỗ trợ.

### 3. API truy vấn metadata

| API | Chức năng |
|---|---|
| `int stat(const char *path, struct stat *st)` | Lấy metadata theo đường dẫn |
| `int fstat(int fd, struct stat *st)` | Lấy metadata từ file descriptor |

`struct stat` trả về các trường `mode`, `uid`, `gid` cùng thông tin inode hiện có.

### 4. Đồng bộ metadata

- `ialloc()`: khởi tạo inode mới.
- `iupdate()`: ghi metadata từ inode trong bộ nhớ xuống đĩa.
- `ilock()`: đọc metadata từ dinode trên đĩa vào inode trong bộ nhớ.
- `stati()`: sao chép metadata vào `struct stat`.

### 5. Giá trị mặc định

| Đối tượng | Mode | UID | GID |
|---|---:|---:|---:|
| Thư mục | 0755 | 0 | 0 |
| Thư mục mới tạo bởi process | 0755 | UID process | GID process |
| File dữ liệu tạo bởi mkfs | 0644 | 0 | 0 |
| Chương trình người dùng tạo bởi mkfs (trừ `su`) | 0755 | 0 | 0 |
| Chương trình `su` (`/su`) | 04755 | 0 | 0 |
| `/etc/passwd` | 0644 | 0 | 0 |
| Thiết bị console | 0666 | 0 | 0 |
| File mới tạo bởi process | 0644 | UID process | GID process |

Khi tạo inode mới:
- Thư mục nhận mode 0755.
- File thông thường nhận mode 0644.
- Thiết bị nhận mode 0666.
- UID và GID được lấy từ process hiện tại.

### 6. Kiểm thử

`metatest` kiểm tra metadata của `/README`, `/init`, `/etc`, `/etc/passwd`, `/console`, file mới và thư mục mới do root tạo, cùng file được tạo bởi process có UID 1000, GID 100.

Metadata được truy vấn bằng `stat()`.

Kết quả kiểm thử đã xác nhận:
- `metatest: ALL PASSED`.
- `usertests: ALL TESTS PASSED`.
- xv6 khởi động lại và tiếp tục đọc được metadata mà không cần tạo lại `fs.img`.
## Test dự kiến

Định dạng in: mỗi ca một dòng `PASS: <nội dung>` hoặc `FAIL: <nội dung>`, dòng cuối `<tên test>: ALL PASSED` hoặc `<tên test>: FAILED`.

- [x] Nguyên: `uidtest` kiểm tra `getuid/getgid/setuid/setgid` và việc kế thừa qua `fork/exec` (`user/uidtest.c`).
- [x] Thư: `pwdtest` kiểm tra tra cứu user/group.
  - Cần: `user/pwd.c` (`getpwnam`, `getpwuid`) và `/etc/passwd` có trong `fs.img`.
  - Đạt khi: `root` cho uid 0 gid 0; `alice` cho 1000/100; `carol` cho 1001/100 (cùng gid với alice); `bob` cho 1002/200; tên không tồn tại và uid không tồn tại (ví dụ 9999) đều báo không tìm thấy; `getpwuid(1000)` trả về `alice`; dòng passwd dài vẫn đọc đúng khi bị cắt giữa hai lần `read`.
- [x] Đức Anh: `metatest` kiểm tra `mode/uid/gid` của file qua `stat`.
  - Cần: `struct stat` có `mode/uid/gid` và `stati()` sao chép các trường này.
  - Đạt khi (theo thiết kế UGP-12): file do mkfs tạo (`/README`) có mode 0644, uid 0, gid 0, còn chương trình (`/init`) có mode 0755; file mới do root tạo có mode 0644, thư mục mới 0755; `console` 0666; file tạo bởi process uid 1000 gid 100 mang đúng uid/gid đó; các giá trị còn nguyên sau khi khởi động lại qemu mà không dựng lại `fs.img`.

## User lookup API (UGP-18, UGP-42)

### 1. Dữ liệu tài khoản

File nguồn `etc/passwd.in` trên host có định dạng:

    name:password:uid:gid

Trong quá trình build, công cụ genpasswd sinh file
`etc/passwd` để đưa vào filesystem xv6 với định dạng:

    name:salt$hash:uid:gid

- Salt gồm 16 byte, biểu diễn bằng 32 ký tự hex chữ thường.
- Hash SHA-256 gồm 32 byte, biểu diễn bằng 64 ký tự hex chữ thường.
- Trường salt$hash có đúng 97 ký tự.
- Công thức: SHA256(salt_bytes || password_bytes).
- Không hỗ trợ xác thực bằng mật khẩu plaintext.

Tài khoản mẫu:

| Tài khoản | UID | GID |
|---|---:|---:|
| root | 0 | 0 |
| alice | 1000 | 100 |
| carol | 1001 | 100 |
| bob | 1002 | 200 |

### 2. Cấu trúc và hằng số

Khai báo trong `user/pwd.h`:

    #define PWD_NAME_MAX 32
    #define PWD_PASS_MAX 256
    #define PWD_SALT_SIZE 16
    #define PWD_HASH_SIZE 32
    #define PWD_SALT_HEX_LEN 32
    #define PWD_HASH_HEX_LEN 64
    #define PWD_HASH_FIELD_LEN 97

    struct passwd {
      char pw_name[PWD_NAME_MAX];
      char pw_passwd[PWD_PASS_MAX];
      int pw_uid;
      int pw_gid;
    };

Trường pw_passwd lưu salt và hash, không lưu mật khẩu
plaintext của tài khoản.

### 3. API tra cứu tài khoản

| API | Chức năng |
|---|---|
| getpwnam(const char *name) | Tìm tài khoản theo tên |
| getpwuid(int uid) | Tìm tài khoản theo UID |
| getpwgid(int gid) | Tìm tài khoản đầu tiên có GID tương ứng |

Các hàm trả về con trỏ struct passwd nếu tìm thấy,
hoặc NULL nếu không tìm thấy hay xảy ra lỗi.

Dữ liệu được đọc bằng open(), read(), close().
Các dòng dài được ghép qua nhiều lần đọc.
Bản ghi sai cấu trúc hoặc UID/GID không hợp lệ bị bỏ qua.
Định dạng salt và hash được kiểm tra tại bước xác thực.

Kết quả tra cứu sử dụng vùng nhớ static, có thể bị ghi đè
bởi lần tra cứu thành công tiếp theo.

### 4. API xác thực và xử lý đầu vào

Khai báo trong `user/pwd.h`:

    int pwd_authenticate(const struct passwd *user,
                         const char *password);

    int pwd_set_identity(const struct passwd *user);

    int pwd_read_line(char *buf, int max);

    void pwd_clear_sensitive(void *buf, unsigned int len);

- pwd_authenticate: trả về 0 nếu xác thực thành công,
  -1 nếu thất bại. Kiểm tra độ dài và định dạng salt/hash,
  tính SHA-256 và so sánh đầy đủ 32 byte hash.
- pwd_set_identity: đổi GID trước, sau đó đổi UID.
  Trả về 0 nếu thành công, -1 nếu xảy ra lỗi.
- pwd_read_line: trả về 0 nếu đọc được dòng hợp lệ,
  -1 khi EOF hoặc lỗi đọc, -2 khi dữ liệu không hợp lệ.
  Dữ liệu vượt giới hạn được đọc bỏ đến hết dòng.
- pwd_clear_sensitive: xóa nội dung bộ đệm nhạy cảm.

Mật khẩu hợp lệ tại tầng xác thực dài từ 1 đến 255 byte.
Mật khẩu rỗng hoặc vượt giới hạn bị từ chối.
Khoảng trắng được giữ nguyên và mật khẩu phân biệt hoa thường.

Giới hạn console được trình bày trong `hashed-passwords.md`.

### 5. API SHA-256

Khai báo trong `user/sha256.h`:

    void sha256_init(SHA256_CTX *ctx);

    void sha256_update(SHA256_CTX *ctx,
                       const unsigned char *data,
                       unsigned int len);

    void sha256_final(SHA256_CTX *ctx,
                      unsigned char hash[SHA256_DIGEST_SIZE]);

SHA-256 sử dụng block 64 byte và tạo digest 32 byte.
Mã nguồn `user/sha256.c` được dùng chung trên host và xv6.

### 6. Tích hợp login

Chương trình `user/login.c` sử dụng pwd_read_line
để đọc tên tài khoản và mật khẩu, tra cứu bằng getpwnam
và xác thực bằng pwd_authenticate.

Chỉ sau khi xác thực thành công, chương trình mới gọi
pwd_set_identity và khởi chạy /bin/sh.

Nếu xác thực thất bại, chương trình thông báo
Login incorrect và cho phép đăng nhập lại.

Bộ đệm mật khẩu được xóa sau khi xác thực.

Khi thoát shell, init khởi chạy lại login.

Login và su sử dụng chung thư viện xác thực trong
`user/pwd.c`. UGP-42 không bổ sung syscall mới.

### 7. Kiểm thử

Chương trình: `user/pwdtest.c`.

Lệnh chạy trong xv6:

    pwdtest

Các nhóm kiểm thử gồm:

- Vector chuẩn SHA-256 và xử lý nhiều block.
- Cùng mật khẩu nhưng khác salt.
- Tra cứu tài khoản theo tên, UID và GID.
- Đọc trường mật khẩu băm qua nhiều lần đọc.
- Xác thực mật khẩu đúng, sai, rỗng và vượt giới hạn.
- Từ chối salt/hash sai định dạng và plaintext.

Phiên bản hiện tại không sử dụng tùy chọn --fixture.

Dòng tổng kết là pwdtest: ALL PASSED hoặc pwdtest: FAILED.

Tại commit triển khai UGP-42 (39a44d0),
make test đạt 14 nhóm PASS, 0 FAIL.

Các kiểm thử bổ sung của UGP-43 được ghi nhận riêng.


## Permission Checking API (UGP-20)

Người thực hiện: Trần Thị Thư
Hàm check_permission() kiểm tra quyền truy cập
theo mô hình DAC: Owner - Group - Others.

### Khai báo

int check_permission(uint mode,
                     uint file_uid,
                     uint file_gid,
                     uint proc_uid,
                     uint proc_gid,
                     int requested);

### Quy ước

- PERM_READ = 4
- PERM_WRITE = 2
- PERM_EXEC = 1
- ALLOW = 1
- DENY = 0

### Kiểm thử

File: tests/permtest.c

Kết quả ngày 08/11/2026:
- 20 tests passed
- 0 tests failed
- permtest: ALL PASSED
Ghi chú:
Hàm được kiểm thử độc lập.
Chưa tích hợp vào open, unlink, chdir hoặc exec.

Việc tích hợp được thực hiện trong tuần 4 - đã thực hiện tại kexec() và namex()

## Execute and Directory Search Permission API (UGP-24)

### 1. Phạm vi

Tích hợp `check_permission()` vào quá trình thực thi chương trình và phân giải đường dẫn, nhằm kiểm soát quyền thực thi file và quyền tìm kiếm trong thư mục.

### 2. Kiểm tra quyền thực thi file

Trong `kexec()` (`kernel/exec.c`):

- Sau khi lấy inode và khóa inode bằng `ilock()`, hệ thống kiểm tra quyền `PERM_EXEC` của file.
- Quyền được xác định dựa trên `mode`, `uid`, `gid` của inode và `uid`, `gid` của process hiện tại.
- Nếu process không có quyền thực thi, quá trình `exec` bị từ chối và trả về lỗi.

### 3. Kiểm tra quyền tìm kiếm thư mục

Trong `namex()` (`kernel/fs.c`):

- Trước khi tìm entry tiếp theo bằng `dirlookup()`, hệ thống kiểm tra quyền `PERM_EXEC` trên thư mục hiện tại.
- Process phải có quyền thực thi trên thư mục để tiếp tục phân giải đường dẫn qua thư mục đó.
- Nếu không có quyền, quá trình phân giải đường dẫn thất bại.

### 4. Quy tắc đối với root

- Process có UID 0 được bỏ qua kiểm tra quyền tìm kiếm thư mục.
- Khi thực thi file, root vẫn phải thỏa mãn điều kiện file có ít nhất một bit execute (`0111`).

### 5. Hành vi khi bị từ chối

| Trường hợp | Kết quả |
|---|---|
| File không cấp quyền execute cho process | `exec` thất bại |
| Thư mục không cấp quyền execute cho process | Phân giải đường dẫn thất bại |
| Root truy cập thư mục không có quyền execute | Được phép tìm kiếm |
| Root thực thi file không có bit execute | `exec` thất bại |

### 6. Phạm vi tích hợp

- `kernel/exec.c`: kiểm tra quyền thực thi file trong `kexec()`.
- `kernel/fs.c`: kiểm tra quyền tìm kiếm thư mục trong `namex()`.
- `kernel/perm.c`: sử dụng hàm `check_permission()` đã được triển khai trong UGP-20.
.
### UGP-23 – File System Permission Enforcement

#### 1. API kiểm tra quyền

```c
int check_permission(uint mode, uint file_uid, uint file_gid,
                     uint proc_uid, uint proc_gid, int requested);
```

Hàm trả về `1` khi được phép truy cập và `0` khi bị từ chối. Các quyền được biểu diễn bằng `PERM_READ = 4`, `PERM_WRITE = 2`, `PERM_EXEC = 1`.

Trong `kernel/sysfile.c`, hàm hỗ trợ `has_permission()` lấy metadata từ inode và tiến trình để gọi `check_permission()`. Inode phải được khóa trước khi sử dụng.

#### 2. Quy tắc kiểm tra quyền

| System call | Quyền yêu cầu | Đối tượng kiểm tra |
|---|---|---|
| `sys_open` – `O_RDONLY` | READ | File |
| `sys_open` – `O_WRONLY` | WRITE | File |
| `sys_open` – `O_RDWR` | READ + WRITE | File |
| `sys_open` – `O_TRUNC` | Bổ sung WRITE | File |
| `sys_unlink` | WRITE + EXEC/SEARCH | Thư mục cha |
| `sys_chdir` | EXEC/SEARCH | Thư mục đích |

Khi không đủ quyền, syscall trả về `-1` và thực hiện giải phóng tài nguyên theo luồng xử lý lỗi hiện có.

Kiểm tra quyền tạo file mới trong `create()` thuộc UGP-25. Kiểm tra quyền thực thi chương trình và duyệt các thư mục trung gian thuộc UGP-24.

#### 3. Kiểm thử

- Biên dịch kernel bằng `make kernel/kernel`.
- Khởi động xv6 trên QEMU, kiểm tra các thao tác tạo, đọc, ghi, chuyển thư mục và xóa file.
- Chạy `usertests -q` để kiểm tra hồi quy.
- Sử dụng `user/ugp23test.c` để kiểm thử thao tác được phép và bị từ chối với user thường.

Kết quả kiểm thử thực tế được lưu trong `docs/weekly/W04/evidence/`. Các trường hợp chưa được kiểm thử không được tính là PASS.


## Bit setuid và quy tắc ghi/chown (UGP-36)

### 1. Bit setuid

- Bit setuid là `04000` trong `mode`. `chmod` giữ `mode & 04777`: 9 bit quyền và bit setuid. Bit setgid (`02000`) và sticky (`01000`) không được hỗ trợ và bị bỏ khi `chmod`.
- Ai đặt được: root hoặc chủ file (cùng quy tắc với `chmod`).

### 2. Khi nào setuid có tác dụng

`kexec()` chỉ áp dụng setuid khi `exec` thành công:

| Điều kiện | Kết quả |
|---|---|
| File có bit setuid và process có quyền thực thi, nạp ELF thành công | `uid` của process = chủ file. `ruid` và `gid` giữ nguyên |
| File có bit setuid nhưng process không có quyền thực thi | `exec` thất bại, `uid` không đổi |
| File có bit setuid nhưng không phải ELF hoặc nạp lỗi | `exec` thất bại, `uid` không đổi |
| File không có bit setuid | `uid` không đổi |

`ruid` cho biết người gọi thật (dùng trong `su`). `setuid()` gọi bởi process có `uid` 0 đặt cả `uid` lẫn `ruid`.

### 3. Khi nào bit setuid bị xóa

| Thao tác | Ai thực hiện | Bit setuid |
|---|---|---|
| `chown` | root (chỉ root được chown) | bị xóa, 9 bit quyền giữ nguyên |
| `write` vào file | process có `uid` khác 0 (kể cả chủ file) | bị xóa, 9 bit quyền giữ nguyên |
| `open` với `O_TRUNC` | process có `uid` khác 0 | bị xóa |
| `write` hoặc `O_TRUNC` | root (`uid` 0) | giữ nguyên |
| `chmod` | root hoặc chủ file | đặt theo `mode & 04777` |

Lý do: file đổi chủ hoặc bị người khác sửa nội dung thì không được tiếp tục chạy với quyền của chủ cũ.

### 4. Quy tắc cho root và thư mục

Root được tìm kiếm và sửa mọi thư mục dù thư mục không có bit execute. Quy tắc "root phải có ít nhất một bit execute" (`0111`) chỉ áp dụng khi `exec` một file. `namex`, `chdir`, `create`, `unlink` và `link` cùng dùng quy tắc này (`dir_permission()` trong `sysfile.c`).

### 5. `link` kiểm tra quyền

`link(old, new)` cần quyền WRITE và SEARCH trên thư mục sẽ chứa tên mới `new`, giống `create` và `unlink`.

### 6. Kiểm thử

Chương trình `user/negtest.c`, chạy bằng root: `negtest`. Dòng cuối `negtest: ALL PASSED` hoặc `negtest: FAILED`. Gồm các ca âm của `link`, `chmod`, `chown`, các quy tắc xóa bit setuid, và `exec` (quyền thực thi, chủ file setuid, `exec` thất bại không đổi `uid`).

### 7. Hạn chế đã biết

- Không có sticky bit: ai có quyền ghi trên thư mục chung đều xóa được file của người khác.
- Không có setgid, euid riêng hoặc saved uid. `sys_setuid` đi một chiều.
- Không có bit setgid: `gid` không đổi sau `exec`.
- `kill` dùng quy tắc "root hoặc cùng ruid", không xét euid hay saved uid như Unix.
- Hard link tới file setuid được phép (giống Unix): link cùng inode, cùng mode và chủ, người ngoài vẫn không ghi được.

## Quyền kill và mknod (UGP-45)

### 1. `kill`

`kill(pid)` kiểm tra người gọi trong `kkill()` (`kernel/proc.c`):

| Người gọi | Tiến trình đích | Kết quả |
|---|---|---|
| root (`uid` 0) | bất kỳ | được |
| user thường | cùng `ruid` với người gọi | được |
| user thường | `ruid` khác (kể cả root, kể cả `init`) | từ chối, trả -1 |

Đích không tồn tại: trả -1 như trước.

### 2. `mknod`

`mknod()` chỉ cho root (`uid` 0). User thường nhận -1, kể cả khi có quyền ghi thư mục. `init` chạy bằng root nên tạo `console` bình thường.

### 3. Kiểm thử

`user/privtest.c`, chạy bằng root: `privtest`. Dòng cuối `privtest: ALL PASSED` hoặc `privtest: FAILED`. Gồm các ca `kill`, `mknod` và `setuid(0)` bởi user thường. Các ca chown, chmod, setuid thuộc `negtest'.
