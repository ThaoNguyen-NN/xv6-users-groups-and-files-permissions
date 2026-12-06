# UGP-41 – Thiết kế mật khẩu băm

> Cập nhật UGP-49: Các mục 1–12 trình bày thiết kế ban đầu của UGP-41. Mục 13 đối chiếu thiết kế với triển khai thực tế của UGP-42 và các cập nhật W07.

## 1. Mục tiêu

Trước khi triển khai UGP-42, thông tin tài khoản được lưu trong `/etc/passwd` với mật khẩu dạng văn bản thuần (plaintext). Người dùng có quyền đọc file này có thể biết mật khẩu của các tài khoản khác.

UGP-41 hướng đến các mục tiêu:

- Thay thế mật khẩu dạng văn bản thuần bằng mật khẩu băm có muối (salt).
- Sử dụng thuật toán SHA-256 tự triển khai bằng ngôn ngữ C.
- Sử dụng chung mã nguồn thuật toán băm cho máy host và user space của xv6.
- Sử dụng chung cơ chế xác thực cho `login` và `su`.
- Quy định rõ giới hạn độ dài và cách xử lý mật khẩu đầu vào.
- Tự động sinh dữ liệu mật khẩu băm trong quá trình build filesystem.
- Đảm bảo tương thích với các chức năng quản lý người dùng, nhóm và phân quyền đã triển khai.

## 2. Hiện trạng hệ thống trước UGP-42

### 2.1. Dữ liệu tài khoản

Theo thiết kế UGP-18 trong `docs/design/api.md` và mục 2.3 của `docs/design/design-proposal.md`, file `/etc/passwd` có định dạng:

```text
name:password:uid:gid
```

Các tài khoản mẫu hiện tại:

| User  | Mật khẩu |  UID | GID |
| ----- | -------- | ---: | --: |
| root  | root123  |    0 |   0 |
| alice | alice123 | 1000 | 100 |
| carol | carol123 | 1001 | 100 |
| bob   | bob123   | 1002 | 200 |

Alice và Carol thuộc cùng nhóm có GID 100. Bob thuộc nhóm có GID 200.

Các thông tin tài khoản và mật khẩu đăng nhập mẫu được giữ nguyên để tương thích với các bài kiểm thử của những tuần trước.

### 2.2. Cơ chế xác thực trước UGP-42

Thư viện `user/pwd.c` cung cấp các hàm:

- `getpwnam()`: tra cứu tài khoản theo tên.
- `getpwuid()`: tra cứu tài khoản theo UID.
- `getpwgid()`: tra cứu tài khoản theo GID.
- `pwd_authenticate()`: xác thực mật khẩu.
- `pwd_set_identity()`: chuyển định danh người dùng.

Trước UGP-42, hàm `pwd_authenticate()` sử dụng `strcmp()` để so sánh trực tiếp mật khẩu nhập vào với mật khẩu lưu trong `/etc/passwd`.

Hai chương trình `login` và `su` sử dụng chung hàm xác thực này.

### 2.3. Hạn chế

- Mật khẩu được lưu trực tiếp trong filesystem.
- User thường có thể đọc mật khẩu của tài khoản khác thông qua `/etc/passwd`.
- Các tài khoản sử dụng cùng mật khẩu sẽ có trường mật khẩu giống nhau.
- Mật khẩu chưa được bảo vệ bằng cơ chế băm.
- Chưa có quy định thống nhất trong tài liệu thiết kế về giới hạn và cách xử lý mật khẩu đầu vào.

## 3. Phạm vi và tính kế thừa

UGP-41 là phần mở rộng của cơ chế quản lý tài khoản và xác thực đã triển khai trong các tuần trước.

| Nhiệm vụ | Nội dung kế thừa                                              |
| -------- | ------------------------------------------------------------- |
| UGP-12   | Giữ nguyên metadata mode, UID, GID và cấu trúc inode 128 byte |
| UGP-17   | Giữ nguyên cơ chế quản lý và chuyển đổi UID/GID               |
| UGP-18   | Giữ nguyên cấu trúc passwd và API tra cứu tài khoản           |
| UGP-19   | Kế thừa cơ chế tạo `/etc/passwd` bằng mkfs                    |
| UGP-20   | Giữ nguyên mô hình DAC Owner – Group – Others                 |
| UGP-23   | Giữ nguyên cơ chế kiểm tra quyền truy cập filesystem          |
| UGP-24   | Giữ nguyên cơ chế kiểm tra quyền thực thi và tìm kiếm thư mục |
| UGP-25   | Giữ nguyên cơ chế kiểm tra quyền tạo file                     |
| Tuần 5   | Kế thừa login, su, whoami, id, chmod, chown và setuid         |
| UGP-35   | Giữ nguyên cơ chế lưu trữ dữ liệu khi khởi động lại           |

UGP-41 không yêu cầu bổ sung syscall mới, thay đổi cấu trúc inode hoặc sửa cơ chế phân quyền trong kernel.

Phần thay đổi tập trung vào user space, dữ liệu tài khoản, kiểm tra mật khẩu đầu vào và quá trình build filesystem.

## 4. Thiết kế thuật toán băm

### 4.1. Lựa chọn thuật toán

Sử dụng SHA-256 tự triển khai bằng ngôn ngữ C.

Lý do lựa chọn:

- Phù hợp với phạm vi bài tập và yêu cầu UGP-41.
- Có thể triển khai mà không cần thư viện mật mã bên ngoài.
- Có thể biên dịch cùng một mã nguồn trên máy host và xv6.
- Không yêu cầu bổ sung chức năng mật mã trong kernel.
- Có bộ dữ liệu kiểm thử chuẩn để xác minh tính chính xác.

Mã nguồn thuật toán dự kiến được đặt tại:

- `user/sha256.c`
- `user/sha256.h`

File `sha256.c` được sử dụng chung cho cả công cụ sinh mật khẩu trên host và chương trình xác thực trong xv6.

Mã nguồn không phụ thuộc trực tiếp vào syscall của xv6 hoặc thư viện đặc thù của máy host.

### 4.2. Thiết kế muối (salt)

Mỗi tài khoản sử dụng một giá trị muối riêng.

Thông số đề xuất:

| Thành phần      | Giá trị                  |
| --------------- | ------------------------ |
| Độ dài salt     | 16 byte                  |
| Độ dài SHA-256  | 32 byte                  |
| Nguồn sinh salt | `/dev/urandom` trên host |
| Mã hóa salt     | Hexadecimal chữ thường   |
| Mã hóa hash     | Hexadecimal chữ thường   |

Salt được sinh ngẫu nhiên trên máy host trong quá trình tạo dữ liệu tài khoản.

