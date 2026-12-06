# UGP-46 – Kịch bản demo hệ thống Users, Groups and File Permissions

**Người thực hiện:** Trần Thị Thư – 20233664

**Tuần:** W07

**Thời lượng demo dự kiến:** 10 phút

**Phiên bản chạy thử:** b4e7779

## 1. Mục tiêu

Trình bày các chức năng đã triển khai trong xv6:

- Đăng nhập và xác thực bằng mật khẩu băm SHA-256 có salt.
- Kiểm tra danh tính người dùng bằng whoami và id.
- Chuyển đổi tài khoản bằng su.
- Phân quyền theo Owner, Group và Other.
- Thay đổi quyền truy cập bằng chmod.
- Thay đổi chủ sở hữu bằng chown.
- Kiểm tra cơ chế từ chối truy cập và quyền đặc biệt của root.
- Trình bày kết quả kiểm thử tích hợp của nhóm.

## 2. Môi trường và tài khoản

Hệ điều hành: xv6-riscv.

Môi trường chạy: QEMU.

| Tài khoản | Mật khẩu mẫu | UID | GID | Vai trò |
|---|---|---:|---:|---|
| root | root123 | 0 | 0 | Root |
| alice | alice123 | 1000 | 100 | Owner |
| carol | carol123 | 1001 | 100 | Group |
| bob | bob123 | 1002 | 200 | Other |

Các mật khẩu trên chỉ sử dụng cho tài khoản mẫu của dự án.

Alice và Carol cùng GID 100.
Bob thuộc GID 200.

## 3. Phân bổ thời gian demo

| Thời gian | Nội dung |
|---|---|
| 00:00 – 01:00 | Giới thiệu dự án và khởi động |
| 01:00 – 03:00 | Login, whoami, id và su |
| 03:00 – 06:00 | Chmod và phân quyền |
| 06:00 – 08:00 | Root vượt quyền và chown |
| 08:00 – 09:00 | Kiểm tra mật khẩu băm |
| 09:00 – 10:00 | Kết quả kiểm thử và tổng kết |

Cần build trước buổi demo để tiết kiệm thời gian.
Nhập từng lệnh trong QEMU, đợi dấu nhắc shell xuất hiện
rồi mới nhập lệnh tiếp theo.

## 4. Chuẩn bị và khởi động

Thực hiện trên terminal Ubuntu:

    make kernel/kernel fs.img
    make qemu

Kết quả mong đợi:

    xv6 kernel is booting
    init: starting login
    login:

## 5. Demo login và su

### 5.1. Đăng nhập sai mật khẩu

Nhập tài khoản alice và mật khẩu 1111.

Kết quả mong đợi:

    Login incorrect

Hệ thống từ chối đăng nhập và yêu cầu nhập lại.

### 5.2. Đăng nhập đúng mật khẩu

Nhập tài khoản alice và mật khẩu alice123.

Sau khi đăng nhập thành công:

    whoami
    id

Kết quả mong đợi:

    alice (uid=1000 gid=100)
    uid=1000 gid=100 ruid=1000

### 5.3. Chuyển đổi tài khoản

Thực hiện:

    su bob

Nhập mật khẩu sai 1111.

Kết quả mong đợi:

    su: Authentication failed

Kiểm tra whoami để xác nhận vẫn là Alice.

Thực hiện lại:

    su bob

Nhập mật khẩu bob123.

    whoami
    id

Kết quả mong đợi:

    bob (uid=1002 gid=200)
    uid=1002 gid=200 ruid=1002

Thoát shell Bob để quay về Alice:

    exit
    whoami

Sau đó thoát shell Alice để quay về màn hình login:

    exit

## 6. Demo chmod và phân quyền

### 6.1. Chuẩn bị thư mục

Đăng nhập root với mật khẩu root123.

Thực hiện:

    cd /
    mkdir /demo46new
    chown alice /demo46new
    chmod 755 /demo46new
    cd /demo46new
    su alice
    whoami

Root chuyển sang Alice mà không cần nhập mật khẩu.

