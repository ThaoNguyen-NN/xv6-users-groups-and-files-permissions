# UGP-41 – Thiết kế lưu trữ mật khẩu

## 1. Tổng quan

### 1.1. Hiện trạng
Hệ thống xv6 hiện tại lưu thông tin tài khoản trong file `/etc/passwd` theo định dạng:

```text
name:password:uid:gid
```

Trong đó, mật khẩu được lưu dưới dạng văn bản thuần (plaintext).

Các chương trình `login` và `su` sử dụng thông tin trong `/etc/passwd` để xác thực người dùng thông qua hàm `pwd_authenticate()` trong `user/pwd.c`.

Việc lưu mật khẩu dưới dạng plaintext có hạn chế:

- Người có quyền đọc `/etc/passwd` có thể biết trực tiếp mật khẩu của các tài khoản.
- Mật khẩu xuất hiện trực tiếp trong filesystem image `fs.img`.
- Không có cơ chế bảo vệ mật khẩu khi dữ liệu tài khoản bị đọc trái phép.

### 1.2. Mục tiêu
UGP-41 đề xuất thay thế cơ chế lưu mật khẩu plaintext bằng cơ chế băm mật khẩu sử dụng SHA-256 kết hợp salt.
Các mục tiêu chính:

- Không lưu mật khẩu plaintext trong `/etc/passwd` của xv6.
- Sử dụng salt riêng cho từng tài khoản.
- Dùng chung thuật toán băm giữa môi trường host và xv6.
- Thống nhất cơ chế xác thực của `login` và `su`.
- Quy định rõ độ dài và cách xử lý mật khẩu đầu vào.
- Giữ nguyên thông tin username, UID và GID.
- Không ảnh hưởng đến cơ chế phân quyền và quản lý danh tính hiện tại.
- Đảm bảo các chức năng hiện có tiếp tục hoạt động sau khi tích hợp.

## 2. Phạm vi thực hiện

### 2.1. Nội dung thực hiện

- Xây dựng thuật toán SHA-256 bằng ngôn ngữ C.
- Sinh salt ngẫu nhiên cho từng tài khoản trên host.
- Xây dựng công cụ tạo file `etc/passwd` chứa mật khẩu đã băm.
- Cập nhật cơ chế xác thực trong `user/pwd.c`.
- Cập nhật cách nhập và kiểm tra mật khẩu trong `login` và `su`.
- Cập nhật Makefile để tạo dữ liệu mật khẩu trước khi xây dựng `fs.img`.
- Cập nhật các chương trình kiểm thử liên quan đến mật khẩu.
- Kiểm tra việc lưu trữ mật khẩu trong filesystem image.

### 2.2. Nội dung không thực hiện

- Không thay đổi cấu trúc `struct proc`.
- Không thay đổi cấu trúc inode.
- Không bổ sung system call mới.
- Không thay đổi thuật toán phân quyền Owner – Group – Others.
- Không thay đổi cơ chế setuid khi thực thi chương trình.
- Không xây dựng chức năng đổi mật khẩu bằng lệnh `passwd`.
- Không xây dựng cơ chế quản lý tài khoản động.
- Không triển khai `/etc/shadow`.
- Không triển khai cơ chế khóa tài khoản sau nhiều lần đăng nhập thất bại.
- Không xử lý việc ẩn ký tự mật khẩu trên console trong phạm vi UGP-41.

Toàn bộ cơ chế băm và xác thực được thực hiện tại user space và môi trường host, không yêu cầu thay đổi kernel.

---

## 3. Lựa chọn thuật toán băm

### 3.1. Thuật toán SHA-256

SHA-256 là hàm băm mật mã thuộc họ SHA-2, có khả năng tạo giá trị băm kích thước cố định 256 bit từ dữ liệu đầu vào.

Đặc điểm:

- Kết quả băm có kích thước 32 byte.
- Khi biểu diễn dưới dạng hexadecimal, kết quả gồm 64 ký tự.
- Cùng dữ liệu đầu vào sẽ tạo cùng giá trị băm.
- Không có cơ chế giải mã trực tiếp để khôi phục dữ liệu đầu vào.
- Có thể triển khai bằng ngôn ngữ C mà không cần thư viện mật mã bên ngoài.

SHA-256 được lựa chọn vì phù hợp với phạm vi đồ án và môi trường xv6 có số lượng thư viện hạn chế.

### 3.2. Salt

Salt là chuỗi byte ngẫu nhiên được kết hợp với mật khẩu trước khi thực hiện băm.

Mỗi tài khoản sử dụng một salt riêng.

Việc sử dụng salt giúp:

- Hai tài khoản có cùng mật khẩu tạo ra các giá trị băm khác nhau khi sử dụng salt khác nhau.
- Hạn chế hiệu quả của bảng tra cứu giá trị băm được tính trước.
- Hạn chế khả năng tái sử dụng kết quả tính toán giữa nhiều tài khoản.

Salt không phải thông tin bí mật và được lưu cùng giá trị băm trong `/etc/passwd`.

### 3.3. Công thức băm

Công thức sử dụng trong UGP-41:

```text
hash = SHA256(salt_bytes || password_bytes)
```

Trong đó:

- `salt_bytes`: 16 byte salt ban đầu.
- `password_bytes`: các byte của mật khẩu hợp lệ.
- `||`: phép nối hai chuỗi byte.
- `hash`: kết quả SHA-256 gồm 32 byte.

Salt phải được giải mã từ hexadecimal về dạng byte trước khi thực hiện xác thực.