Công cụ sinh salt phải đọc đủ 16 byte từ `/dev/urandom`. Nếu không thể sinh salt hợp lệ, quá trình tạo dữ liệu phải dừng và báo lỗi.

Không sử dụng salt cố định hoặc dùng chung một salt cho toàn bộ tài khoản.

Không cần bổ sung syscall sinh số ngẫu nhiên trong xv6.

Việc sử dụng salt riêng giúp các tài khoản có cùng mật khẩu tạo ra các giá trị băm khác nhau và hạn chế hiệu quả của các bảng tra cứu giá trị băm được tính trước.

Salt không cần được giữ bí mật và được lưu cùng giá trị băm.

### 4.3. Công thức tính giá trị băm

Giá trị băm được tính theo công thức:

```text
hash = SHA256(salt_bytes || password_bytes)
```

Trong đó:

- `salt_bytes`: 16 byte muối ban đầu.
- `password_bytes`: các byte của mật khẩu hợp lệ sau khi xử lý dữ liệu đầu vào.
- `||`: phép nối hai chuỗi byte.

Không đưa ký tự xuống dòng `\n`, ký tự kết thúc dòng `\r` hoặc ký tự kết thúc chuỗi `\0` vào dữ liệu băm.

Salt được sử dụng dưới dạng 16 byte ban đầu, không sử dụng trực tiếp chuỗi hexadecimal 32 ký tự làm dữ liệu băm.

Công cụ trên host và hàm xác thực trong xv6 phải sử dụng cùng công thức và thứ tự dữ liệu.

### 4.4. Quy định về mật khẩu đầu vào

#### 4.4.1. Giới hạn độ dài mật khẩu

Mật khẩu hợp lệ có độ dài từ 1 đến 255 byte.

Trong phiên bản hiện tại, `user/pwd.h` sử dụng hằng số:

```c
#define PWD_PASS_MAX 256
```

Bộ đệm có kích thước 256 byte, trong đó:

- Tối đa 255 byte dùng để lưu nội dung mật khẩu.
- 1 byte dùng để lưu ký tự kết thúc chuỗi `\0`.

Độ dài mật khẩu được tính theo số byte, không phải số ký tự Unicode.

Đối với mật khẩu sử dụng ký tự ASCII, giới hạn tối đa tương ứng là 255 ký tự.

Độ dài mật khẩu phải được kiểm tra trước khi thực hiện băm hoặc xác thực.

#### 4.4.2. Mật khẩu rỗng

Không cho phép mật khẩu rỗng.

Nếu người dùng chỉ nhấn Enter mà không nhập nội dung mật khẩu:

- Mật khẩu được xác định có độ dài bằng 0.
- Hệ thống từ chối xác thực.
- Không thực hiện băm mật khẩu.
- Không thực hiện chuyển đổi UID hoặc GID.

Hàm `pwd_authenticate()` phải trả về `-1` khi nhận mật khẩu rỗng hoặc con trỏ mật khẩu bằng `NULL`.

Công cụ sinh mật khẩu trên host cũng phải từ chối tài khoản có mật khẩu rỗng.

#### 4.4.3. Xử lý mật khẩu vượt quá giới hạn

Nếu người dùng nhập mật khẩu dài hơn 255 byte, hệ thống phải:

1. Phát hiện mật khẩu vượt quá giới hạn.
2. Từ chối toàn bộ mật khẩu vừa nhập.
3. Không tự động cắt ngắn mật khẩu xuống 255 byte.
4. Đọc bỏ phần dữ liệu còn lại đến hết dòng nhập.
5. Không thực hiện băm hoặc xác thực mật khẩu không hợp lệ.
6. Thông báo lỗi cho người dùng.

Đối với `login`, hệ thống từ chối lần đăng nhập hiện tại và cho phép người dùng đăng nhập lại.

Đối với `su`, hệ thống từ chối chuyển tài khoản, kết thúc lần xác thực và không khởi chạy shell mới.

Việc đọc bỏ phần dữ liệu còn lại nhằm tránh trường hợp dữ liệu thừa bị sử dụng làm đầu vào cho lần nhập tiếp theo.

Ví dụ:

- Mật khẩu đúng có độ dài 255 byte.
- Người dùng nhập mật khẩu đúng nhưng thêm một byte ở cuối.
- Tổng độ dài mật khẩu là 256 byte.
- Hệ thống phải từ chối xác thực, không được cắt bỏ byte cuối để tạo thành mật khẩu đúng.

Công cụ `genpasswd` trên host phải báo lỗi và dừng quá trình tạo dữ liệu nếu phát hiện mật khẩu vượt quá giới hạn.

#### 4.4.4. Xử lý ký tự xuống dòng

Ký tự xuống dòng `\n` sinh ra khi người dùng nhấn Enter không được tính vào mật khẩu.

Quy định:

- Ký tự `\n` được sử dụng để xác định kết thúc dòng nhập.
- Ký tự `\r` hoặc cặp `\r\n` dùng làm dấu kết thúc dòng không được đưa vào mật khẩu.
- Ký tự kết thúc chuỗi `\0` không được tính vào độ dài mật khẩu.
- Không tự động loại bỏ khoảng trắng ở đầu hoặc cuối mật khẩu.
- Phân biệt chữ hoa và chữ thường.
- Không thực hiện băm các ký tự kết thúc dòng hoặc kết thúc chuỗi.

Ví dụ, người dùng nhập:

```text
alice123
```

Sau đó nhấn Enter.

Dữ liệu mật khẩu được sử dụng để tính SHA-256 chỉ gồm 8 byte của chuỗi `alice123`, không bao gồm `\n` hoặc `\0`.

#### 4.4.5. Cơ chế đọc và kiểm tra mật khẩu

Cần sử dụng cơ chế đọc mật khẩu thống nhất giữa `login` và `su`.

Cơ chế đọc phải đáp ứng các yêu cầu:

- Đọc dữ liệu cho đến khi gặp dấu kết thúc dòng.
- Lưu tối đa 255 byte mật khẩu.
- Phân biệt mật khẩu dài đúng 255 byte với mật khẩu dài hơn 255 byte.
- Phát hiện mật khẩu vượt giới hạn ngay cả khi dữ liệu được chia thành nhiều lần `read()`.
- Đọc bỏ dữ liệu thừa đến hết dòng.
- Từ chối mật khẩu rỗng.
- Từ chối dữ liệu chứa byte NUL bên trong mật khẩu.
- Từ chối xác thực nếu xảy ra lỗi đọc hoặc EOF trước khi hoàn tất dòng nhập.
- Bổ sung ký tự kết thúc chuỗi `\0` sau nội dung mật khẩu hợp lệ.

