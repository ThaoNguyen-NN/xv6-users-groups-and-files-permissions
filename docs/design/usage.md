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

- `su`: chuyển sang tài khoản root (mặc định).
- `su bob`: chuyển sang tài khoản có tên `bob`.
- Người dùng thông thường phải nhập đúng mật khẩu của tài khoản đích.
- Root có thể chuyển sang tài khoản khác mà không cần nhập mật khẩu.
- Nếu nhập sai mật khẩu, hệ thống từ chối chuyển tài khoản.
- Sau khi chuyển thành công, shell mới chạy với UID và GID của tài khoản đích.
- Sử dụng `whoami` để kiểm tra UID và GID hiện tại.
- Nhấn `Ctrl+D` để thoát shell hiện tại và quay lại shell trước đó.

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