Không sử dụng trực tiếp chuỗi hexadecimal của salt làm dữ liệu đầu vào cho SHA-256.

### 3.4. Thông số kỹ thuật

| Thành phần                 | Giá trị  |
| -------------------------- | -------- |
| Thuật toán                 | SHA-256  |
| Kích thước salt            | 16 byte  |
| Salt dạng hexadecimal      | 32 ký tự |
| Kích thước hash            | 32 byte  |
| Hash dạng hexadecimal      | 64 ký tự |
| Ký tự phân cách            | `$`      |
| Độ dài trường salt và hash | 97 ký tự |
| Độ dài mật khẩu tối thiểu  | 1 byte   |
| Độ dài mật khẩu tối đa     | 255 byte |

---

## 4. Quy định về mật khẩu đầu vào

### 4.1. Giới hạn độ dài mật khẩu

Mật khẩu hợp lệ phải có độ dài từ 1 đến 255 byte.

Hệ thống hiện tại sử dụng hằng số:

```c
#define PWD_PASS_MAX 256
```

Bộ đệm có kích thước 256 byte, bao gồm:

- Tối đa 255 byte chứa nội dung mật khẩu.
- 1 byte dành cho ký tự kết thúc chuỗi `\0`.

Độ dài được tính theo số byte, không phải số ký tự Unicode.

Đối với mật khẩu sử dụng ký tự ASCII, giới hạn tương ứng là 255 ký tự.

Độ dài mật khẩu được kiểm tra trước khi thực hiện băm hoặc xác thực.

### 4.2. Mật khẩu rỗng

Không cho phép sử dụng mật khẩu rỗng.

Nếu người dùng chỉ nhấn Enter mà không nhập nội dung:

- Mật khẩu được xác định có độ dài bằng 0.
- Hệ thống từ chối xác thực.
- Không thực hiện băm mật khẩu.
- Không thay đổi UID hoặc GID của tiến trình.

Hàm `pwd_authenticate()` trả về `-1` khi nhận mật khẩu rỗng hoặc con trỏ mật khẩu không hợp lệ.

Công cụ tạo mật khẩu băm trên host cũng phải từ chối tài khoản có mật khẩu rỗng.

### 4.3. Mật khẩu vượt quá giới hạn

Nếu người dùng nhập mật khẩu dài hơn 255 byte, hệ thống phải:

1. Đánh dấu dữ liệu nhập không hợp lệ.
2. Từ chối toàn bộ mật khẩu vừa nhập.
3. Không tự động cắt ngắn mật khẩu xuống 255 byte.
4. Đọc bỏ phần dữ liệu còn lại cho đến hết dòng nhập.
5. Không thực hiện băm hoặc xác thực mật khẩu vượt giới hạn.
6. Thông báo lỗi cho người dùng.

Đối với `login`, hệ thống tiếp tục vòng lặp đăng nhập và cho phép người dùng nhập lại.

Đối với `su`, lần xác thực hiện tại thất bại và chương trình kết thúc mà không tạo shell mới hoặc thay đổi danh tính người dùng.

Việc đọc bỏ phần dữ liệu còn lại nhằm tránh trường hợp dữ liệu thừa bị sử dụng làm đầu vào cho lần đăng nhập tiếp theo.

Ví dụ:

- Mật khẩu đúng có độ dài 255 byte.
- Người dùng nhập mật khẩu đúng nhưng thêm một ký tự ở cuối.
- Tổng độ dài là 256 byte.
- Hệ thống phải từ chối xác thực, không được cắt ký tự cuối để tạo thành mật khẩu đúng.

Công cụ tạo mật khẩu băm trên host phải báo lỗi và dừng quá trình tạo file nếu phát hiện mật khẩu vượt quá giới hạn.

### 4.4. Xử lý ký tự xuống dòng

Ký tự xuống dòng `\n` sinh ra khi người dùng nhấn Enter không được tính vào mật khẩu.

Quy định:

- `\n` được sử dụng để xác định kết thúc dòng nhập.
- `\r` hoặc cặp `\r\n` dùng làm dấu kết thúc dòng cũng không được đưa vào mật khẩu.
- Ký tự kết thúc chuỗi `\0` không được tính vào độ dài mật khẩu.
- Không đưa các ký tự kết thúc dòng hoặc kết thúc chuỗi vào dữ liệu băm.
- Không tự động loại bỏ khoảng trắng ở đầu hoặc cuối mật khẩu.
- Không tự động chuyển đổi chữ hoa thành chữ thường.

Ví dụ, người dùng nhập:

```text
alice123
```

Sau đó nhấn Enter.

Dữ liệu thực tế được sử dụng để băm là 8 byte của chuỗi `alice123`, không bao gồm `\n` hoặc `\0`.

### 4.5. Cơ chế đọc mật khẩu

Xây dựng hàm đọc mật khẩu dùng chung cho `login` và `su`.

Hàm đọc phải có khả năng:

- Đọc dữ liệu cho đến khi gặp ký tự kết thúc dòng.
- Lưu tối đa 255 byte mật khẩu.
- Phát hiện trường hợp có byte mật khẩu thứ 256.
- Phân biệt mật khẩu dài đúng 255 byte với mật khẩu vượt giới hạn.
- Đọc bỏ dữ liệu thừa đến hết dòng.
- Từ chối mật khẩu rỗng.
- Từ chối dữ liệu chứa byte NUL bên trong mật khẩu.
- Xử lý lỗi đọc hoặc EOF trước khi hoàn tất dòng nhập.
- Kết thúc chuỗi hợp lệ bằng `\0`.