Không sử dụng cơ chế đọc làm mất dữ liệu hoặc tự động cắt ngắn mật khẩu mà không phát hiện được lỗi.

Cần rà soát hàm đọc dữ liệu hiện tại trong `login.c`, `su.c` và giới hạn bộ đệm console của xv6 trước khi triển khai.

Giới hạn 255 byte là giới hạn của dữ liệu mật khẩu tại tầng xác thực. Khả năng nhập đầy đủ 255 byte qua console phải được kiểm chứng trong quá trình triển khai.

Nếu console không hỗ trợ độ dài này hoặc làm mất dữ liệu trước khi user space có thể kiểm tra, cần trao đổi với nhóm để thống nhất giới hạn nhập phù hợp hoặc điều chỉnh phạm vi triển khai. Không được xác thực thành công bằng mật khẩu đã bị cắt ngắn.

#### 4.4.6. Quy định đối với dữ liệu trên host

File `etc/passwd.in` sử dụng dấu `:` để phân cách các trường.

Do đó, mật khẩu được khai báo trong file này không được chứa:

- Dấu hai chấm `:`.
- Ký tự xuống dòng `\n`.
- Ký tự carriage return `\r`.
- Byte NUL bên trong mật khẩu.

Đây là giới hạn của định dạng dữ liệu tài khoản đầu vào, không phải giới hạn của thuật toán SHA-256.

Công cụ host phải kiểm tra độ dài và định dạng mật khẩu trước khi thực hiện băm.

#### 4.4.7. Tổng hợp quy định

| Trường hợp                         | Cách xử lý                       |
| ---------------------------------- | -------------------------------- |
| Mật khẩu tối thiểu                 | 1 byte                           |
| Mật khẩu tối đa                    | 255 byte                         |
| Mật khẩu rỗng                      | Từ chối                          |
| Mật khẩu từ 1 đến 255 byte         | Tiếp tục xác thực                |
| Mật khẩu từ 256 byte trở lên       | Từ chối toàn bộ                  |
| Dữ liệu vượt giới hạn              | Đọc bỏ phần thừa, không cắt ngắn |
| Ký tự Enter `\n`                   | Không tính vào mật khẩu          |
| Dấu kết thúc dòng `\r` hoặc `\r\n` | Không tính vào mật khẩu          |
| Ký tự kết thúc chuỗi `\0`          | Không đưa vào dữ liệu băm        |
| Byte NUL bên trong mật khẩu        | Từ chối                          |
| Khoảng trắng đầu và cuối           | Giữ nguyên                       |
| Chữ hoa và chữ thường              | Phân biệt                        |

Các quy định trên được áp dụng thống nhất cho `login`, `su` khi yêu cầu mật khẩu, hàm `pwd_authenticate()` và công cụ sinh mật khẩu trên host.

## 5. Thiết kế định dạng lưu trữ

### 5.1. Định dạng mới

Giữ nguyên cấu trúc bốn trường của `/etc/passwd` theo UGP-18:

```text
name:password:uid:gid
```

Thay nội dung trường `password` bằng:

```text
salt$hash
```

Định dạng hoàn chỉnh:

```text
name:salt$hash:uid:gid
```

Trong đó:

| Trường | Ý nghĩa                              |
| ------ | ------------------------------------ |
| name   | Tên tài khoản                        |
| salt   | Muối gồm 32 ký tự hexadecimal        |
| hash   | Giá trị băm gồm 64 ký tự hexadecimal |
| uid    | Định danh người dùng                 |
| gid    | Định danh nhóm                       |

Ví dụ minh họa:

```text
alice:<salt_hex>$<hash_hex>:1000:100
```

Đây là ví dụ định dạng, không phải giá trị băm thực tế.

### 5.2. Kích thước trường mật khẩu

- Salt: 32 ký tự.
- Dấu phân cách `$`: 1 ký tự.
- Hash: 64 ký tự.
- Tổng cộng: 97 ký tự, không tính ký tự kết thúc chuỗi.

Trường mật khẩu không chứa dấu `:` nên không làm thay đổi số lượng trường của mỗi dòng.

Với `PWD_PASS_MAX = 256` và `LINE_MAX = 512` trong phiên bản hiện tại, định dạng mới phù hợp với kích thước bộ đệm.

Cần phân biệt:

- Mật khẩu plaintext đầu vào có độ dài tối đa 255 byte.
- Trường mật khẩu đã băm có độ dài cố định 97 ký tự.
- Trường mật khẩu đã băm cần 98 byte khi tính cả ký tự kết thúc chuỗi `\0`.

Giữ nguyên cấu trúc `struct passwd` và các API tra cứu tài khoản.

Cần kiểm thử lại khả năng xử lý dòng dài bị chia giữa nhiều lần `read()`.

### 5.3. Kiểm tra định dạng trường mật khẩu

Trường mật khẩu đã băm phải đáp ứng các yêu cầu:

- Có tổng độ dài đúng 97 ký tự.
- Salt có đúng 32 ký tự hexadecimal.
- Hash có đúng 64 ký tự hexadecimal.
- Có đúng một dấu `$` nằm giữa salt và hash.
- Các ký tự hexadecimal thuộc tập `0–9` và `a–f`.
- Không chứa dữ liệu thừa.

Nếu trường mật khẩu không đúng định dạng, hệ thống phải từ chối xác thực.

Không hỗ trợ xác thực dự phòng bằng mật khẩu plaintext.

## 6. Thiết kế cơ chế xác thực

### 6.1. Hàm xác thực dùng chung

Giữ nguyên khai báo:

```c
int pwd_authenticate(const struct passwd *user,
                     const char *password);
```

Thay đổi phần xử lý bên trong hàm tại `user/pwd.c`.

Quy trình xác thực:

1. Kiểm tra con trỏ tài khoản và mật khẩu đầu vào.
2. Kiểm tra mật khẩu không rỗng và có độ dài không vượt quá 255 byte.
3. Kiểm tra trường mật khẩu đã lưu có đúng định dạng `salt$hash`.
4. Kiểm tra độ dài salt và hash.
5. Kiểm tra các ký tự hexadecimal hợp lệ.
6. Giải mã salt thành 16 byte.
7. Giải mã hash đã lưu thành 32 byte.
8. Tính SHA-256 từ salt và mật khẩu người dùng nhập.
9. So sánh đầy đủ 32 byte của hai giá trị băm, không dừng ngay tại byte khác nhau đầu tiên.
10. Trả về kết quả xác thực.

Quy ước giá trị trả về:

| Giá trị | Ý nghĩa             |
| ------- | ------------------- |
| 0       | Xác thực thành công |
| -1      | Xác thực thất bại   |