Sử dụng thư mục demo mới nếu thư mục trên đã tồn tại
từ lần chạy trước.

### 6.2. Quyền 0600

Alice thực hiện:

    echo Hello-xv6 > testfile
    chmod 600 testfile
    ls testfile
    cat testfile

Kết quả thực tế:

    testfile rw------- uid=1000 gid=100
    Hello-xv6

Chuyển sang Bob:

    su bob

Nhập mật khẩu bob123.

    whoami
    cat testfile
    echo Bob > testfile

Kết quả thực tế:

    cat: cannot open testfile
    open testfile failed

Bob không được đọc hoặc ghi file.

Quay về Alice:

    exit

### 6.3. Quyền 0640

Alice thực hiện:

    chmod 640 testfile
    ls testfile
    su carol

Nhập mật khẩu carol123.

    whoami
    cat testfile
    echo Carol > testfile

Kết quả thực tế:

    Hello-xv6
    open testfile failed

Carol cùng nhóm với Alice nên được đọc nhưng không
được ghi file.

Quay về Alice và chuyển sang Bob:

    exit
    su bob

Nhập mật khẩu bob123.

    whoami
    cat testfile

Kết quả thực tế:

    cat: cannot open testfile

Bob khác nhóm nên không được đọc.

Quay về Alice:

    exit

### 6.4. Quyền 0644

Alice thực hiện:

    chmod 644 testfile
    ls testfile
    su bob

Nhập mật khẩu bob123.

    whoami
    cat testfile
    echo Bob > testfile
    chmod 777 testfile
    chown bob testfile

Kết quả thực tế:

    Hello-xv6
    open testfile failed
    chmod: cannot change testfile
    chown: cannot change testfile

Bob được đọc nhưng không được ghi, đổi quyền hoặc
thay đổi chủ sở hữu file của Alice.

Quay về Alice:

    exit

## 7. Demo root vượt quyền

Alice thực hiện:

    chmod 000 testfile
    cat testfile

Kết quả thực tế:

    cat: cannot open testfile

Quay về root:

    exit
    whoami

Root thực hiện:

    ls testfile
    cat testfile
    echo Root-write > testfile
    cat testfile

Kết quả thực tế:

    Hello-xv6
    Root-write

Root được phép đọc và ghi file có MODE 000.

Đối với file chương trình, root vẫn cần ít nhất
một bit thực thi được bật.

## 8. Demo chown

Root thực hiện:

    chown bob testfile
    chmod 600 testfile
    ls testfile

Kết quả thực tế:

    testfile rw------- uid=1002 gid=200

Kiểm tra Alice sau khi thay đổi chủ sở hữu:

    su alice
    whoami
    cat testfile
    echo Alice > testfile

Kết quả thực tế:

    cat: cannot open testfile
    open testfile failed

Quay về root và chuyển sang Bob:

    exit
    su bob
    whoami
    cat testfile
    echo Bob-owner > testfile
    cat testfile

Kết quả thực tế:

    Root-write
    Bob-owner

Bob trở thành chủ sở hữu mới và được phép đọc,
ghi file.

Quay về root:

    exit
    whoami

## 9. Demo mật khẩu băm

Thoát QEMU bằng Ctrl+A rồi nhấn X.

Thực hiện trên terminal Ubuntu:

    awk -F: '{print $1, "hash_field_length=" length($2), "uid=" $3, "gid=" $4}' etc/passwd

Kết quả thực tế:

    root hash_field_length=97 uid=0 gid=0
    alice hash_field_length=97 uid=1000 gid=100
    carol hash_field_length=97 uid=1001 gid=100
    bob hash_field_length=97 uid=1002 gid=200

Định dạng lưu trữ:

    name:salt$hash:uid:gid

Trong đó:

- Salt gồm 16 byte, biểu diễn bằng 32 ký tự hex.
- SHA-256 tạo hash 32 byte, biểu diễn bằng 64 ký tự hex.
- Trường salt$hash có tổng cộng 97 ký tự.
- Login và su sử dụng chung cơ chế xác thực.
- Không hỗ trợ xác thực bằng mật khẩu plaintext.