Không sử dụng cách đọc làm mất dữ liệu mà không phát hiện được mật khẩu vượt giới hạn.

Có thể triển khai hàm đọc dựa trên `read()` để kiểm soát chính xác số byte và trạng thái kết thúc dòng.

### 4.6. Quy tắc đối với file dữ liệu trên host

File `etc/passwd.in` sử dụng dấu `:` để phân cách các trường.

Do đó, mật khẩu được khai báo trong file này không được chứa:

- Dấu hai chấm `:`.
- Ký tự xuống dòng `\n`.
- Ký tự carriage return `\r`.
- Byte NUL `\0`.

Đây là giới hạn của định dạng file dữ liệu đầu vào, không phải giới hạn của thuật toán SHA-256.

Công cụ host phải kiểm tra độ dài mật khẩu và định dạng dữ liệu trước khi tạo hash.

### 4.7. Bảng tổng hợp quy định

| Trường hợp                         | Cách xử lý                       |
| ---------------------------------- | -------------------------------- |
| Mật khẩu rỗng                      | Từ chối                          |
| Mật khẩu từ 1 đến 255 byte         | Tiếp tục xác thực                |
| Mật khẩu từ 256 byte trở lên       | Từ chối toàn bộ                  |
| Mật khẩu vượt giới hạn             | Không cắt ngắn, đọc bỏ phần thừa |
| Ký tự Enter `\n`                   | Không tính vào mật khẩu          |
| Dấu kết thúc dòng `\r` hoặc `\r\n` | Không tính vào mật khẩu          |
| Ký tự kết thúc chuỗi `\0`          | Không đưa vào dữ liệu băm        |
| Byte NUL bên trong mật khẩu        | Từ chối                          |
| Khoảng trắng đầu hoặc cuối         | Giữ nguyên                       |
| Chữ hoa và chữ thường              | Phân biệt                        |
| Lỗi đọc hoặc EOF giữa dòng         | Từ chối xác thực                 |

Các quy định này được áp dụng thống nhất cho `login`, `su` khi yêu cầu mật khẩu, `pwd_authenticate()` và công cụ tạo mật khẩu băm trên host.

---

## 5. Thiết kế định dạng lưu trữ

### 5.1. Định dạng hiện tại

```text
name:password:uid:gid
```

Trường `password` chứa mật khẩu plaintext.

### 5.2. Định dạng đề xuất

```text
name:salt$hash:uid:gid
```

Trong đó:

- `name`: tên tài khoản.
- `salt`: salt biểu diễn bằng 32 ký tự hexadecimal.
- `hash`: kết quả SHA-256 biểu diễn bằng 64 ký tự hexadecimal.
- `uid`: định danh người dùng.
- `gid`: định danh nhóm.

Ví dụ minh họa cấu trúc:

```text
alice:<32-hex-salt>$<64-hex-hash>:1000:100
```

Các chuỗi trong dấu ngoặc nhọn chỉ là ký hiệu minh họa, không phải giá trị salt và hash thực tế.

### 5.3. Lý do sử dụng ký tự `$`

Hệ thống hiện tại sử dụng dấu `:` để phân cách bốn trường thông tin tài khoản.

Sử dụng `$` để phân cách salt và hash giúp:

- Giữ nguyên cấu trúc bốn trường.
- Không ảnh hưởng đến cơ chế phân tích username, UID và GID.
- Hạn chế thay đổi trong các hàm tra cứu tài khoản.

### 5.4. Kiểm tra định dạng

Trường mật khẩu đã băm phải đáp ứng các điều kiện:

- Tổng độ dài đúng 97 ký tự.
- Salt có đúng 32 ký tự hexadecimal.
- Hash có đúng 64 ký tự hexadecimal.
- Có đúng một ký tự `$` tại vị trí phân cách.
- Chỉ sử dụng hexadecimal chữ thường từ `0–9` và `a–f`.
- Không chứa dữ liệu thừa.

Nếu trường mật khẩu không đúng định dạng, hệ thống phải từ chối xác thực.

Không hỗ trợ xác thực dự phòng bằng mật khẩu plaintext.

### 5.5. Cấu trúc dữ liệu

Giữ nguyên cấu trúc `struct passwd`:

```c
#define PWD_NAME_MAX 32
#define PWD_PASS_MAX 256

struct passwd {
  char pw_name[PWD_NAME_MAX];
  char pw_passwd[PWD_PASS_MAX];
  int pw_uid;
  int pw_gid;
};
```

Trường `pw_passwd` được sử dụng để lưu chuỗi `salt$hash` thay cho mật khẩu plaintext.

Chuỗi `salt$hash` có độ dài 97 ký tự, cần 98 byte khi tính cả ký tự kết thúc chuỗi `\0`.

Do đó, bộ đệm 256 byte hiện tại đủ để lưu dữ liệu mới.

Bộ đệm đọc dòng trong `pwd.c` có kích thước 512 byte, đủ cho một bản ghi hợp lệ theo định dạng mới.

Không cần thay đổi kích thước cấu trúc `struct passwd`.

---

## 6. Thiết kế module SHA-256 dùng chung

### 6.1. Yêu cầu

Thuật toán SHA-256 được triển khai bằng C và sử dụng chung giữa:

- Công cụ tạo mật khẩu băm trên host.
- Chương trình xác thực trong xv6.