Các trường hợp phải từ chối xác thực:

- Con trỏ tài khoản hoặc mật khẩu bằng `NULL`.
- Mật khẩu rỗng.
- Mật khẩu vượt quá giới hạn.
- Mật khẩu chứa ký tự xuống dòng chưa được xử lý.
- Mật khẩu không khớp.
- Tài khoản không tồn tại.
- Dữ liệu salt hoặc hash sai định dạng.
- Trường mật khẩu còn ở dạng văn bản thuần.

Việc phát hiện byte NUL bên trong dữ liệu nhập và mật khẩu bị cắt ngắn phải được thực hiện tại bước đọc mật khẩu, trước khi truyền chuỗi C vào `pwd_authenticate()`.

Không hỗ trợ đồng thời hai cơ chế xác thực mật khẩu thường và mật khẩu băm.

### 6.2. Tích hợp với login

Giữ nguyên luồng xử lý hiện tại của `login`:

1. Nhập tên tài khoản.
2. Tra cứu tài khoản bằng `getpwnam()`.
3. Nhập mật khẩu.
4. Kiểm tra mật khẩu theo quy định tại mục 4.4.
5. Gọi `pwd_authenticate()` nếu dữ liệu đầu vào hợp lệ.
6. Nếu xác thực thành công, chuyển sang định danh của tài khoản và khởi chạy shell.
7. Nếu xác thực thất bại, từ chối đăng nhập và cho phép đăng nhập lại.
8. Khi thoát shell, quay lại chương trình login.

Không thay đổi UID hoặc GID trước khi xác thực thành công.

Nếu mật khẩu rỗng hoặc vượt giới hạn, không được thực hiện xác thực bằng dữ liệu không hợp lệ.

Không triển khai thêm một hàm băm riêng trong `login.c`.

### 6.3. Tích hợp với su

Chương trình `su` tiếp tục sử dụng chung hàm `pwd_authenticate()`.

Đối với user thường, mật khẩu phải được kiểm tra theo quy định tại mục 4.4 trước khi gọi hàm xác thực.

Nếu mật khẩu không hợp lệ hoặc xác thực thất bại, chương trình phải từ chối chuyển tài khoản và không khởi chạy shell mới.

Giữ nguyên:

- Cơ chế chuyển đổi UID/GID.
- Cơ chế real UID và effective UID đã triển khai.
- Cơ chế setuid của chương trình `su`.
- Quy tắc real root được sử dụng `su` mà không cần nhập mật khẩu.
- Quy tắc không để lộ quyền root sau khi thoát shell.

Việc bỏ qua xác thực mật khẩu của root phải dựa trên real UID:

```c
getruid() == 0
```

Không sử dụng effective UID bằng 0 làm điều kiện duy nhất để bỏ qua xác thực.

Các ca kiểm thử mật khẩu đúng, sai, rỗng và vượt giới hạn của `su` phải được thực hiện từ user thường để không đi qua ngoại lệ xác thực của real root.

### 6.4. Tương thích với whoami và id

Không thay đổi thông tin tên tài khoản, UID hoặc GID.

Các chương trình `whoami` và `id` tiếp tục hoạt động theo cơ chế tra cứu và hiển thị định danh hiện tại.

## 7. Thiết kế công cụ sinh mật khẩu trên host

### 7.1. File dữ liệu đầu vào

Chuyển dữ liệu tài khoản mẫu hiện tại sang:

```text
etc/passwd.in
```

File này giữ định dạng:

```text
name:password:uid:gid
```

Nội dung dữ liệu tài khoản mẫu:

```text
root:root123:0:0
alice:alice123:1000:100
carol:carol123:1001:100
bob:bob123:1002:200
```

Đây là dữ liệu phục vụ build và kiểm thử trên máy host.

Không sử dụng mật khẩu thật hoặc mật khẩu cá nhân trong file này.

Không đưa `etc/passwd.in` vào `fs.img`.

### 7.2. Công cụ sinh mật khẩu

Dự kiến xây dựng công cụ:

```text
tools/genpasswd.c
```

Công cụ được biên dịch bằng trình biên dịch C trên host và sử dụng chung mã nguồn `user/sha256.c`.

Quy trình xử lý:

1. Đọc từng dòng từ `etc/passwd.in`.
2. Kiểm tra định dạng dữ liệu tài khoản.
3. Kiểm tra username, UID và GID.
4. Kiểm tra mật khẩu theo quy định tại mục 4.4.
5. Sinh salt ngẫu nhiên cho từng tài khoản.
6. Tính giá trị băm SHA-256.
7. Chuyển salt và hash sang hexadecimal.
8. Ghi dữ liệu theo định dạng mới vào `etc/passwd`.
9. Báo lỗi và dừng quá trình build nếu dữ liệu đầu vào không hợp lệ hoặc không thể sinh salt.

Công cụ phải từ chối mật khẩu rỗng hoặc mật khẩu dài hơn 255 byte.

Ký tự kết thúc dòng của bản ghi không được đưa vào dữ liệu mật khẩu dùng để băm.

Không tự động cắt ngắn mật khẩu hoặc bản ghi vượt quá kích thước bộ đệm.

File đầu ra nên được tạo qua file tạm và chỉ thay thế `etc/passwd` sau khi quá trình sinh dữ liệu thành công.

Không in mật khẩu dạng văn bản thuần trong thông báo lỗi.

Nếu xảy ra lỗi, công cụ phải trả về mã lỗi khác 0 để Makefile dừng quá trình build.

### 7.3. Tích hợp Makefile

Bổ sung các quy tắc build để:

- Biên dịch công cụ `genpasswd` bằng trình biên dịch của host.
- Biên dịch SHA-256 cho cả host và xv6.
- Sinh `etc/passwd` từ `etc/passwd.in` trước khi tạo `fs.img`.
- Khai báo đầy đủ các file phụ thuộc.
- Dừng quá trình build nếu công cụ sinh mật khẩu thất bại.
- Cập nhật quy tắc `make clean`.
- Cập nhật `.gitignore` cho file và chương trình được sinh tự động.
- Chuyển `etc/passwd` từ file được quản lý trực tiếp trong Git thành file sinh tự động khi triển khai.

Luồng build dự kiến:

```text
etc/passwd.in
      |
      v
genpasswd + sha256.c
      |
      v
etc/passwd
      |
      v
     mkfs
      |
      v
    fs.img
```

Giữ nguyên đường dẫn đầu ra `etc/passwd` vì `mkfs/mkfs.c` hiện có xử lý riêng đối với đường dẫn này.

Không đưa công cụ `genpasswd` hoặc file `etc/passwd.in` vào filesystem image.

Không cần thay đổi cấu trúc filesystem hoặc định dạng inode.

