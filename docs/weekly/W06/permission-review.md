# W07 - Rà soát quyền: lỗi phát hiện và sửa

## 1. Phạm vi

- `kexec`: kiểm tra quyền thực thi và bit setuid.
- `namex` / `dirlookup`: duyệt thư mục và các nơi gọi `dirlookup`.
- `chmod`: ca âm (không phải chủ file thì bị từ chối).
- `chown`: ca âm (không phải root thì bị từ chối).

##  2. Lỗi phát hiện

| # | Vị trí | Lỗi | Hậu quả | Cách sửa |
|---|---|---|---|---|
| 1 | `sys_link` (`kernel/sysfile.c`) | Không kiểm tra quyền ghi trên thư mục sẽ chứa tên mới | User thường thêm được tên vào thư mục mà họ không có quyền ghi, chỉ cần quyền tìm kiếm. `create` và `unlink` đều có kiểm tra này | Gọi `dir_permission(dp, PERM_WRITE \| PERM_EXEC)` trước khi `dirlink` |
| 2 | `sys_chdir`, `create`, `sys_unlink` | Root bị từ chối ở thư mục không có bit execute (ví dụ mode 0600) | Root vẫn duyệt được thư mục đó qua `namex`, nhưng không `chdir`, không tạo file, không xóa file được. Mâu thuẫn với mục "Quy tắc cho root" trong `api.md` | Thêm `dir_permission()`: root luôn qua với thư mục. Quy tắc "cần ít nhất một bit x" (`0111`) chỉ còn áp dụng khi `exec` file |
| 3 | `sys_chown`, `filewrite` (`kernel/file.c`), `sys_open` với `O_TRUNC` | Bit setuid (`04000`) không bị xóa khi đổi chủ hoặc khi người không phải root sửa nội dung file | File setuid đổi chủ vẫn chạy với quyền chủ mới; file setuid bị người khác sửa nội dung vẫn giữ bit | `chown` luôn xóa bit; `write` và `O_TRUNC` bởi `uid` khác 0 xóa bit; root ghi thì giữ |

### Chạy `negtest` trước khi sửa kernel

Lần chạy trước khi sửa có đúng 8 ca FAIL do lỗi kernel:

| Lỗi | Ca FAIL |
|---|---|
| 1 | `link into dir without write permission is denied` |
| 1 | `denied link left no name behind` |
| 1 | `denied link did not change nlink` |
| 2 | `root chdir/create/unlink in 0600 dir` |
| 3 | `chown clears setuid` |
| 3 | `write by non-root clears setuid` |
| 3 | `owner (non-root) write clears setuid` |
| 3 | `O_TRUNC by non-root clears setuid` |

Các ca còn lại của `chmod` và `chown` đều  PASS ngay từ lần chạy đầu.

Sau khi sửa kernel, tám ca này chuyển sang PASS.

## 3. Phần chưa thấy lỗi

### `kexec`

- Kiểm tra quyền thực thi bằng `check_permission` với `PERM_EXEC` sau khi `ilock` file
  và trước khi đọc ELF header.
- `uid` của chủ file được lấy khi inode còn bị khóa, nên không bị đổi giữa
  lúc kiểm tra và lúc áp dụng.
- Bit setuid chỉ được áp dụng sau khi nạp ELF thành công. `exec` thất bại
  (thiếu quyền, không phải ELF, hết bộ nhớ) không đổi `uid`.
- Root cần file có ít nhất một bit x mới `exec` được.

### `namex` / `dirlookup`

- `namex` kiểm tra quyền tìm kiếm (execute) trên từng thư mục đi qua, kể cả thư
  mục cha khi dùng `nameiparent`.
- `dirlookup` không tự kiểm tra quyền. Mọi nơi gọi nó đều đã được bảo vệ bởi
  kiểm tra của `namex` hoặc kiểm tra tường minh phía trước, trừ `sys_link`
  (lỗi 1).

### `chmod` và `chown`

- `chmod`: từ chối khi người gọi không phải root và không phải chủ file; giữ
  `mode & 04777` (bỏ setgid và sticky).
- `chown`: từ chối khi người gọi không phải root, kể cả chủ file; từ chối `uid`
  hoặc `gid` âm.
- Logic đúng. Các ca âm trước đây chưa có test tự động, đã bổ sung và PASS.

## 4.Kiểm thử

Chương trình `user/negtest.c`, chạy bằng root: `negtest`. Đăng ký ở `Makefile`,
`test-xv6.py` (`./test-xv6.py negtest`) và `.github/workflows/test.yml`.

| Nhóm | Nội dung |
|---|---|
| `link` | Bị từ chối khi thư mục đích không có quyền ghi; không để lại tên; không đổi `nlink`; được phép khi có quyền ghi |
| Root với thư mục | Root `chdir`, tạo file, xóa file trong thư mục mode 0600 |
| `chmod` | Người khác bị từ chối và mode không đổi; chủ file được; `07777` còn `04777`; path không tồn tại |
| `chown` | Người không phải root, kể cả chủ file, bị từ chối; owner không đổi; `uid`/`gid` âm; path không tồn tại; root đổi được |
| Bit setuid | `chown` xóa bit và giữ 9 bit quyền; `write` và `O_TRUNC` bởi người không phải root (kể cả chủ file) xóa bit; root ghi thì giữ |
| `exec` | Setuid: `uid` thành chủ file, `ruid` và `gid` giữ nguyên; `exec` thường giữ `uid`; thiếu bit x bị từ chối; file 0700 của người khác bị từ chối; root `exec` file không có bit x bị từ chối; `exec` setuid thất bại (không phải ELF) không đổi `uid` |

Ghi chú: bản đầu của `negtest` có lỗi đường dẫn. Chương trình do
mkfs cài vào `/bin/`, nhưng test copy ELF từ `/negtest`, nên nhóm `exec` báo
sai. Đã sửa thành `/bin/negtest`.

## 5. Hạn chế còn lại

- Không có sticky bit: ai có quyền ghi trên thư mục dùng chung đều xóa được
  file của người khác.
- Không có setgid, euid riêng hoặc saved uid. `setuid()` đi một chiều.
- `mknod` do user thường vẫn tạo được file thiết bị (mode 0666).
- Chưa kiểm tra crash đúng lúc `chmod`/`chown` đang ghi inode.