Không sử dụng hai phiên bản thuật toán độc lập để tránh sai khác kết quả băm.

Module không phụ thuộc vào system call của xv6 hoặc thư viện mật mã bên ngoài.

### 6.2. Cấu trúc file đề xuất

```text
common/
  sha256.c
  sha256.h
```

Trong đó:

- `sha256.h`: khai báo cấu trúc dữ liệu, hằng số và các hàm.
- `sha256.c`: triển khai thuật toán SHA-256.

### 6.3. API đề xuất

```c
void sha256_init(SHA256_CTX *ctx);

void sha256_update(
    SHA256_CTX *ctx,
    const unsigned char *data,
    unsigned int len
);

void sha256_final(
    SHA256_CTX *ctx,
    unsigned char hash[32]
);
```

Quy trình tính hash mật khẩu:

```text
sha256_init()
      |
      v
sha256_update(salt_bytes, 16)
      |
      v
sha256_update(password_bytes, password_length)
      |
      v
sha256_final()
      |
      v
32-byte hash
```

Các hàm chuyển đổi hexadecimal cũng cần được triển khai thống nhất để đảm bảo host và xv6 sử dụng cùng cách biểu diễn dữ liệu.

### 6.4. Yêu cầu kiểm thử thuật toán

Trước khi tích hợp vào hệ thống xác thực, module SHA-256 phải được kiểm tra bằng các test vector chuẩn.

Ví dụ:

SHA-256 của chuỗi `abc`:

```text
ba7816bf8f01cfea414140de5dae2223
b00361a396177a9cb410ff61f20015ad
```

Hai dòng trên ghép lại thành một chuỗi hexadecimal 64 ký tự.

Ngoài ra, cần kiểm tra:

- Dữ liệu đầu vào rỗng ở cấp thuật toán SHA-256.
- Dữ liệu có độ dài 55, 56, 63, 64 và 65 byte.
- Dữ liệu được cập nhật qua nhiều lần gọi `sha256_update()`.
- Mật khẩu có độ dài tối đa kết hợp với salt.
- Kết quả băm giữa host và xv6 phải giống nhau khi sử dụng cùng dữ liệu.

Việc kiểm tra dữ liệu rỗng ở cấp thuật toán không đồng nghĩa với việc cho phép mật khẩu rỗng trong hệ thống xác thực.

---

## 7. Thiết kế tạo mật khẩu băm trên host

### 7.1. File dữ liệu đầu vào

Sử dụng file:

```text
etc/passwd.in
```

File chứa thông tin tài khoản mẫu phục vụ quá trình xây dựng filesystem image.

```text
root:root123:0:0
alice:alice123:1000:100
carol:carol123:1001:100
bob:bob123:1002:200
```

Các mật khẩu trên chỉ là mật khẩu mẫu của đồ án, không sử dụng cho hệ thống thực tế.

File `etc/passwd.in` chỉ tồn tại trong môi trường host và không được đưa vào `fs.img`.

### 7.2. Công cụ tạo dữ liệu

Xây dựng chương trình:

```text
tools/genpasswd.c
```

Chương trình thực hiện:

1. Mở file `etc/passwd.in`.
2. Đọc từng bản ghi tài khoản.
3. Kiểm tra định dạng bản ghi.
4. Kiểm tra username, UID và GID.
5. Kiểm tra mật khẩu theo quy định tại mục 4.
6. Sinh salt ngẫu nhiên 16 byte.
7. Tính SHA-256 từ salt và mật khẩu.
8. Chuyển salt và hash sang hexadecimal.
9. Ghi bản ghi theo định dạng mới.
10. Tạo file `etc/passwd` hoàn chỉnh.

### 7.3. Sinh salt

Salt được sinh trên host bằng nguồn ngẫu nhiên:

```text
/dev/urandom
```

Mỗi tài khoản nhận một salt riêng gồm 16 byte.

Yêu cầu:

- Không sử dụng salt cố định cho toàn bộ tài khoản.
- Không sử dụng username hoặc UID làm salt.
- Không sử dụng thời gian hệ thống làm nguồn ngẫu nhiên duy nhất.
- Phải đọc đủ 16 byte từ nguồn ngẫu nhiên.
- Nếu không thể sinh salt hợp lệ, chương trình phải báo lỗi và dừng.

Salt được tạo khi sinh lại file `etc/passwd`, không được tạo lại trong mỗi lần đăng nhập.

### 7.4. Xử lý lỗi

Công cụ host phải từ chối dữ liệu nếu:

- File đầu vào không tồn tại.
- Bản ghi không có đúng bốn trường.
- Username không hợp lệ hoặc vượt giới hạn.
- UID hoặc GID không hợp lệ.
- Mật khẩu rỗng.
- Mật khẩu vượt quá 255 byte.
- Bản ghi chứa dữ liệu không hợp lệ.
- Không thể sinh salt.
- Không thể ghi file kết quả.

Khi xảy ra lỗi:

- Trả về mã lỗi khác 0.
- Không tiếp tục xây dựng filesystem image bằng dữ liệu không hợp lệ.
- Không in mật khẩu plaintext trong thông báo lỗi.
- Không để lại file `etc/passwd` mới chỉ được ghi một phần.

Có thể sử dụng file tạm và chỉ thay thế `etc/passwd` sau khi toàn bộ dữ liệu được tạo thành công.

---

## 8. Thiết kế cơ chế xác thực trong xv6

### 8.1. Hàm xác thực dùng chung