## 8. Bảo vệ dữ liệu tài khoản

### 8.1. Quyền truy cập

Theo thiết kế UGP-12 trong `docs/design/api.md`, giữ nguyên metadata:

| Đối tượng     | Mode | UID | GID |
| ------------- | ---: | --: | --: |
| `/etc`        | 0755 |   0 |   0 |
| `/etc/passwd` | 0644 |   0 |   0 |

Quy tắc:

- Root có quyền đọc và ghi dữ liệu tài khoản.
- User thường được đọc `/etc/passwd` để phục vụ tra cứu thông tin.
- User thường không được ghi hoặc thay đổi nội dung `/etc/passwd`.
- User thường không được xóa hoặc thay thế `/etc/passwd` thông qua thư mục `/etc`.

Việc bảo vệ dữ liệu tiếp tục dựa trên mô hình DAC đã được triển khai từ các tuần trước.

Không thay đổi quyền `/etc/passwd` thành `0600` vì các chương trình tra cứu tài khoản của user thường cần đọc file này.

### 8.2. Tính bền vững dữ liệu

Kế thừa kết quả của UGP-35:

- Không sinh lại salt hoặc mật khẩu băm mỗi lần khởi động xv6.
- Không tạo lại `fs.img` khi thực hiện kiểm thử reboot với cùng filesystem.
- File `etc/passwd` chỉ được sinh lại khi cần thiết trong quá trình build.
- Dữ liệu tài khoản và metadata phải được giữ nguyên khi khởi động lại với cùng `fs.img`.

Khi chuyển từ phiên bản mật khẩu thường sang phiên bản mật khẩu băm, cần tạo filesystem mới.

Cần sao lưu dữ liệu cần thiết trước khi tạo lại filesystem vì dữ liệu chỉ tồn tại trong `fs.img` cũ có thể bị mất.

Không hỗ trợ tự động chuyển đổi filesystem cũ trong phạm vi UGP-41.

### 8.3. Bảo vệ mật khẩu plaintext

Mật khẩu plaintext chỉ được sử dụng trong quá trình tạo dữ liệu tài khoản trên host hoặc trong quá trình nhập và xác thực mật khẩu.

Không lưu mật khẩu plaintext trong `/etc/passwd` của xv6.

Không ghi mật khẩu plaintext vào file log hoặc thông báo lỗi.

Sau khi xác thực, cần xóa nội dung bộ đệm mật khẩu khi có thể.

Cần rà soát các chương trình kiểm thử được đóng gói trong `fs.img`, đặc biệt là `pwdtest`, để tránh nhúng trực tiếp mật khẩu mẫu vào binary.

## 9. Các file dự kiến thay đổi

| File                              | Nội dung                                                        |
| --------------------------------- | --------------------------------------------------------------- |
| `user/sha256.c`                   | Cài đặt SHA-256 dùng chung cho host và xv6                      |
| `user/sha256.h`                   | Khai báo API SHA-256                                            |
| `user/pwd.c`                      | Thay đổi cơ chế xác thực và kiểm tra mật khẩu                   |
| `user/pwd.h`                      | Bổ sung khai báo hoặc hằng số phục vụ kiểm tra mật khẩu nếu cần |
| `user/login.c`                    | Cập nhật cơ chế đọc và xử lý mật khẩu đầu vào nếu cần           |
| `user/su.c`                       | Cập nhật cơ chế đọc và xử lý mật khẩu đầu vào nếu cần           |
| `user/pwdtest.c`                  | Cập nhật fixture và bổ sung test xác thực                       |
| `tools/genpasswd.c`               | Công cụ sinh mật khẩu băm trên host                             |
| `etc/passwd.in`                   | Dữ liệu tài khoản mẫu                                           |
| `etc/passwd`                      | File mật khẩu băm được sinh tự động                             |
| `Makefile`                        | Tích hợp build công cụ và dữ liệu tài khoản                     |
| `.gitignore`                      | Bỏ qua các file được sinh tự động                               |
| `docs/design/api.md`              | Cập nhật đặc tả trường mật khẩu và API xác thực                 |
| `docs/design/usage.md`            | Cập nhật hướng dẫn sử dụng nếu cần                              |
| `docs/design/hashed-passwords.md` | Tài liệu thiết kế UGP-41                                        |

Các file kiểm thử khác có chứa dữ liệu mật khẩu thường sẽ được rà soát trong quá trình triển khai.

Không dự kiến thay đổi `kernel/`.

Chỉ thay đổi `login.c`, `su.c` hoặc `pwd.h` khi cơ chế đọc và kiểm tra mật khẩu hiện tại chưa đáp ứng các quy định tại mục 4.4.

## 10. Kế hoạch kiểm thử

### 10.1. Kiểm thử thuật toán và dữ liệu

| Mã test | Nội dung                                         | Kết quả mong đợi         |
| ------- | ------------------------------------------------ | ------------------------ |
| HP01    | SHA-256 với chuỗi rỗng                           | Khớp giá trị chuẩn       |
| HP02    | SHA-256 với chuỗi `abc`                          | Khớp giá trị chuẩn       |
| HP03    | So sánh kết quả trên host và xv6                 | Hai kết quả giống nhau   |
| HP04    | Cùng mật khẩu, khác salt                         | Giá trị băm khác nhau    |
| HP05    | Kiểm tra định dạng `salt$hash`                   | Đúng độ dài và định dạng |
| HP06    | Salt hoặc hash sai định dạng                     | Xác thực thất bại        |
| HP07    | Trường mật khẩu dạng văn bản thuần               | Xác thực thất bại        |
| HP08    | Dữ liệu đầu vào công cụ sinh passwd không hợp lệ | Build báo lỗi            |

Kiểm thử SHA-256 với chuỗi rỗng nhằm xác minh tính chính xác của thuật toán, không đồng nghĩa với việc cho phép sử dụng mật khẩu rỗng.

Cần kiểm tra thêm dữ liệu có độ dài tại các giới hạn block của SHA-256 và dữ liệu được xử lý qua nhiều lần cập nhật.

### 10.2. Kiểm thử chức năng

| Mã test | Nội dung                            | Kết quả mong đợi              |
| ------- | ----------------------------------- | ----------------------------- |
| HP09    | Login đúng mật khẩu                 | Thành công                    |
| HP10    | Login sai mật khẩu                  | Bị từ chối                    |
| HP11    | Login user không tồn tại            | Bị từ chối                    |
| HP12    | Thoát shell sau login               | Quay lại login                |
| HP13    | Su từ user thường với mật khẩu đúng | Thành công                    |
| HP14    | Su từ user thường với mật khẩu sai  | Bị từ chối                    |
| HP15    | Su từ real root                     | Giữ đúng quy tắc hiện tại     |
| HP16    | Thoát shell sau su                  | Quay về định danh trước đó    |
| HP17    | Chạy whoami và id                   | Thông tin định danh chính xác |

