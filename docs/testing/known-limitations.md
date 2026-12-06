# Danh sách hạn chế đã biết – xv6 Users, Groups and File Permissions

- **Mã nhiệm vụ:** UGP-47.
- **Ngày cập nhật:** 2026-12-06.
- **Nhánh tài liệu:** `docs/ugp47-test-report`.
- **Mốc mã nguồn đã tích hợp:** merge commit `5c9029e`, bao gồm `origin/main` tại `0274c5c` (PR #48, UGP-45).
- **UGP-44:** PR đã được tạo nhưng chưa merge theo trạng thái được xác nhận gần nhất.

> Tài liệu này chỉ liệt kê giới hạn thiết kế/triển khai còn tồn tại hoặc khoảng trống xác minh. Những lỗi đã được sửa ở W06/UGP-45 được ghi ở phần lịch sử khắc phục, không tiếp tục liệt kê như lỗi hiện tại. Mức độ là đánh giá nội bộ cho dự án học thuật, không phải chứng nhận an ninh độc lập.

## 1. Quy ước mức độ và trạng thái

| Mức độ | Ý nghĩa |
|---|---|
| **Cao** | Có thể ảnh hưởng trực tiếp ranh giới đặc quyền hoặc cho phép thao tác nhạy cảm trái chính sách; cần ưu tiên xem xét. |
| **Trung bình** | Có thể làm lộ thông tin, giảm bảo vệ hoặc ảnh hưởng tính toàn vẹn trong phạm vi cụ thể. |
| **Thấp** | Hạn chế tính năng/khả năng tương thích hoặc khoảng trống xác minh có ảnh hưởng giới hạn. |
| **Chưa xếp hạng** | Chưa đủ dữ liệu để đánh giá ảnh hưởng; không đồng nghĩa đã chứng minh có lỗ hổng. |

- **Đã xác nhận:** có mã nguồn, tài liệu review hoặc output hỗ trợ kết luận.
- **Chưa xác minh đầy đủ:** chưa có test/evidence riêng đủ để chứng minh mọi trường hợp.
- **Quyết định chính sách:** nhóm chủ động chấp nhận hành vi đó trong phạm vi dự án.
- **Đã khắc phục:** lỗi lịch sử đã có sửa đổi và test hậu sửa đạt.

## 2. Hạn chế thiết kế/triển khai còn tồn tại

### KL-01 – Mật khẩu hiển thị khi nhập console

- **Mức độ:** Trung bình.
- **Trạng thái:** Đã xác nhận trong mã nguồn; chưa khắc phục.
- **Mô tả:** `kernel/console.c`, hàm `consoleintr()`, gọi `consputc(c)` để echo ký tự đầu vào. `login` và `su` dùng `pwd_read_line()` nhưng ký tự password vẫn hiện trên màn hình.
- **Nguyên nhân:** Console chưa có chế độ nhập mật khẩu để tắt echo theo yêu cầu của user process.
- **Ảnh hưởng:** Người quan sát màn hình/console trong lúc nhập có thể nhìn thấy mật khẩu.
- **Hướng xử lý:** Bổ sung cơ chế điều khiển echo cho chế độ nhập password và kiểm thử để không ảnh hưởng luồng nhập bình thường.
- **Nguồn:** `kernel/console.c`, `user/login.c`, `user/su.c`, `user/pwd.c`.

### KL-02 – SHA-256 có salt không phải password-hashing KDF chuyên dụng

- **Mức độ:** Trung bình.
- **Trạng thái:** Giới hạn thiết kế được chấp nhận trong phạm vi bài tập.
- **Mô tả:** Hệ thống dùng SHA-256 tự triển khai với salt riêng 16 byte theo công thức `SHA256(salt || password)`.
- **Nguyên nhân:** SHA-256 là hàm băm nhanh; không được thiết kế để làm chậm việc thử password như password-hashing KDF chuyên dụng.
- **Ảnh hưởng:** Nếu attacker có bản sao trường hash, có thể thử password ngoại tuyến nhanh hơn so với hệ thống dùng KDF có chi phí phù hợp.
- **Hướng xử lý/giới hạn:** Giữ rõ đây là lựa chọn trong phạm vi xv6 học thuật; không tuyên bố tương đương cơ chế lưu mật khẩu production. Hệ thống thực tế nên cân nhắc Argon2id hoặc KDF chuyên dụng phù hợp.
- **Nguồn:** `docs/design/hashed-passwords.md`, `user/pwd.c`, `tools/genpasswd.c`.

### KL-03 – Không hỗ trợ sticky bit

- **Mức độ:** Trung bình.
- **Trạng thái:** Giới hạn chức năng đã ghi nhận.
- **Mô tả:** Chính sách `chmod` lưu `mode & 04777`, do đó sticky bit `01000` không được giữ. Test UGP-44 cũng xác nhận input sticky mode bị loại khỏi mode lưu.
- **Nguyên nhân:** Dự án chưa triển khai semantics sticky bit cho directory dùng chung.
- **Ảnh hưởng:** Trong directory dùng chung có quyền ghi, người dùng có thể xóa/thay entry của người khác nếu các kiểm tra quyền còn lại cho phép.
- **Hướng xử lý:** Nếu cần hỗ trợ directory dùng chung an toàn, triển khai quy tắc sticky bit cho unlink/rename và bổ sung ma trận test.
- **Nguồn:** `docs/weekly/W06/permission-review.md`, `docs/weekly/W06/notes/known-issues.md`, `user/chmodedgetest.c`, `kernel/sysfile.c`.

### KL-04 – Không có setgid, effective UID riêng và saved UID

- **Mức độ:** Thấp đến Trung bình.
- **Trạng thái:** Giới hạn mô hình credential đã được UGP-45 ghi nhận.
- **Mô tả:** Hệ thống chưa hỗ trợ setgid bit, effective UID riêng hoặc saved UID theo mô hình Unix đầy đủ. `setuid()` là chuyển đổi theo chính sách hiện tại; sau khi tiến trình setuid-root hạ quyền, không có saved UID để lấy lại root.
- **Nguyên nhân:** Cấu trúc credential của tiến trình chưa triển khai đầy đủ real/effective/saved IDs và semantics setgid.
- **Ảnh hưởng:** Không thể biểu diễn toàn bộ hành vi setuid/setgid và khả năng khôi phục đặc quyền như hệ thống Unix đầy đủ. UGP-45 review ghi GID không đổi sau exec.
- **Hướng xử lý:** Ghi rõ giới hạn trong API; chỉ mở rộng khi có yêu cầu, thiết kế credential và bộ test riêng.
- **Nguồn:** `docs/weekly/W06/permission-review.md`, `docs/weekly/W07/privilege-review.md`, `docs/design/api.md`.

### KL-05 – Quy tắc kill đơn giản hơn Unix

- **Mức độ:** Thấp đến Trung bình.
- **Trạng thái:** Quyết định chính sách UGP-45; test `privtest` PASS.
- **Mô tả:** Quy tắc được review là Root có thể kill mọi tiến trình; user thường chỉ kill được tiến trình có cùng RUID. User thường không kill được tiến trình root, user khác RUID hoặc init.
- **Nguyên nhân:** Dự án chọn mô hình quyền đơn giản dựa trên Root/RUID, không triển khai đầy đủ các semantics/điều kiện của Unix.
- **Ảnh hưởng:** Hành vi có thể khác hệ thống Unix ở các trường hợp liên quan credential, session hoặc các ngoại lệ quyền tiến trình.
- **Hướng xử lý:** Giữ như giới hạn có chủ đích trong phạm vi bài tập; nếu mở rộng cần tài liệu hóa rõ và bổ sung test ma trận caller/target.
- **Nguồn:** `docs/weekly/W07/privilege-review.md`, `user/privtest.c`, `kernel/proc.c`.

### KL-06 – Cho phép hard link tới file setuid theo chính sách dự án

- **Mức độ:** Thấp đến Trung bình (quyết định thiết kế cần nhận thức).
- **Trạng thái:** Chính sách được ghi trong UGP-45 review; không phân loại là lỗi đã chứng minh.
- **Mô tả:** Review UGP-45 chấp nhận tạo hard link tới file setuid, tương tự chính sách Unix mà nhóm lựa chọn. Việc tạo thêm pathname không tự thay đổi nội dung inode; các đường sửa nội dung bởi non-root đã có quy tắc xóa setuid bit.
- **Nguyên nhân:** Nhóm không cấm hard link chỉ vì file có setuid bit.
- **Ảnh hưởng:** Nhiều pathname cùng tham chiếu một inode setuid; người quản trị cần hiểu rằng thao tác qua bất kỳ link nào cũng tác động cùng inode. Bảo vệ phụ thuộc vào việc các đường sửa nội dung/chủ sở hữu xóa setuid đúng.
- **Hướng xử lý:** Giữ chính sách nếu nhóm chấp nhận; khi review bảo mật nên xác nhận test hard-link-setuid riêng, kiểm tra mode/nlink và hành vi exec sau link/unlink. Phần review được cung cấp nêu kết luận cho phép nhưng không kèm output riêng của một test hard-link-setuid, vì vậy không tính đây là một ca PASS độc lập trong báo cáo.
- **Nguồn:** `docs/weekly/W07/privilege-review.md`, `docs/weekly/W06/permission-review.md`.

### KL-07 – Chưa kiểm thử crash ở mọi thời điểm cập nhật chmod/chown

- **Mức độ:** Trung bình (khoảng trống đảm bảo tính toàn vẹn dữ liệu).
- **Trạng thái:** Đã xác nhận là chưa được kiểm thử đầy đủ.
- **Mô tả:** Có test crash recovery cho log/journal và inode orphan, cùng persistence qua reboot thông thường. Chưa có fault injection tại mọi điểm trong transaction cập nhật inode của `chmod`/`chown`.
- **Nguyên nhân:** Các test hiện có không dừng hệ thống tại từng thời điểm ghi metadata trong hai syscall.
- **Ảnh hưởng:** Chưa chứng minh trạng thái metadata sau tất cả timing gián đoạn có thể xảy ra.
- **Hướng xử lý:** Bổ sung fault injection quanh transaction/inode update và xác minh recovery nếu cần mức đảm bảo cao hơn.
- **Nguồn:** `docs/weekly/W06/notes/known-issues.md`, `docs/weekly/W06/permission-review.md`, `docs/weekly/W06/evidence/crash-recovery-pass.log`, `docs/weekly/W06/evidence/persistence-reboot-pass.log`.

### KL-08 – Chưa kiểm thử end-to-end đầy đủ các biên nhập password qua console

- **Mức độ:** Thấp đến Trung bình.
- **Trạng thái:** Chưa xác minh đầy đủ; không phải test FAIL.
- **Mô tả:** `pwd_read_line()` có xử lý dòng rỗng, dòng quá dài, byte NUL, CR trước LF và EOF/lỗi đọc. `pwdtest.c` kiểm tra 255/256 byte trực tiếp tại `pwd_authenticate()`, nhưng chưa có test console end-to-end cho toàn bộ trường hợp.
- **Nguyên nhân:** Test hiện tập trung xác thực/hash, chưa mô phỏng đủ biên nhập liệu console.
- **Ảnh hưởng:** Chưa xác nhận toàn bộ dữ liệu dài/biên được chuyển nguyên vẹn tới user space và phần dư được drain đúng trong mọi tình huống.
- **Thông tin liên quan:** `kernel/console.c` đặt `INPUT_BUF_SIZE` bằng 128. Không thể suy ra giới hạn password thực tế là 127 byte chỉ từ hằng số này, vì process đọc console theo từng đợt.
- **Hướng xử lý:** Bổ sung test 255/256 byte, CRLF, NUL, EOF giữa dòng, dòng quá dài và kiểm tra lần nhập tiếp theo.
- **Nguồn:** `user/pwd.c`, `user/pwdtest.c`, `kernel/console.c`, `docs/design/hashed-passwords.md`.

### KL-09 – Chưa có known-answer test độc lập cho SHA-256 trong pwdtest

- **Mức độ:** Thấp (khoảng trống xác minh thuật toán).
- **Trạng thái:** Chưa xác minh độc lập.
- **Mô tả:** `make_test_account()` trong `user/pwdtest.c` tạo fixture bằng `sha256.c`; `pwd_authenticate()` cũng dùng implementation đó để xác thực.
- **Nguyên nhân:** Test kiểm tra tính nhất quán của luồng tạo/so sánh hash, nhưng fixture không phải vector chuẩn độc lập.
- **Ảnh hưởng:** `pwdtest: ALL PASSED` không tự chứng minh implementation SHA-256 khớp các known-answer vector chuẩn.
- **Hướng xử lý:** Bổ sung test vector độc lập như SHA-256 của chuỗi rỗng, `abc` và dữ liệu qua ranh giới block.
- **Nguồn:** `user/pwdtest.c`, `user/sha256.c`, mục kế hoạch test trong `docs/design/hashed-passwords.md`.

### KL-10 – Mật khẩu mẫu plaintext còn ở file đầu vào build

- **Mức độ:** Thấp (đối với dữ liệu fixture mẫu; không dùng mật khẩu thật).
- **Trạng thái:** Đặc điểm build đã biết.
- **Mô tả:** `etc/passwd.in` lưu mật khẩu plaintext của các tài khoản mẫu để `tools/genpasswd` sinh `etc/passwd` dạng `salt$hash`.
- **Nguyên nhân:** Công cụ build cần đầu vào mật khẩu mẫu để tạo hash cho filesystem image.
- **Ảnh hưởng:** Người có quyền đọc repository có thể đọc được các mật khẩu mẫu trong file đầu vào. Không nên dùng mật khẩu cá nhân/thật trong fixture.
- **Hướng xử lý:** Chỉ dùng credential giả lập dành cho bài tập; không đưa bí mật thật vào `etc/passwd.in` hoặc log. Phân biệt file đầu vào build với trường password đã băm trong `etc/passwd` được sinh.
- **Nguồn:** `etc/passwd.in`, `tools/genpasswd.c`, `Makefile`, `docs/design/hashed-passwords.md`.

## 3. Khoảng trống kiểm thử – không phải lỗ hổng đã được chứng minh

| ID | Nội dung chưa được xác minh đầy đủ | Vì sao chưa thể kết luận | Hướng kiểm tra |
|---|---|---|---|
| VT-01 | Vector chuẩn SHA-256 độc lập | Fixture trong `pwdtest` dùng cùng implementation với code xác thực | Thêm known-answer tests độc lập |
| VT-02 | Password 255/256 byte qua console end-to-end | Test hiện kiểm tra trực tiếp `pwd_authenticate()` | Test `pwd_read_line()` và luồng console |
| VT-03 | CRLF, byte NUL, EOF, overflow drain qua console | Có code xử lý nhưng chưa có log test riêng | Bổ sung input/fault tests |
| VT-04 | Hard link tới file setuid | Review quyết định cho phép, nhưng review/output đã cung cấp không chỉ ra output test độc lập | Test mode, owner, nlink và exec sau link/unlink |
| VT-05 | Crash tại mọi thời điểm `chmod`/`chown` | Crash suite hiện không fault-inject từng điểm cập nhật inode | Bổ sung fault injection nếu cần |
| VT-06 | Orphaned-directory recovery riêng biệt | Tài liệu W06 nói có trong suite nhưng log chi tiết đã xem không có heading/kết quả riêng đủ rõ | Lưu log riêng cho ca directory nếu nhóm cần chứng minh |

## 4. Các vấn đề đã khắc phục – không còn là hạn chế hiện tại theo bằng chứng

### FIX-01 – Thiếu kiểm tra quyền ghi khi tạo hard link trong directory đích

- **Phát hiện:** W06.
- **Sửa:** `sys_link()` kiểm tra WRITE + EXEC trên directory đích trước khi thêm entry; rollback `nlink` khi bị từ chối.
- **Bằng chứng:** `docs/weekly/W06/permission-review.md`; `negtest: ALL PASSED`; UGP-44 directory test kiểm tra LINK và metadata/nlink.

### FIX-02 – Root bị từ chối thao tác trong directory không có execute bit

- **Phát hiện:** W06.
- **Sửa:** `dir_permission()` cho phép Root search/modify directory theo chính sách; non-root tiếp tục theo DAC.
- **Bằng chứng:** commit `c184107`; chạy lại ma trận UGP-38 đạt 144/144, trong đó Root SEARCH/CREATE/DELETE trên directory mode `000`, `600`, `640`, `644` đều Expected=ALLOW, Actual=ALLOW.

### FIX-03 – Setuid bit không bị xóa trong một số thao tác sửa file

- **Phát hiện:** W06.
- **Sửa:** `sys_chown()` xóa setuid bit khi đổi owner (syscall chỉ cho phép root); `write` và `O_TRUNC` do non-root thực hiện xóa setuid bit. Root write giữ bit theo chính sách đã test.
- **Bằng chứng:** W06 `permission-review.md`; `negtest: ALL PASSED`; UGP-45 review.

### FIX-04 – User thường có thể tạo device node bằng mknod

- **Phát hiện:** W06 known-issues.
- **Sửa:** UGP-45 thêm kiểm tra chỉ UID 0 mới được gọi `sys_mknod()`; check được đặt trước `begin_op()` theo review.
- **Bằng chứng:** `docs/weekly/W07/privilege-review.md`, `user/privtest.c`, output `privtest: ALL PASSED`, regression sau tích hợp 18/18 PASS.
- **Trạng thái:** Đã khắc phục theo chính sách UGP-45; không còn liệt kê là hạn chế hiện tại.

### FIX-05 – Thiếu kiểm soát quyền kill tiến trình

- **Phát hiện:** UGP-45.
- **Sửa:** `kkill()` chỉ cho Root kill mọi tiến trình; user thường chỉ kill tiến trình có cùng RUID.
- **Bằng chứng:** `docs/weekly/W07/privilege-review.md`, `user/privtest.c`, output `privtest: ALL PASSED`, regression 18/18 PASS.
- **Trạng thái:** Đã triển khai/test theo chính sách kill đơn giản của dự án. Sự khác biệt với Unix đầy đủ vẫn được ghi tại KL-05.

### FIX-06 – User thường gọi setuid(0) và thao tác owner/mode trái phép

- **Sửa/kiểm soát:** non-root `setuid(0)` bị từ chối; chown yêu cầu root; chmod yêu cầu root hoặc owner theo chính sách.
- **Bằng chứng:** `privtest: ALL PASSED`, `negtest: ALL PASSED` và UGP-44 boundary tests.
- **Trạng thái:** PASS trong phạm vi các kịch bản đã kiểm thử.

## 5. Hạn chế/đặc điểm được UGP-45 chấp nhận theo chính sách

| Mục | Quyết định | Cách ghi nhận |
|---|---|---|
| Hard link tới file setuid | Cho phép | Quyết định chính sách; nên có test riêng cho mode/nlink/exec nếu cần evidence độc lập (KL-06/VT-04) |
| Kill cùng RUID | Cho phép | Quy tắc đơn giản hơn Unix; giữ KL-05 |
| Thiếu setgid/saved UID | Chưa hỗ trợ | Giữ KL-04 |
| mknod | Chỉ Root | Đã sửa; không giữ là hạn chế hiện tại |

## 6. Quy tắc cập nhật danh sách

Một hạn chế chỉ được chuyển sang **Đã khắc phục** khi có:

1. Thay đổi mã nguồn/commit hoặc PR xác định được.
2. Test phù hợp với lỗi hoặc hành vi được sửa.
3. Kết quả sau sửa đạt yêu cầu.
4. Evidence hoặc tham chiếu review đủ để người khác kiểm tra.

Một khoảng trống kiểm thử chỉ được đóng khi có output/log thể hiện trường hợp biên tương ứng. Không chuyển `NOT VERIFIED` thành PASS chỉ vì code path đã được đọc.