Giữ nguyên vai trò của hàm:

```c
int pwd_authenticate(
    const char *name,
    const char *password
);
```

Quy ước giá trị trả về:

- `0`: xác thực thành công.
- `-1`: xác thực thất bại.

Cả `login` và `su` sử dụng hàm này để xác thực mật khẩu.

### 8.2. Quy trình xác thực

Bước 1: Kiểm tra username và mật khẩu đầu vào.

Bước 2: Kiểm tra độ dài mật khẩu nằm trong khoảng từ 1 đến 255 byte.

Bước 3: Sử dụng `getpwnam()` để tìm thông tin tài khoản.

Bước 4: Nếu tài khoản không tồn tại, trả về `-1`.

Bước 5: Lấy trường `pw_passwd` chứa `salt$hash`.

Bước 6: Kiểm tra định dạng trường mật khẩu đã băm.

Bước 7: Tách salt và hash.

Bước 8: Giải mã salt hexadecimal thành 16 byte.

Bước 9: Tính giá trị SHA-256 từ salt và mật khẩu người dùng vừa nhập.

Bước 10: So sánh giá trị hash tính được với hash lưu trong `/etc/passwd`.

Bước 11: Trả về kết quả xác thực.

### 8.3. Sơ đồ xác thực

```text
Người dùng nhập mật khẩu
           |
           v
Kiểm tra dữ liệu đầu vào
           |
           v
    Mật khẩu hợp lệ?
       /         \
     Không        Có
       |           |
       v           v
    Từ chối    Tìm tài khoản
                   |
                   v
            Tài khoản tồn tại?
               /         \
             Không        Có
               |           |
               v           v
            Từ chối   Đọc salt$hash
                           |
                           v
                    Kiểm tra định dạng
                           |
                           v
                    Tính SHA-256
                           |
                           v
                      So sánh hash
                       /        \
                    Khác        Giống
                      |           |
                      v           v
                   Thất bại   Thành công
```

### 8.4. So sánh giá trị băm

Giá trị hash được lưu trong `/etc/passwd` phải được giải mã về dạng 32 byte hoặc được so sánh với kết quả hexadecimal có cùng định dạng.

Ưu tiên triển khai phép so sánh trên toàn bộ 32 byte hash, không kết thúc ngay tại byte khác nhau đầu tiên.

Chỉ trả về thành công khi toàn bộ giá trị hash trùng khớp.

### 8.5. Xử lý dữ liệu không hợp lệ

Hàm `pwd_authenticate()` trả về `-1` trong các trường hợp:

- Username không hợp lệ.
- Mật khẩu rỗng.
- Mật khẩu vượt quá giới hạn.
- Tài khoản không tồn tại.
- Không đọc được `/etc/passwd`.
- Trường mật khẩu không đúng định dạng.
- Salt hoặc hash chứa ký tự không hợp lệ.
- Giá trị hash không khớp.

Không cho phép xác thực bằng cách so sánh mật khẩu nhập với trường plaintext cũ.

---

## 9. Tích hợp với login và su

### 9.1. Chương trình login

File liên quan:

```text
user/login.c
```

Quy trình:

1. Yêu cầu người dùng nhập username.
2. Yêu cầu nhập mật khẩu.
3. Đọc và kiểm tra mật khẩu theo quy định tại mục 4.
4. Gọi `pwd_authenticate()`.
5. Nếu xác thực thất bại, thông báo lỗi và cho phép đăng nhập lại.
6. Nếu xác thực thành công, lấy UID và GID của tài khoản.
7. Thiết lập danh tính tiến trình.
8. Khởi chạy shell.

Khi thay đổi danh tính, phải thực hiện `setgid()` trước `setuid()` theo cơ chế hiện tại.

Không được thay đổi UID hoặc GID trước khi xác thực thành công.

Nếu người dùng thoát shell, hệ thống tiếp tục quay về màn hình đăng nhập theo cơ chế hiện tại.

### 9.2. Chương trình su

File liên quan:

```text
user/su.c
```

Đối với người dùng thông thường:

1. Xác định tài khoản đích.
2. Yêu cầu nhập mật khẩu của tài khoản đích.
3. Kiểm tra dữ liệu đầu vào.
4. Gọi `pwd_authenticate()`.
5. Chỉ chuyển danh tính khi xác thực thành công.
6. Nếu xác thực thất bại, kết thúc chương trình mà không tạo shell mới.

### 9.3. Ngoại lệ đối với root

Giữ nguyên cơ chế root có thể sử dụng `su` để chuyển sang tài khoản khác mà không cần nhập mật khẩu.

Việc xác định root phải dựa trên real UID:

```c
getruid() == 0
```

Không sử dụng effective UID bằng 0 làm điều kiện duy nhất để bỏ qua xác thực vì chương trình `su` có thể được thực thi với quyền setuid-root.

Ngoại lệ này chỉ áp dụng cho `su`, không áp dụng cho quá trình đăng nhập bằng `login`.

Root đăng nhập qua `login` vẫn phải cung cấp mật khẩu hợp lệ.

### 9.4. Bảo toàn danh tính

UGP-41 chỉ thay đổi cơ chế xác thực mật khẩu.

Không thay đổi quy tắc quản lý:

- UID.
- GID.
- Real UID.
- Setuid.
- Kế thừa danh tính qua `fork()` và `exec()`.

Nếu xác thực thất bại, không được làm thay đổi danh tính của shell gọi chương trình.

---

## 10. Tích hợp với Makefile và filesystem image