### 10.3. Kiểm thử thư viện passwd

Giữ nguyên các ca kiểm thử của UGP-18:

- Tra cứu root, alice, carol và bob.
- Tra cứu tài khoản theo tên.
- Tra cứu tài khoản theo UID/GID.
- Tra cứu tài khoản không tồn tại.
- Xử lý dữ liệu sai định dạng.
- Xử lý dòng dài bị chia giữa nhiều lần `read()`.

Bổ sung các ca kiểm thử:

- Xác thực mật khẩu đúng.
- Xác thực mật khẩu sai.
- Xác thực mật khẩu rỗng.
- Xác thực mật khẩu vượt giới hạn.
- Xác thực dữ liệu băm không hợp lệ.
- Xác thực khi con trỏ tài khoản hoặc mật khẩu bằng `NULL`.

Cập nhật fixture trong `pwdtest` để tương thích với định dạng mới.

Tuân theo quy ước in kết quả kiểm thử của nhóm:

```text
PASS: <noi dung>
FAIL: <noi dung>
```

Dòng tổng kết:

```text
pwdtest: ALL PASSED
```

Hoặc:

```text
pwdtest: FAILED
```

### 10.4. Kiểm thử filesystem và phân quyền

| Mã test | Nội dung                                    | Kết quả mong đợi                                     |
| ------- | ------------------------------------------- | ---------------------------------------------------- |
| HP18    | Kiểm tra `/etc/passwd`                      | Chỉ lưu salt và hash tại trường mật khẩu             |
| HP19    | Kiểm tra metadata `/etc/passwd`             | Mode 0644, UID/GID 0/0                               |
| HP20    | User thường đọc `/etc/passwd`               | Thành công                                           |
| HP21    | User thường ghi `/etc/passwd`               | Bị từ chối                                           |
| HP22    | User thường xóa hoặc thay thế `/etc/passwd` | Bị từ chối                                           |
| HP23    | Reboot với cùng `fs.img`                    | Salt, hash và metadata không đổi                     |
| HP24    | Kiểm tra mật khẩu thường trong `fs.img`     | Không còn mật khẩu thường theo phạm vi đã thống nhất |

Cần rà soát cả các chương trình kiểm thử được đóng gói trong `fs.img`, tránh để dữ liệu mật khẩu thường tồn tại trong các binary kiểm thử.

Các mật khẩu mẫu phục vụ kiểm thử trên host có thể tiếp tục được lưu trong `etc/passwd.in` nhưng không được đóng gói trực tiếp vào filesystem.

### 10.5. Kiểm thử quy định mật khẩu đầu vào

| Mã test | Nội dung                                      | Kết quả mong đợi                        |
| ------- | --------------------------------------------- | --------------------------------------- |
| HP25    | Nhập mật khẩu rỗng                            | Xác thực thất bại                       |
| HP26    | Mật khẩu đúng dài 1 byte                      | Xác thực thành công                     |
| HP27    | Mật khẩu đúng dài 255 byte                    | Xác thực thành công tại tầng xác thực   |
| HP28    | Mật khẩu dài 256 byte                         | Bị từ chối                              |
| HP29    | Mật khẩu vượt giới hạn rồi đăng nhập lại đúng | Lần đầu thất bại, lần sau thành công    |
| HP30    | Mật khẩu đúng rồi nhấn Enter                  | Thành công, không băm ký tự xuống dòng  |
| HP31    | Mật khẩu đúng dài 255 byte kèm thêm một byte  | Bị từ chối, không cắt ngắn              |
| HP32    | Genpasswd nhận mật khẩu rỗng                  | Build báo lỗi                           |
| HP33    | Genpasswd nhận mật khẩu vượt giới hạn         | Build báo lỗi                           |
| HP34    | Mật khẩu chứa khoảng trắng đầu hoặc cuối      | Giữ nguyên khoảng trắng                 |
| HP35    | Mật khẩu khác nhau về chữ hoa và chữ thường   | Phân biệt chính xác                     |
| HP36    | Dữ liệu nhập chứa byte NUL bên trong          | Bị từ chối                              |
| HP37    | Dòng nhập kết thúc bằng CRLF                  | Không đưa CRLF vào dữ liệu băm          |
| HP38    | Lỗi đọc hoặc EOF giữa dòng nhập               | Xác thực thất bại                       |
| HP39    | Nhập mật khẩu dài qua console xv6             | Không xác thực bằng dữ liệu bị cắt ngắn |

Các ca kiểm thử giới hạn độ dài được thực hiện với dữ liệu kiểm thử phù hợp.

Không thay đổi mật khẩu của các tài khoản mẫu hiện tại chỉ để thực hiện các ca kiểm thử này.

Các quy định về mật khẩu phải được kiểm tra đối với cả `login` và `su` khi yêu cầu mật khẩu.

Riêng các ca kiểm thử mật khẩu dài 255 byte cần kiểm tra tại tầng xác thực và kiểm tra riêng khả năng nhập dữ liệu qua console.

Đối với `su`, sau khi xác thực thất bại, phải kiểm tra shell gọi chương trình vẫn giữ nguyên danh tính trước đó.

### 10.6. Kiểm thử hồi quy

- Chạy `make fmt` trước khi mở Pull Request.
- Kiểm tra quá trình build kernel và filesystem.
- Chạy `pwdtest`.
- Kiểm tra `login` và `su` trên QEMU.
- Chạy `usertests` với quyền root.
- Chạy `grind` khoảng 5 phút.
- Kiểm tra CI.

Tiêu chí hồi quy:

- `usertests`: ALL TESTS PASSED.
- `grind`: không xảy ra panic trong thời gian kiểm thử.
- CI chạy thành công.

Phần kiểm thử hồi quy do thành viên được phân công thực hiện theo kế hoạch của nhóm.

Các kết quả thực tế được lưu tại:

```text
docs/weekly/W06/evidence/
```

Các ca chưa chạy không được đánh dấu PASS.

## 11. Hạn chế và rủi ro