Kiểm tra filesystem image:

    if strings fs.img | grep -E 'root123|alice123|carol123|bob123'; then
        echo "FAIL: Phat hien mat khau plaintext"
    else
        echo "PASS: Khong tim thay mat khau plaintext mau"
    fi

Kết quả thực tế:

    PASS: Khong tim thay mat khau plaintext mau

Kết quả trên xác nhận không tìm thấy bốn mật khẩu
mẫu bằng công cụ strings trong fs.img đã kiểm tra.

## 10. Tổng hợp kết quả chạy thử

Ngày chạy thử: 06/12/2026.

| Nội dung | Kết quả |
|---|---|
| Khởi động xv6 | PASS |
| Chmod và phân quyền | 10/10 PASS |
| Root vượt quyền và chown | 8/8 PASS |
| Kiểm tra độ dài trường mật khẩu băm | PASS |
| Kiểm tra mật khẩu mẫu trong fs.img | PASS |

Tổng cộng 18/18 trường hợp demo phân quyền đạt yêu cầu.

Kết quả này chỉ phản ánh các trường hợp demo đã chạy,
không thay thế báo cáo kiểm thử hồi quy toàn hệ thống.

Kịch bản sử dụng đường dẫn tương đối cho testfile.
Sự cố đường dẫn tuyệt đối trong lần chạy trước chưa
được xác định nguyên nhân.

## 11. Kiểm thử tích hợp

Lệnh kiểm thử trên host:

    make test

Cần chạy trước buổi demo và trình bày kết quả đã có
để bảo đảm thời lượng 10 phút.

Tại phiên bản triển khai UGP-42, kết quả make test
là 14 nhóm PASS và 0 FAIL.

Kết quả hồi quy cuối của UGP-48 cần được đối chiếu
với phiên bản main cuối cùng trước khi trình bày.

Không sử dụng kết quả cũ để khẳng định toàn bộ
kiểm thử trên phiên bản mới đã PASS.

## 12. Tổng hợp minh chứng

### 12.1. Minh chứng W05

- [Login](../../W05/evidence/test%20login.png)
- [Whoami](../../W05/evidence/thu-whoami.png)
- [UID/GID](../../W05/evidence/thu-id.png)
- [Su](../../W05/evidence/su-pass.png)
- [Chmod và chown](../../W05/evidence/nguyen-chmod-chown-test1.png)

### 12.2. Minh chứng W06

- [Kiểm tra login](../../W06/evidence/thu-ugp37-login.png)
- [Su và định danh](../../W06/evidence/su-identity.png)
- [Chmod và chown](../../W06/evidence/thu-ugp36-chmod-chown.png)
- [Từ chối truy cập](../../W06/evidence/thu-ugp36-user-denied.png)
- [Root vượt quyền](../../W06/evidence/thu-ugp36-afterfix.png)
- [Kiểm thử quyền](../../W06/evidence/thu-ugp36-accesstest.png)
- [Persistence](../../W06/evidence/persistence-reboot-pass.png)
- [Crash recovery](../../W06/evidence/crash-recovery-pass.png)

### 12.3. Minh chứng W07

- [Demo phân quyền tích hợp](../../W07/evidence/thu-ugp46-permission-demo.png)
- [Demo mật khẩu băm](../../W07/evidence/thu-ugp46-hashed-passwd.png)
- [Log kiểm thử hiện có](../../W07/evidence/regression-test-quick.log)

Các minh chứng từ những tuần trước được giữ nguyên
và sử dụng làm tài liệu dự phòng.

## 13. Phương án dự phòng

Đã sao lưu kernel và filesystem sau khi chạy thử:

    ~/ugp46-backup/kernel
    ~/ugp46-backup/fs.img
    ~/ugp46-backup/commit.txt

Các file dự phòng được lưu ngoài repository.

Nếu demo trực tiếp gặp sự cố, sử dụng ảnh minh chứng
và kết quả chạy thử để trình bày.

Cần kiểm tra khả năng khởi động từ bản sao lưu
trước buổi demo chính thức.