### 10.1. Quy trình xây dựng

Quy trình đề xuất:

```text
etc/passwd.in
       |
       v
tools/genpasswd
       |
       v
etc/passwd
       |
       v
mkfs
       |
       v
fs.img
       |
       v
/etc/passwd trong xv6
```

### 10.2. Thay đổi Makefile

Makefile cần được cập nhật để:

- Biên dịch module SHA-256 cho môi trường host.
- Biên dịch công cụ `tools/genpasswd`.
- Tạo file `etc/passwd` từ `etc/passwd.in`.
- Đảm bảo file `etc/passwd` được tạo trước khi chạy `mkfs`.
- Liên kết module SHA-256 với các chương trình xv6 sử dụng cơ chế xác thực.
- Xây dựng lại file mật khẩu khi dữ liệu đầu vào hoặc mã nguồn liên quan thay đổi.
- Dừng quá trình build nếu công cụ tạo mật khẩu trả về lỗi.

### 10.3. Tích hợp với mkfs

Giữ nguyên đường dẫn file đầu vào:

```text
etc/passwd
```

Điều này giúp tương thích với cơ chế hiện tại của `mkfs` khi đưa file vào filesystem image.

File trong xv6 vẫn có đường dẫn:

```text
/etc/passwd
```

Metadata được giữ nguyên:

| Đối tượng     | Mode | UID | GID |
| ------------- | ---- | --- | --- |
| `/etc`        | 0755 | 0   | 0   |
| `/etc/passwd` | 0644 | 0   | 0   |

Không đưa file `etc/passwd.in` vào filesystem image.

Không đưa công cụ host `genpasswd` vào filesystem image.

### 10.4. Quản lý file được sinh tự động

File `etc/passwd` chứa salt và hash được tạo tự động trong quá trình build.

Cần:

- Chuyển dữ liệu tài khoản mẫu sang `etc/passwd.in`.
- Ngừng theo dõi file `etc/passwd` cũ bằng Git.
- Bổ sung file được sinh tự động vào `.gitignore`.
- Cập nhật `make clean` để xóa các sản phẩm build liên quan.

Không xóa file `etc/passwd.in` khi thực hiện `make clean`.

### 10.5. Chuyển đổi filesystem image cũ

Filesystem image được tạo trước UGP-41 vẫn có thể chứa mật khẩu plaintext.

Do hệ thống không hỗ trợ xác thực dự phòng bằng plaintext, cần xây dựng lại `fs.img` khi chuyển sang cơ chế mới lần đầu.

Trước khi xây dựng lại, cần sao lưu dữ liệu cần thiết vì việc tạo lại filesystem image sẽ làm mất các dữ liệu chỉ tồn tại trong image cũ.

Sau khi chuyển đổi thành công, việc khởi động lại QEMU với cùng `fs.img` không được làm thay đổi salt hoặc hash đã lưu.

---

## 11. Danh sách file dự kiến thay đổi

| File                              | Nội dung                                        |
| --------------------------------- | ----------------------------------------------- |
| `common/sha256.h`                 | Khai báo API SHA-256                            |
| `common/sha256.c`                 | Triển khai SHA-256 dùng chung                   |
| `tools/genpasswd.c`               | Tạo dữ liệu mật khẩu băm trên host              |
| `etc/passwd.in`                   | Dữ liệu tài khoản mẫu                           |
| `etc/passwd`                      | File được sinh tự động                          |
| `user/pwd.h`                      | Khai báo hằng số và API liên quan               |
| `user/pwd.c`                      | Kiểm tra đầu vào, đọc mật khẩu và xác thực hash |
| `user/login.c`                    | Tích hợp cơ chế đọc mật khẩu hợp lệ             |
| `user/su.c`                       | Tích hợp cơ chế đọc mật khẩu hợp lệ             |
| `user/pwdtest.c`                  | Cập nhật kiểm thử xác thực                      |
| `tests/sha256test.c`              | Kiểm thử thuật toán SHA-256                     |
| `Makefile`                        | Tích hợp quá trình build                        |
| `.gitignore`                      | Bỏ qua file được sinh tự động                   |
| `docs/design/hashed-passwords.md` | Tài liệu thiết kế UGP-41                        |

Không dự kiến thay đổi các file trong thư mục `kernel/`.

Tên và vị trí module mới có thể được điều chỉnh trong quá trình triển khai để phù hợp với cấu trúc repository.

---

## 12. Kế hoạch kiểm thử

### 12.1. Kiểm thử thuật toán SHA-256

| Mã    | Nội dung                       | Kết quả mong đợi       |
| ----- | ------------------------------ | ---------------------- |
| SHA01 | Băm chuỗi rỗng                 | Khớp test vector chuẩn |
| SHA02 | Băm chuỗi `abc`                | Khớp test vector chuẩn |
| SHA03 | Băm dữ liệu qua nhiều block    | Kết quả chính xác      |
| SHA04 | Cùng mật khẩu và cùng salt     | Cùng giá trị hash      |
| SHA05 | Cùng mật khẩu và khác salt     | Hash khác nhau         |
| SHA06 | Cùng dữ liệu trên host và xv6  | Kết quả giống nhau     |
| SHA07 | Dữ liệu tại các giới hạn block | Kết quả chính xác      |

### 12.2. Kiểm thử giới hạn mật khẩu