- SHA-256 có muối được sử dụng trong phạm vi bài tập hệ điều hành, không phải thuật toán lưu trữ mật khẩu chuyên dụng cho hệ thống thực tế.
- SHA-256 có tốc độ tính toán cao nên vẫn có nguy cơ bị dò mật khẩu ngoại tuyến.
- Salt giúp hạn chế các bảng tra cứu giá trị băm được tính trước nhưng không ngăn chặn hoàn toàn việc dò mật khẩu.
- Các hệ thống thực tế nên sử dụng thuật toán chuyên dụng như Argon2id.
- Mật khẩu mẫu vẫn tồn tại trong dữ liệu kiểm thử trên host và lịch sử Git.
- Mật khẩu nhập trên console xv6 vẫn hiển thị trên màn hình.
- Giới hạn bộ đệm console có thể ảnh hưởng đến khả năng nhập mật khẩu dài. Cần kiểm chứng khả năng xử lý thực tế trước khi hoàn thiện cơ chế đọc mật khẩu.
- Không triển khai chức năng đổi mật khẩu hoặc quản lý tài khoản mới trong UGP-41.
- Không hỗ trợ chuyển đổi tự động filesystem cũ.
- Việc bảo vệ `/etc/passwd` phụ thuộc vào tính chính xác của cơ chế phân quyền hiện tại.

## 12. Tiêu chí hoàn thành
UGP-41 được xem là hoàn thành khi:

- Tài liệu thiết kế được nhóm thống nhất.
- SHA-256 được tự triển khai bằng C và sử dụng chung cho host và xv6.
- Mỗi tài khoản có salt riêng.
- Trường mật khẩu có định dạng `salt$hash`.
- Công cụ sinh `etc/passwd` được tích hợp vào quá trình build.
- Login và su sử dụng chung hàm `pwd_authenticate()`.
- Mật khẩu có độ dài hợp lệ từ 1 đến 255 byte tại tầng xác thực.
- Mật khẩu rỗng bị từ chối.
- Mật khẩu vượt quá giới hạn bị từ chối toàn bộ.
- Không tự động cắt ngắn mật khẩu để xác thực.
- Dữ liệu nhập vượt giới hạn được xử lý và không ảnh hưởng đến lần nhập tiếp theo.
- Ký tự xuống dòng do nhấn Enter không được tính vào mật khẩu.
- Công cụ host và xv6 áp dụng thống nhất quy định kiểm tra mật khẩu.
- Giới hạn và khả năng xử lý mật khẩu qua console được kiểm chứng.
- Mật khẩu đúng được chấp nhận, mật khẩu sai bị từ chối.
- `/etc/passwd` không còn mật khẩu dạng văn bản thuần.
- Kiểm tra `fs.img` đạt yêu cầu đã thống nhất.
- Các API tra cứu tài khoản và chức năng phân quyền hiện tại vẫn hoạt động.
- `pwdtest` và `usertests` chạy thành công.
- `grind` chạy khoảng 5 phút không xảy ra panic.
- Pull Request được review và CI chạy thành công.
- Hoàn thành kiểm thử hồi quy sau merge.

## 13. Đối chiếu thiết kế với triển khai thực tế (UGP-49)

Người cập nhật: Trần Thị Thư – 20233664.

Ngày cập nhật: 06/12/2026.

Phiên bản đối chiếu: main tại commit 97972d0.

UGP-42 được triển khai tại commit 39a44d0 và đã
được merge thông qua Pull Request #46.

### 13.1. Các thành phần đã triển khai

| File | Vai trò |
|---|---|
| user/sha256.h | Khai báo cấu trúc và API SHA-256 |
| user/sha256.c | Triển khai thuật toán SHA-256 bằng C |
| user/pwd.h | Cấu trúc passwd, hằng số và API xác thực |
| user/pwd.c | Tra cứu tài khoản và xác thực mật khẩu |
| user/login.c | Đăng nhập và thiết lập danh tính |
| user/su.c | Chuyển đổi tài khoản |
| user/pwdtest.c | Kiểm thử thư viện passwd và SHA-256 |
| etc/passwd.in | Dữ liệu tài khoản mẫu trên host |
| tools/genpasswd.c | Sinh salt và mật khẩu băm |
| Makefile | Tích hợp công cụ sinh passwd và build |
| test-xv6.py | Kiểm thử tích hợp |

UGP-42 không bổ sung syscall mới.

### 13.2. Thuật toán SHA-256

Thuật toán được tự triển khai bằng C và sử dụng
chung cho host và user space của xv6.

Các API được khai báo trong user/sha256.h:

    void sha256_init(SHA256_CTX *ctx);

    void sha256_update(SHA256_CTX *ctx,
                       const unsigned char *data,
                       unsigned int len);

    void sha256_final(SHA256_CTX *ctx,
                      unsigned char hash[SHA256_DIGEST_SIZE]);

SHA-256 xử lý block 64 byte và tạo digest 32 byte.

Công thức tính mật khẩu băm:

    SHA256(salt_bytes || password_bytes)

Salt được sinh trên host từ /dev/urandom với
kích thước 16 byte cho mỗi tài khoản.

### 13.3. Định dạng dữ liệu tài khoản

File đầu vào trên host:

    etc/passwd.in
    name:password:uid:gid

File được sinh trong quá trình build:

    etc/passwd
    name:salt$hash:uid:gid

| Thành phần | Kích thước |
|---|---:|
| Salt | 16 byte |
| Salt dạng hex | 32 ký tự |
| Hash SHA-256 | 32 byte |
| Hash dạng hex | 64 ký tự |
| Trường salt$hash | 97 ký tự |

Salt và hash được biểu diễn bằng ký tự hex chữ thường.

Các hằng số trong user/pwd.h:

    #define PWD_NAME_MAX 32
    #define PWD_PASS_MAX 256
    #define PWD_SALT_SIZE 16
    #define PWD_HASH_SIZE 32
    #define PWD_SALT_HEX_LEN 32
    #define PWD_HASH_HEX_LEN 64
    #define PWD_HASH_FIELD_LEN 97

Bộ đệm pw_passwd vẫn có kích thước PWD_PASS_MAX.
Trường này lưu salt$hash thay cho mật khẩu plaintext.

### 13.4. API xác thực dùng chung

Các API được khai báo trong user/pwd.h:

    int pwd_authenticate(const struct passwd *user,
                         const char *password);

    int pwd_set_identity(const struct passwd *user);

    int pwd_read_line(char *buf, int max);

    void pwd_clear_sensitive(void *buf, unsigned int len);

pwd_authenticate thực hiện:

1. Kiểm tra dữ liệu đầu vào và độ dài mật khẩu.
2. Kiểm tra trường salt$hash có đúng 97 ký tự.
3. Kiểm tra ký tự phân cách và định dạng hex.
4. Giải mã salt và hash.
5. Tính SHA-256 từ salt và mật khẩu nhập vào.
6. So sánh đầy đủ 32 byte hash.
7. Xóa các bộ đệm trung gian chứa dữ liệu nhạy cảm.

Hàm trả về 0 khi xác thực thành công và -1 khi
xác thực thất bại.

