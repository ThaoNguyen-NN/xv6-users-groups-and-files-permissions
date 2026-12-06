### Biên dịch và khởi động xv6

Mở terminal tại thư mục gốc của dự án và thực hiện:

    make kernel/kernel fs.img
    make qemu

Khi hệ thống khởi động thành công, màn hình hiển thị
`login:` để yêu cầu đăng nhập.

Nhấn `Ctrl+A`, sau đó nhấn `X` để thoát QEMU.

### Tài khoản mẫu

Dữ liệu tài khoản mẫu được khai báo trong file
`etc/passwd.in` trên host.

| Tài khoản | Mật khẩu mẫu | UID | GID |
|---|---|---:|---:|
| root | root123 | 0 | 0 |
| alice | alice123 | 1000 | 100 |
| carol | carol123 | 1001 | 100 |
| bob | bob123 | 1002 | 200 |

Các mật khẩu trên chỉ sử dụng cho mục đích học tập
và kiểm thử dự án.

Trong quá trình build, công cụ `tools/genpasswd`
tự động sinh file `etc/passwd` để đưa vào filesystem.

File `/etc/passwd` trong xv6 có định dạng:

    name:salt$hash:uid:gid

Salt gồm 16 byte và hash SHA-256 gồm 32 byte.
Trường salt$hash có tổng cộng 97 ký tự hex và ký tự
phân cách `$`.

Mật khẩu plaintext không được sử dụng để xác thực
trực tiếp từ `/etc/passwd`.

### Sử dụng lệnh `login`

Khi màn hình hiển thị `login:`, nhập tên tài khoản,
sau đó nhập mật khẩu tại lời nhắc `Password:`.

Ví dụ đăng nhập bằng tài khoản Alice:

    login: alice
    Password: alice123

Sau khi xác thực thành công, hệ thống chuyển vào
shell của Alice.

Kiểm tra danh tính:

    whoami
    id

Kết quả mong đợi:

    alice (uid=1000 gid=100)
    uid=1000 gid=100 ruid=1000

Nếu nhập sai mật khẩu hoặc tài khoản không tồn tại,
hệ thống thông báo:

    Login incorrect

Người dùng có thể thực hiện đăng nhập lại.

Nhập `exit` để đăng xuất. Tiến trình init sẽ khởi
chạy lại chương trình login.

### Quy định mật khẩu

- Tầng xác thực hỗ trợ mật khẩu từ 1 đến 255 byte.
- Mật khẩu rỗng hoặc vượt giới hạn bị từ chối.
- Mật khẩu phân biệt chữ hoa và chữ thường.
- Khoảng trắng trong mật khẩu được giữ nguyên.
- Không tính ký tự kết thúc dòng vào mật khẩu.
- Mật khẩu nhập trên console vẫn hiển thị trên màn hình.

Bộ đệm console xv6 có kích thước 128 byte.
Do đó, không bảo đảm có thể nhập đầy đủ mật khẩu
255 byte trong mọi trường hợp qua console.

### Sử dụng filesystem chứa mật khẩu băm

Nếu đang sử dụng fs.img cũ chứa mật khẩu plaintext,
cần sao lưu trước khi tạo lại filesystem.

Thực hiện trên host sau khi đã thoát QEMU:

    cp fs.img ~/fs.img.pre-hash.backup
    make clean
    make kernel/kernel fs.img
    make qemu

Chọn tên sao lưu khác nếu file dự phòng đã tồn tại.

Lưu ý: tạo lại fs.img sẽ làm mất dữ liệu trong
filesystem đang sử dụng.

Nếu fs.img đã sử dụng định dạng mật khẩu băm,
chỉ cần chạy lại:

    make qemu

Không chạy make clean nếu muốn giữ dữ liệu hiện có
qua các lần khởi động lại.

### Sử dụng lệnh `su`

Lệnh `su` dùng để chuyển sang tài khoản người dùng khác
và khởi chạy một shell mới với danh tính của tài khoản đó.

**Cú pháp:**

    su [user]

- `su`: chuyển sang tài khoản root mặc định.
- `su bob`: chuyển sang tài khoản có tên `bob`.
- Nếu tài khoản đích không tồn tại, chương trình thông báo
  `su: unknown user <user>` và kết thúc.

**Cơ chế setuid của chương trình `su`:**

Trong quá trình tạo filesystem, `mkfs/mkfs.c` thiết lập
chương trình `su` với các thông tin:

| Thuộc tính | Giá trị |
|---|---:|
| Owner UID | 0 (root) |
| Owner GID | 0 (root) |
| Mode | 04755 |

Bit setuid (`04000`) cho phép `kexec()` chuyển UID của
process thành UID chủ file sau khi chương trình được nạp
ELF thành công.

Khi một user thường chạy `su`, process có:
- `uid = 0`: UID dùng để kiểm tra quyền sau khi áp dụng setuid.
- `ruid`: vẫn giữ UID thực của người gọi.
- `gid`: giữ GID hiện tại cho đến khi chuyển tài khoản.

**Quy trình chuyển tài khoản:**

1. `su` tra cứu tài khoản đích bằng `getpwnam()`.
2. Chương trình lấy Real UID thông qua `getruid()`.
3. Nếu `ruid` khác 0, người dùng phải nhập mật khẩu
   của tài khoản đích.
4. Nếu `ruid = 0`, chương trình bỏ qua bước xác thực.
5. Sau khi xác thực thành công, `pwd_set_identity()`
   chuyển danh tính tài khoản đích:
   - Gọi `setgid()` để thay đổi GID.
   - Gọi `setuid()` để thay đổi UID và RUID.
6. Chương trình gọi `exec("/bin/sh", ...)` để khởi chạy
   shell với danh tính mới.

Nếu xác thực thất bại, chương trình thông báo
`su: Authentication failed` và không chuyển tài khoản.

Nếu không thể chuyển UID/GID hoặc khởi chạy shell,
chương trình thông báo lỗi và kết thúc.

**Ví dụ chuyển sang tài khoản bob:**

    $ su bob
    Password:
    $ whoami
    bob (uid=1002 gid=200)
    $ id
    uid=1002 gid=200 ruid=1002

**Chuyển tài khoản khi người gọi là root:**

    $ su bob
    $ whoami
    bob (uid=1002 gid=200)

Root có `ruid = 0` nên không phải nhập mật khẩu
của tài khoản đích.

Dùng `Ctrl+D` để thoát shell hiện tại và quay lại
shell trước đó.

### chmod
chmod <mode> <file>...
Đổi quyền truy cập của file. <mode> là số bát phân (ví dụ 644, 755; tối đa 4777).
Chỉ root hoặc chủ file mới được đổi; người khác nhận "chmod: cannot change <file>".
Ví dụ: chmod 600 f1   rồi   ls f1   ->   rw------- uid=1000 gid=100

### chown
chown <user> <file>...      chown <uid:gid> <file>...
Đổi chủ và nhóm của file. Dạng <user> lấy uid và gid chính từ /etc/passwd.
Chỉ root được phép; user thường nhận "chown: cannot change <file>".
Ví dụ: chown bob f1   rồi   ls f1   ->   uid=1002 gid=200