| Mã   | Nội dung                                    | Kết quả mong đợi                     |
| ---- | ------------------------------------------- | ------------------------------------ |
| PW01 | Mật khẩu rỗng                               | Từ chối                              |
| PW02 | Mật khẩu hợp lệ dài 1 byte                  | Xác thực thành công nếu khớp         |
| PW03 | Mật khẩu hợp lệ dài 255 byte                | Xác thực thành công nếu khớp         |
| PW04 | Mật khẩu dài 256 byte                       | Từ chối                              |
| PW05 | Mật khẩu dài hơn 256 byte                   | Từ chối toàn bộ                      |
| PW06 | Mật khẩu đúng rồi nhấn Enter                | Xác thực thành công                  |
| PW07 | Mật khẩu quá dài, sau đó nhập lại đúng      | Lần đầu thất bại, lần sau thành công |
| PW08 | Mật khẩu chứa khoảng trắng đầu hoặc cuối    | Giữ nguyên khoảng trắng              |
| PW09 | Host nhận mật khẩu rỗng                     | Báo lỗi                              |
| PW10 | Host nhận mật khẩu quá dài                  | Báo lỗi                              |
| PW11 | Mật khẩu đúng 255 byte kèm thêm một byte    | Từ chối, không cắt ngắn              |
| PW12 | Mật khẩu chứa byte NUL bên trong            | Từ chối                              |
| PW13 | Dữ liệu kết thúc bằng CRLF                  | Không đưa CRLF vào hash              |
| PW14 | Mật khẩu khác nhau về chữ hoa và chữ thường | Phân biệt chính xác                  |
| PW15 | Lỗi đọc hoặc EOF giữa dòng                  | Từ chối                              |

Các ca kiểm thử tại giới hạn 1 byte và 255 byte cần sử dụng tài khoản hoặc dữ liệu kiểm thử có mật khẩu tương ứng.

Không thay đổi mật khẩu của các tài khoản mẫu chỉ để phục vụ các ca kiểm thử này.

### 12.3. Kiểm thử login

| Mã   | Nội dung                   | Kết quả mong đợi          |
| ---- | -------------------------- | ------------------------- |
| LG01 | Root nhập mật khẩu đúng    | Đăng nhập thành công      |
| LG02 | Alice nhập mật khẩu đúng   | Đăng nhập thành công      |
| LG03 | Carol nhập mật khẩu đúng   | Đăng nhập thành công      |
| LG04 | Bob nhập mật khẩu đúng     | Đăng nhập thành công      |
| LG05 | Nhập mật khẩu sai          | Từ chối                   |
| LG06 | Username không tồn tại     | Từ chối                   |
| LG07 | Mật khẩu rỗng              | Từ chối                   |
| LG08 | Mật khẩu vượt giới hạn     | Từ chối                   |
| LG09 | Nhập sai rồi nhập lại đúng | Đăng nhập thành công      |
| LG10 | Thoát shell                | Quay về màn hình login    |
| LG11 | Kiểm tra `whoami` và `id`  | Đúng username, UID và GID |

### 12.4. Kiểm thử su

| Mã   | Nội dung                                      | Kết quả mong đợi                   |
| ---- | --------------------------------------------- | ---------------------------------- |
| SU01 | User thường nhập đúng mật khẩu tài khoản đích | Chuyển tài khoản thành công        |
| SU02 | User thường nhập sai mật khẩu                 | Từ chối                            |
| SU03 | User thường nhập mật khẩu rỗng                | Từ chối                            |
| SU04 | User thường nhập mật khẩu vượt giới hạn       | Từ chối                            |
| SU05 | Root sử dụng su                               | Không yêu cầu mật khẩu             |
| SU06 | Tài khoản đích không tồn tại                  | Từ chối                            |
| SU07 | Thoát shell sau su                            | Quay về danh tính trước đó         |
| SU08 | Xác thực thất bại                             | Không thay đổi danh tính shell gọi |

### 12.5. Kiểm thử định dạng dữ liệu

| Mã   | Nội dung                               | Kết quả mong đợi      |
| ---- | -------------------------------------- | --------------------- |
| DB01 | Bản ghi salt$hash hợp lệ               | Đọc và xác thực được  |
| DB02 | Salt thiếu ký tự                       | Từ chối               |
| DB03 | Hash thiếu ký tự                       | Từ chối               |
| DB04 | Salt chứa ký tự không phải hexadecimal | Từ chối               |
| DB05 | Hash chứa ký tự không phải hexadecimal | Từ chối               |
| DB06 | Thiếu dấu `$`                          | Từ chối               |
| DB07 | Có nhiều dấu `$`                       | Từ chối               |
| DB08 | Bản ghi chứa mật khẩu plaintext        | Từ chối xác thực      |
| DB09 | Tra cứu username, UID, GID             | Hoạt động bình thường |
| DB10 | Bản ghi được đọc qua nhiều lần read    | Phân tích chính xác   |

### 12.6. Kiểm thử filesystem image

| Mã   | Nội dung                                         | Kết quả mong đợi                                        |
| ---- | ------------------------------------------------ | ------------------------------------------------------- |
| FS01 | Build `fs.img`                                   | Thành công                                              |
| FS02 | Đọc `/etc/passwd` trong xv6                      | Chỉ chứa salt và hash tại trường mật khẩu               |
| FS03 | Kiểm tra `etc/passwd.in` trong xv6               | Không tồn tại                                           |
| FS04 | Kiểm tra metadata `/etc/passwd`                  | UID 0, GID 0, mode 0644                                 |
| FS05 | Khởi động lại QEMU với cùng image                | Đăng nhập bình thường                                   |
| FS06 | So sánh salt và hash trước và sau reboot         | Không thay đổi                                          |
| FS07 | Quét filesystem image tìm mật khẩu mẫu plaintext | Không tìm thấy chuỗi mật khẩu mẫu được nhúng nguyên văn |
| FS08 | Dữ liệu host không hợp lệ                        | Build thất bại                                          |