Không có cơ chế xác thực dự phòng bằng plaintext.

Các hàm getpwnam, getpwuid và getpwgid tiếp tục
được sử dụng để tra cứu tài khoản.

Định dạng salt/hash được kiểm tra tại bước xác thực,
không phải tại mọi lần tra cứu tài khoản.

### 13.5. Tích hợp login

Chương trình login sử dụng pwd_read_line để đọc
tên tài khoản và mật khẩu.

Sau khi tra cứu tài khoản bằng getpwnam, chương trình
gọi pwd_authenticate để xác thực.

Nếu xác thực thất bại, chương trình thông báo
Login incorrect và cho phép nhập lại.

Nếu xác thực thành công, chương trình gọi
pwd_set_identity để thiết lập GID trước UID,
sau đó thực thi /bin/sh.

Bộ đệm mật khẩu được xóa sau khi xác thực.

Khi người dùng thoát shell, init khởi chạy lại login.

Login và su sử dụng chung thư viện user/pwd.c.

### 13.6. Xử lý mật khẩu đầu vào

pwd_read_line trả về:

| Giá trị | Ý nghĩa |
|---|---|
| 0 | Đọc thành công dòng hợp lệ |
| -1 | EOF hoặc lỗi đọc |
| -2 | Dữ liệu đầu vào không hợp lệ |

Tại tầng xác thực, mật khẩu có độ dài từ 1 đến
255 byte.

Mật khẩu rỗng hoặc vượt giới hạn bị từ chối.

Nếu dữ liệu vượt giới hạn được chuyển đầy đủ đến
pwd_read_line, hàm sẽ đọc bỏ đến hết dòng và trả
về lỗi thay vì xác thực chuỗi bị cắt ngắn.

Khoảng trắng được giữ nguyên.

Ký tự LF kết thúc dòng và CR đứng ngay trước LF
không được đưa vào mật khẩu.

CR ở giữa dữ liệu và NUL được chuyển đến hàm đọc
sẽ làm dòng nhập không hợp lệ.

EOF trước khi kết thúc dòng không được xem là
một mật khẩu hợp lệ.

### 13.7. Tích hợp công cụ sinh passwd

Makefile biên dịch tools/genpasswd.c cùng với
user/sha256.c để tạo công cụ chạy trên host.

Quá trình sinh dữ liệu:

    ./tools/genpasswd etc/passwd.in etc/passwd.tmp
    mv etc/passwd.tmp etc/passwd

File tạm chỉ được thay thế thành etc/passwd khi
công cụ sinh dữ liệu thành công.

File etc/passwd được đưa vào fs.img.

File etc/passwd.in và công cụ tools/genpasswd
không được đưa vào filesystem xv6.

File passwd sinh tự động, file tạm và chương trình
genpasswd được khai báo trong .gitignore.

Các bài kiểm thử trên host sử dụng dữ liệu tài khoản
mẫu từ etc/passwd.in.

### 13.8. Kết quả kiểm thử đã ghi nhận

Tại commit triển khai UGP-42 (39a44d0):

- Build kernel và filesystem thành công.
- Login đúng mật khẩu được chấp nhận.
- Login sai mật khẩu bị từ chối.
- Su đúng mật khẩu được chấp nhận.
- Su sai mật khẩu bị từ chối.
- Bốn tài khoản mẫu có trường salt$hash dài 97 ký tự.
- Không tìm thấy bốn mật khẩu mẫu bằng strings trong fs.img.
- make test đạt 14 nhóm PASS và 0 FAIL.

Các kiểm thử bổ sung của UGP-43 bao gồm vector chuẩn
SHA-256, xử lý nhiều block và kiểm tra salt khác nhau.

Phiên bản pwdtest sau UGP-43 có 29 phép kiểm tra.
Chạy chương trình bằng lệnh:

    pwdtest

Không sử dụng tùy chọn --fixture của phiên bản cũ.

Kết quả 14 PASS và 0 FAIL thuộc phiên bản UGP-42,
không được dùng thay cho kết quả hồi quy cuối W07.

Kết quả kiểm thử độc lập và hồi quy cuối được
đối chiếu với báo cáo của các nhiệm vụ tương ứng.

### 13.9. Minh chứng triển khai

Minh chứng kiểm tra mật khẩu băm trong UGP-46:

- [Mật khẩu băm](../weekly/W07/evidence/thu-ugp46-hashed-passwd.png)
- [Demo phân quyền tích hợp](../weekly/W07/evidence/thu-ugp46-permission-demo.png)

Kịch bản demo:

- [Permission demo script](../weekly/W02/notes/permission-demo-script.md)

Kết quả kiểm tra strings chỉ xác nhận không tìm thấy
bốn mật khẩu mẫu trong filesystem đã kiểm tra,
không chứng minh filesystem không chứa bất kỳ
dữ liệu plaintext nào khác.

### 13.10. Hạn chế của triển khai hiện tại

- SHA-256 có salt được sử dụng cho mục đích học tập,
  không phải thuật toán lưu trữ mật khẩu chuyên dụng.
- Mật khẩu mẫu vẫn tồn tại trong etc/passwd.in
  trên host và lịch sử Git.
- Console xv6 vẫn hiển thị mật khẩu khi nhập.
- Bộ đệm console có kích thước 128 byte.
- Console có thể bỏ qua NUL hoặc dữ liệu khi đầy
  bộ đệm trước khi chuyển đến chương trình user.
- Không bảo đảm mọi mật khẩu 255 byte đều có thể
  được nhập đầy đủ qua console.
- Cơ chế từ chối dữ liệu vượt giới hạn chỉ bảo đảm
  đối với dữ liệu thực sự được chuyển đến tầng đọc.
- Công cụ host chưa kiểm tra trùng tên hoặc UID
  giữa các tài khoản.
- Chưa hỗ trợ đổi mật khẩu hoặc quản lý tài khoản
  động trong xv6.
- Không hỗ trợ tự động chuyển đổi fs.img cũ chứa
  mật khẩu plaintext.

Các giới hạn trên cần được phân biệt với mục tiêu
thiết kế ban đầu của UGP-41.

### 13.11. Kết luận

UGP-42 đã triển khai cơ chế mật khẩu băm SHA-256
có salt, thư viện xác thực dùng chung và công cụ
sinh dữ liệu tài khoản trong quá trình build.

UGP-49 cập nhật tài liệu theo mã nguồn thực tế,
giữ nguyên các phần thiết kế ban đầu để đối chiếu
và ghi nhận những giới hạn còn tồn tại.

Các tài liệu liên quan:

- [API kỹ thuật](api.md)
- [Hướng dẫn sử dụng](usage.md)