### 12.7. Kiểm thử hồi quy

Sau khi hoàn thành tích hợp, cần chạy các bài kiểm thử liên quan:

- `pwdtest`.
- `usertests`.
- Các bài kiểm thử quản lý danh tính.
- Các bài kiểm thử phân quyền liên quan.
- Kiểm tra format và CI.

Mục tiêu là đảm bảo việc thay đổi cơ chế xác thực không làm ảnh hưởng đến các chức năng đã triển khai.

Kết quả kiểm thử hồi quy phải được thành viên phụ trách xác nhận trước khi merge.

---

## 13. Yêu cầu bảo mật và giới hạn

### 13.1. Không lưu mật khẩu plaintext trong filesystem image

Sau khi triển khai:

- `/etc/passwd` chỉ chứa salt và hash tại trường mật khẩu.
- `etc/passwd.in` không được đưa vào filesystem image.
- Không ghi mật khẩu plaintext vào file log.
- Không in mật khẩu plaintext trong thông báo lỗi.
- Không nhúng trực tiếp mật khẩu mẫu vào các chương trình được đưa vào `fs.img`.

Cần rà soát `user/pwdtest.c` vì các chuỗi mật khẩu mẫu hoặc dữ liệu fixture plaintext được khai báo trực tiếp trong mã nguồn có thể xuất hiện trong binary sau khi biên dịch.

Các chương trình kiểm thử được đưa vào filesystem image phải tránh nhúng nguyên văn mật khẩu mẫu. Có thể sử dụng dữ liệu kiểm thử riêng hoặc chuyển các bài kiểm thử cần plaintext cố định sang môi trường host.

Việc kiểm tra `/etc/passwd` là bắt buộc. Việc quét toàn bộ `fs.img` là bước kiểm tra bổ sung nhằm phát hiện chuỗi mật khẩu mẫu bị nhúng ngoài ý muốn.

### 13.2. Bảo vệ dữ liệu trong bộ nhớ

Mật khẩu plaintext chỉ được giữ trong bộ nhớ trong thời gian cần thiết để xác thực.

Sau khi xác thực:

- Xóa nội dung bộ đệm mật khẩu khi có thể.
- Không lưu mật khẩu plaintext trong biến toàn cục.
- Không truyền mật khẩu qua tham số dòng lệnh nếu không cần thiết.
- Không ghi mật khẩu vào file tạm trong xv6.

### 13.3. Giới hạn của SHA-256

SHA-256 là thuật toán băm nhanh, không phải thuật toán chuyên dụng để lưu trữ mật khẩu.

Salt giúp hạn chế việc sử dụng bảng tra cứu tính trước, nhưng không ngăn được hoàn toàn các cuộc tấn công dò mật khẩu.

Do `/etc/passwd` vẫn có mode 0644, người dùng có thể đọc salt và hash để thực hiện dò mật khẩu ngoại tuyến.

Các hệ thống thực tế thường sử dụng thuật toán chuyên dụng như:

- Argon2id.
- bcrypt.
- scrypt.
- PBKDF2.

UGP-41 sử dụng Salted SHA-256 vì phù hợp với phạm vi học tập, thời gian triển khai và môi trường xv6.

Không xem cơ chế này là giải pháp lưu trữ mật khẩu đạt tiêu chuẩn bảo mật của hệ thống production.

### 13.4. Giới hạn của môi trường console

Mật khẩu nhập từ console có thể vẫn được hiển thị trên màn hình do cơ chế echo hiện tại của xv6.

Việc ẩn mật khẩu không thuộc phạm vi UGP-41.

Do đó, UGP-41 cải thiện cách lưu trữ và xác thực mật khẩu, nhưng chưa giải quyết toàn bộ vấn đề bảo mật trong quá trình nhập mật khẩu.

### 13.5. Giới hạn của dữ liệu trên host

File `etc/passwd.in` vẫn chứa mật khẩu mẫu dưới dạng plaintext để phục vụ quá trình build.

Do đó:

- Chỉ sử dụng mật khẩu mẫu của đồ án.
- Không đưa mật khẩu thật vào file này.
- Không sử dụng mật khẩu cá nhân hoặc mật khẩu của hệ thống thực tế.

Yêu cầu không lưu plaintext được áp dụng cho filesystem image của xv6, không có nghĩa là toàn bộ repository không còn chứa mật khẩu mẫu.

### 14. Kết quả mong đợi

Sau khi hoàn thành, hệ thống xv6 có khả năng lưu trữ và xác thực mật khẩu bằng Salted SHA-256 thay cho cơ chế lưu mật khẩu plaintext.

Cơ chế mới đảm bảo:

- Mỗi tài khoản sử dụng salt riêng.
- Mật khẩu được kiểm tra hợp lệ trước khi băm.
- Mật khẩu rỗng và mật khẩu vượt giới hạn bị từ chối.
- Ký tự xuống dòng không được tính vào mật khẩu.
- Login và su sử dụng chung cơ chế xác thực.
- Thông tin tài khoản và cơ chế phân quyền hiện tại được giữ nguyên.
- Không yêu cầu thay đổi kernel.

