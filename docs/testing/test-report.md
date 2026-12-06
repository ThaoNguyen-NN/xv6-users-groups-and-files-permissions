# Báo cáo kiểm thử – xv6 Users, Groups and File Permissions

- **Mã nhiệm vụ:** UGP-47 – Báo cáo kiểm thử và danh sách hạn chế đã biết.
- **Ngày cập nhật:** 2026-12-06.
- **Nhánh báo cáo:** `docs/ugp47-test-report`.
- **Commit báo cáo sau khi tích hợp UGP-45:** `5c9029e` – merge `origin/main` vào nhánh báo cáo.
- **Commit UGP-44:** `b5f130a` – `test(UGP-44): add UID GID permission and path edge cases`.
- **Mốc main được tích hợp:** `0274c5c` – merge PR #48 (`test/privilege`, UGP-45).
- **Trạng thái UGP-45:** PR #48 đã được merge vào `main`.
- **Trạng thái UGP-44:** PR đã được tạo nhưng chưa merge theo trạng thái được xác nhận gần nhất.

> Báo cáo phân biệt kết quả kiểm thử thực tế, hành vi được xác nhận từ mã nguồn, quyết định thiết kế và khoảng trống xác minh. Không coi việc có mã nguồn là bằng chứng rằng mọi trường hợp đầu vào đã được kiểm thử.

## 1. Tóm tắt kết quả

| Nhóm | Nội dung | Kết quả quan sát được | Trạng thái |
|---|---|---:|---|
| UGP-38 | Ma trận quyền file/directory: Owner, Group, Other, Root | 144/144 PASS khi chạy lại sau sửa quy tắc Root | PASS |
| W06 permission fixes | `sys_link`, quyền Root trên directory, xóa setuid khi sửa file | 8 ca từng FAIL trong `negtest` được ghi nhận chuyển sang PASS sau sửa | Đã sửa theo review và test |
| UGP-41/42 | Password hashing, lookup, authentication | `pwdtest: ALL PASSED`; `login`, `su` PASS trong regression | PASS trong phạm vi test hiện có |
| UGP-35 | Metadata, hard link, unlink, truncate, reboot | PREPARE và VERIFY PASS | PASS |
| UGP-44 | UID/GID/CHOWN boundary | 22/22 PASS | PASS; PR chưa merge |
| UGP-44 | Directory CREATE/DELETE/LINK | 12/12 PASS | PASS; PR chưa merge |
| UGP-44 | MAXPATH, `.`, `..`, CWD | 15/15 PASS | PASS; PR chưa merge |
| UGP-44 | CHMOD boundary | 21/21 PASS | PASS; PR chưa merge |
| UGP-45 | `kill`, `mknod`, `setuid(0)` | `privtest: ALL PASSED` | PASS |
| UGP-45/W06 | `chmod`, `chown`, setuid-bit clearing, setuid exec/ruid | `negtest: ALL PASSED` | PASS trong phạm vi `negtest` |
| Regression sau tích hợp UGP-45 | `make test-quick` | 18 passed, 0 failed | PASS |
| W06 crash recovery | Khôi phục log/journal và thu hồi inode orphan trong các kịch bản ghi log | Các kịch bản trong log kết thúc `OK` | PASS trong phạm vi đã chạy |

### 1.1. Quy ước trạng thái

- **PASS:** có output/log kiểm thử thực tế cho trường hợp được mô tả và kết quả đạt mong đợi.
- **FAIL:** có output kiểm thử thực tế không đạt mong đợi.
- **IMPLEMENTED:** có mã nguồn triển khai; không tự động đồng nghĩa đã kiểm thử đầy đủ.
- **NOT VERIFIED:** chưa có bằng chứng kiểm thử đủ cụ thể cho hành vi/biên được nêu.
- **KNOWN LIMITATION:** giới hạn thiết kế hoặc triển khai đã biết, không nhất thiết là test thất bại.
- **POLICY DECISION:** hành vi được review chấp nhận là chủ đích; vẫn cần phân biệt với một test case độc lập đã chạy.

## 2. Phiên bản, nhánh và phạm vi

### 2.1. Trạng thái Git được xác nhận

- `origin/main` đã lên `0274c5c`, merge PR #48 từ `test/privilege` (UGP-45).
- `origin/test/privilege` không còn commit riêng so với `origin/main`; phép kiểm tra ancestor xác nhận nhánh UGP-45 đã được bao gồm trong `main`.
- Nhánh `docs/ugp47-test-report` tích hợp `origin/main` bằng merge commit `5c9029e`.
- Nhánh báo cáo cũng kế thừa commit UGP-44 `b5f130a`.
- Theo trạng thái được người thực hiện xác nhận gần nhất, PR UGP-44 vẫn chưa merge. Vì thế, không mô tả UGP-44 là đã có trong `main`.

### 2.2. Phạm vi

- Kernel: DAC, quyền thao tác thư mục, `kill`, `mknod`, `chmod`, `chown`, setuid khi ghi/truncate/exec, console input.
- User space: `pwd.c`, `pwdtest.c`, `login.c`, `su.c`, `negtest.c`, `privtest.c`, các test UGP-44.
- Host/build: `tools/genpasswd.c`, `Makefile`, `etc/passwd.in`, `etc/passwd` được sinh.
- Test runner: `test-xv6.py`, `make test-quick`.
- Evidence: `docs/weekly/W06/` và `docs/weekly/W07/evidence/`.

## 3. UGP-38 – Ma trận phân quyền

### 3.1. Phạm vi ma trận

Ma trận gồm:

- Sáu mode: `000`, `600`, `640`, `644`, `755`, `4755`.
- Bốn vai trò: Owner, Group, Other, Root.
- File: READ, WRITE, EXEC.
- Directory: SEARCH, CREATE, DELETE.

Tổng: 6 × 4 × 3 × 2 = **144 trường hợp**.

### 3.2. Log lịch sử W06 và thay đổi chính sách Root

Log `docs/weekly/W06/evidence/permission-matrix-pass.log` có `Total: 144`, `Passed: 144`, `Failed: 0`. Đây là log lịch sử từ trước khi sửa quy tắc Root trên directory. Trong log cũ, Root được kỳ vọng DENY SEARCH/CREATE/DELETE ở một số mode directory không có execute bit, ví dụ `000`, `600`, `640`, `644`.

Commit `c184107` bổ sung `dir_permission()` trong `kernel/sysfile.c`. Mã nguồn hiện tại cho phép Root (`uid == 0`) search và sửa đổi directory thông qua các thao tác dùng hàm này; người dùng khác vẫn theo DAC.

### 3.3. Chạy lại sau sửa Root

Người thực hiện chạy lại `python3 test-xv6.py accesstest` trên nhánh báo cáo sau khi đã kế thừa commit sửa Root. Output terminal cho thấy:

```text
DIR mode=600 role=Root op=SEARCH Expected=ALLOW Actual=ALLOW PASS
DIR mode=600 role=Root op=CREATE Expected=ALLOW Actual=ALLOW PASS
DIR mode=600 role=Root op=DELETE Expected=ALLOW Actual=ALLOW PASS
...
Total: 144
Passed: 144
Failed: 0
ALL TESTS PASSED
```

Các mode directory `000`, `600`, `640`, `644` đều có Expected=ALLOW và Actual=ALLOW cho ba thao tác Root SEARCH/CREATE/DELETE trong lần chạy lại.

**Lưu ý về evidence:** lần chạy lại sau sửa Root được xác nhận bằng output terminal trong cuộc trao đổi; không có file log riêng được lưu cho lần chạy đó. Không sửa log W06 cũ để thay đổi lịch sử. Hai bộ kết quả phải được mô tả theo đúng thời điểm/chính sách.

### 3.4. Kết luận

- Ma trận lịch sử: 144/144 PASS theo kỳ vọng cũ trong log W06.
- Ma trận chạy lại sau sửa Root: 144/144 PASS theo chính sách Root bypass hiện tại.
- Bằng chứng chạy lại mới nhất là output terminal, không phải log W06 cũ.

**Nguồn:** `docs/weekly/W06/evidence/permission-matrix-pass.log`, `docs/weekly/W06/permission-review.md`, `kernel/sysfile.c` (`dir_permission()`), commit `c184107`.

## 4. W06 – Các lỗi phân quyền đã phát hiện và sửa

`docs/weekly/W06/permission-review.md` ghi nhận ba nhóm lỗi:

| Nhóm | Hành vi sai | Cách sửa được ghi nhận | Kết quả |
|---|---|---|---|
| `sys_link` | Tạo link vào directory đích khi thiếu quyền ghi | Kiểm tra WRITE + SEARCH/EXEC trên directory đích trước `dirlink` | Đã sửa; các ca `negtest` liên quan PASS |
| Root trên directory | Root bị từ chối một số thao tác ở directory không có execute bit | Thêm `dir_permission()` để Root bypass kiểm tra directory theo chính sách | Đã sửa; ma trận chạy lại 144/144 PASS |
| Setuid metadata | Trước khi sửa, root gọi `chown` không xóa setuid bit khi đổi owner; `write` hoặc `O_TRUNC` bởi non-root cũng không xóa bit | Xóa bit setuid trong các đường xử lý tương ứng | Đã sửa; `negtest` PASS |

Tài liệu W06 ghi nhận tám ca `negtest` từng FAIL trước khi sửa và chuyển sang PASS sau sửa. Các ca thuộc ba nhóm: link thiếu quyền ghi (gồm kiểm tra rollback tên và `nlink`), Root thao tác trên directory mode `0600`, và xóa setuid qua chown/write/O_TRUNC.

## 5. UGP-41/42 – Mật khẩu băm và xác thực

### 5.1. Triển khai được xác nhận trong mã nguồn

- `user/sha256.c` và `user/sha256.h`: SHA-256 tự triển khai bằng C.
- `tools/genpasswd.c`: sinh salt 16 byte riêng cho từng account từ `/dev/urandom` và tạo trường `salt$hash`.
- `Makefile`: sinh `etc/passwd` từ `etc/passwd.in` trước khi tạo `fs.img`.
- Công thức: `SHA256(salt_bytes || password_bytes)`.
- Trường mật khẩu băm: 97 ký tự gồm 32 ký tự salt hexadecimal, dấu `$`, và 64 ký tự hash hexadecimal.
- `pwd_authenticate()` kiểm tra định dạng, giải mã salt/hash, tính digest và so sánh đủ 32 byte không dừng sớm.
- `login.c` và `su.c` dùng chung `pwd_read_line()`, `pwd_authenticate()`; sau xác thực xóa buffer mật khẩu bằng `pwd_clear_sensitive()`.
- Bốn tài khoản mẫu trong `etc/passwd` được kiểm tra có trường password dài 97 ký tự.

`etc/passwd.in` vẫn chứa mật khẩu plaintext mẫu làm đầu vào build. Vì vậy, báo cáo chỉ kết luận trường password được sinh trong `etc/passwd` là dạng hash; không kết luận plaintext đã bị loại khỏi toàn bộ repository hoặc lịch sử Git.

### 5.2. Kết quả kiểm thử

`python3 test-xv6.py pwdtest` kết thúc với:

```text
pwdtest: ALL PASSED
```

Các trường hợp được thấy trong `user/pwdtest.c` gồm lookup account mẫu, account/UID không tồn tại, mật khẩu đúng/sai, rỗng, phân biệt chữ hoa/thường, khoảng trắng, NULL, password 1/255/256 byte, salt/hash sai định dạng, trường hash bị cắt và plaintext bị từ chối.

`login` và `su` được kiểm tra riêng và nằm trong các lần `make test-quick` đạt PASS. Sau khi tích hợp UGP-45, regression tiếp tục ghi nhận `login` và `su` PASS.

### 5.3. Khoảng trống xác minh

- `make_test_account()` trong `pwdtest.c` tạo fixture hash bằng chính `sha256.c`, trong khi `pwd_authenticate()` cũng dùng implementation đó. Đây là test nhất quán của luồng xác thực, chưa phải known-answer test độc lập bằng vector SHA-256 chuẩn.
- Kiểm thử 255/256 byte trong `pwdtest.c` gọi trực tiếp `pwd_authenticate()`, chưa chứng minh toàn bộ đường nhập liệu qua console ở độ dài này.
- Chưa có output test riêng được cung cấp cho `pwd_read_line()` với CRLF, byte NUL, EOF giữa dòng và drain dữ liệu khi vượt giới hạn.
- `kernel/console.c` đặt `INPUT_BUF_SIZE` bằng 128 và `consoleintr()` echo ký tự nhập. Chỉ từ kích thước buffer này không thể kết luận giới hạn nhập password end-to-end là 127 byte vì user process đọc từng đợt; cần test chuyên biệt.

### 5.4. Kết luận

Password hashing và xác thực đã được triển khai; `pwdtest`, `login`, `su` có PASS trong các test đã chạy. Known-answer test độc lập cho SHA-256 và một số biên nhập console là **NOT VERIFIED**, không phải kết quả FAIL.

**Nguồn:** `user/pwd.c`, `user/pwdtest.c`, `user/login.c`, `user/su.c`, `user/sha256.c`, `tools/genpasswd.c`, `user/pwd.h`, `kernel/console.c`, `docs/design/hashed-passwords.md`.

## 6. UGP-35 – Persistence và W06 crash recovery

### 6.1. Persistence qua reboot thông thường

Log `docs/weekly/W06/evidence/persistence-reboot-pass.log` ghi:

```text
persisttest: PREPARE PASSED
persisttest: VERIFY PASSED
PASS: metadata persisted after reboot
```

Phạm vi gồm metadata file/directory và các thao tác hard link, unlink, truncate được mô tả trong `persisttest`.

### 6.2. Crash recovery

Log `docs/weekly/W06/evidence/crash-recovery-pass.log` ghi nhận:

- Kịch bản kill QEMU và phục hồi journal/log; output có các dòng `recovering tail ...` rồi `OK`.
- Các lượt thu hồi inode orphan có `ireclaim: orphaned inode 43` rồi `OK`.

Tài liệu W06 mô tả bộ crash test gồm log recovery, orphaned file và orphaned directory. Tuy nhiên, log chi tiết đã xem hiển thị rõ tiêu đề “Test recovery of an orphaned file” cho các lượt inode orphan; không có tiêu đề/kết quả riêng biệt đủ rõ cho orphaned directory trong nội dung log này. Báo cáo vì vậy không dùng log chi tiết đó để khẳng định riêng một ca orphaned-directory độc lập.

### 6.3. Giới hạn

Các test trên không chủ động dừng hệ thống tại mọi thời điểm trong transaction cập nhật metadata bằng `chmod`/`chown`. Do đó, crash recovery nói chung đã có các kịch bản PASS, nhưng crash timing cho hai syscall này vẫn **NOT VERIFIED đầy đủ**.

## 7. UGP-44 – Kiểm thử biên UID/GID, directory, path và CHMOD

Các test dưới đây thuộc nhánh `test/edge-cases`, commit `b5f130a`. PR UGP-44 đã được tạo nhưng chưa merge theo trạng thái được xác nhận gần nhất.

| Chương trình | Phạm vi | Tổng | PASS | FAIL | Evidence |
|---|---|---:|---:|---:|---|
| `edgecasetest` | setuid/setgid, lookup UID/GID, chown và giá trị biên | 22 | 22 | 0 | `docs/weekly/W07/evidence/uid-gid-chown-boundary-pass.log` |
| `diredgetest` | CREATE, DELETE, LINK theo mode directory | 12 | 12 | 0 | `docs/weekly/W07/evidence/directory-permission-pass.log` |
| `pathedgetest` | MAXPATH, `.`, `..`, thu hồi quyền tại CWD | 15 | 15 | 0 | `docs/weekly/W07/evidence/path-cwd-pass.log` |
| `chmodedgetest` | chmod file/directory, setuid/setgid/sticky, bit ngoài mask, non-owner | 21 | 21 | 0 | `docs/weekly/W07/evidence/chmod-boundary-pass.log` |
| **Tổng** | Bốn nhóm kiểm thử | **70** | **70** | **0** | |

Persistence reboot được kiểm tra riêng, không cộng vào tổng 70 trên.

### 7.1. Hành vi CHMOD biên

Test gọi trực tiếp `chmod()` với các mode thông thường, setuid/setgid/sticky, bit ngoài vùng lưu, `-1` và `INT_MAX`. Hành vi quan sát được trong test:

- Setuid (`04000`) được giữ.
- Setgid (`02000`), sticky (`01000`) và bit ngoài mask bị loại.
- Giá trị `-1` và `INT_MAX` vẫn trả về thành công trong test, sau đó mode lưu là kết quả của mask `mode & 04777`.
- Non-owner bị từ chối.

Đây là hành vi được kiểm thử theo chính sách mask hiện tại; báo cáo không diễn giải thành yêu cầu API phải từ chối giá trị âm/giá trị lớn.

### 7.2. UID/GID/CHOWN biên

`edgecasetest` đạt 22/22, gồm các trường hợp root đặt UID/GID bằng 0, giá trị âm bị từ chối, `INT_MAX`, UID/GID 9999 không có trong passwd, lookup các ID không tồn tại và non-root bị từ chối thao tác đặc quyền. Kết quả cụ thể nằm trong log UID/GID/CHOWN.

### 7.3. Persistence owner không tồn tại trong passwd

Log `docs/weekly/W07/evidence/ownership-reboot-pass.log` có cả PREPARE và VERIFY. Trong lần boot thứ hai có:

```text
PASS: orphan-owner metadata persisted after reboot
persisttest: VERIFY PASSED
```

File `/ugp44_owner` được kiểm tra owner UID/GID `9999:9999`, mode `0640`, size 6 byte. “Orphan owner” ở đây nghĩa là UID/GID không có account tương ứng trong passwd; không phải inode orphan đã unlink.

## 8. UGP-45 – Rà soát vượt quyền Root và setuid

### 8.1. Tích hợp Git

UGP-45 do Nguyên thực hiện trên `test/privilege` và đã được merge vào `main` qua PR #48 tại commit `0274c5c`. Nhánh `docs/ugp47-test-report` tích hợp main qua merge commit `5c9029e`.

Review chính được lưu tại `docs/weekly/W07/privilege-review.md`. Test mới là `user/privtest.c`; test `user/negtest.c` được dùng lại cho các kịch bản chmod/chown, setuid bit và exec.

### 8.2. Kịch bản và kết luận

| Kịch bản | Chính sách/kết quả được ghi nhận | Test/evidence | Trạng thái |
|---|---|---|---|
| User thường kill tiến trình root | Bị từ chối | `privtest` | PASS theo output `privtest: ALL PASSED` và review |
| User thường kill tiến trình user khác (khác RUID) | Bị từ chối | `privtest` | PASS theo review và tổng kết test |
| User thường kill tiến trình cùng RUID | Được phép theo chính sách đơn giản của dự án | `privtest` | PASS theo review và tổng kết test |
| User thường kill chính mình | Được kiểm thử | `privtest` | PASS theo tổng kết test |
| User thường kill init (PID 1) | Bị từ chối | `privtest` | PASS theo review và tổng kết test |
| Root kill tiến trình | Được phép | `privtest` | PASS theo review và tổng kết test |
| User thường gọi `setuid(0)` | Bị từ chối | `privtest` | PASS theo review và tổng kết test |
| User thường gọi `mknod` | Bị từ chối; check UID root được thêm vào `sys_mknod()` | `privtest` | Đã sửa; PASS |
| Root gọi `mknod` | Được phép; init tạo console với quyền root | `privtest`/review | PASS theo review và tổng kết test |
| Non-root `chown` file về root | Bị từ chối theo chính sách chown chỉ root | `negtest` | PASS |
| Non-owner/non-root `chmod` file người khác | Bị từ chối | `negtest` | PASS |
| `chown` làm mất setuid bit | Setuid bit bị xóa | `negtest` | PASS; đã sửa từ W06 |
| Non-root write file setuid | Setuid bit bị xóa | `negtest` | PASS; đã sửa từ W06 |
| Non-root `O_TRUNC` file setuid | Setuid bit bị xóa | `negtest` | PASS; đã sửa từ W06 |
| `exec` file setuid của user khác | UID hiệu lực chuyển theo owner file sau exec thành công | `negtest`/review | PASS theo review và tổng kết test |
| `ruid` sau setuid exec | RUID giữ định danh thực ban đầu; GID không tự đổi theo setuid bit | `negtest`/review | PASS theo review và tổng kết test |
| Setuid exec thất bại | UID không đổi khi exec thất bại | `negtest` theo W06 review | PASS theo review W06 |

`privtest` được chạy riêng và trả `privtest: ALL PASSED`. `negtest` được chạy riêng và trả `negtest: ALL PASSED`. Sau khi tích hợp UGP-45, `make test-quick` cũng đạt 18 passed, 0 failed.

### 8.3. Hard link tới file setuid

`privilege-review.md` ghi quyết định cho phép hard link tới file setuid, tương tự chính sách Unix mà nhóm lựa chọn; lập luận là việc tạo link không sửa nội dung file hoặc tự nó nâng quyền, trong khi thao tác thay đổi nội dung bởi non-root sẽ xóa setuid bit.

Trong phần review và output test được cung cấp để lập báo cáo, chưa có dòng kết quả độc lập cho một test hard-link-setuid cụ thể. Vì vậy, đây được ghi là **quyết định chính sách đã được review**, không cộng thành một trường hợp PASS độc lập trong thống kê.

### 8.4. Hạn chế UGP-45 được nhóm ghi nhận

- Không có bit setgid; GID không đổi sau exec.
- Không có saved UID; tiến trình đã hạ quyền bằng `setuid` không thể lấy lại root qua saved UID.
- Quy tắc `kill` là “root hoặc cùng RUID”, đơn giản hơn mô hình quyền tiến trình của Unix đầy đủ.
- Hard link tới file setuid được cho phép theo quyết định chính sách nêu trên.

## 9. Regression sau khi tích hợp UGP-45

Sau khi merge `origin/main` vào nhánh báo cáo, người thực hiện đã giải quyết conflict Makefile, giữ các chương trình UGP-44, `privtest`, `negtest` và `nopasswd`, sau đó chạy:

```text
python3 test-xv6.py privtest
privtest: ALL PASSED

python3 test-xv6.py negtest
negtest: ALL PASSED

make test-quick
=== make test: 18 passed, 0 failed ===
```

Danh sách PASS hiển thị:

- `pwdtest`
- `uidtest`
- `metatest`
- `createtest`
- `ugp23test`
- `ugp36test`
- `accesstest`
- `negtest`
- `edgecasetest`
- `diredgetest`
- `pathedgetest`
- `chmodedgetest`
- `persistence`
- `login`
- `su`
- `chmod_chown`
- `nopasswd`
- `privtest`

**Kết luận regression:** 18/18 PASS, 0 FAIL trong lần chạy sau khi tích hợp UGP-45.

## 10. Kết luận tổng thể

1. UGP-38: ma trận 144 trường hợp đã được chạy lại sau sửa Root và đạt 144/144 PASS.
2. UGP-41/42: password hashing và luồng xác thực đã triển khai; `pwdtest`, `login`, `su` PASS trong test hiện có. Known-answer test độc lập và một số ca console end-to-end chưa được xác minh.
3. UGP-35: persistence qua reboot PASS; kiểm tra owner UID/GID `9999:9999` sau reboot trong evidence W07 cũng PASS.
4. W06 crash recovery: các kịch bản journal/log và inode orphan hiện có kết thúc `OK`; crash timing mọi điểm trong chmod/chown vẫn NOT VERIFIED.
5. UGP-44: 70/70 trường hợp PASS. PR UGP-44 vẫn chưa merge theo trạng thái được xác nhận gần nhất.
6. UGP-45: `privtest` và `negtest` ALL PASSED; PR #48 đã merge vào main. Một số giới hạn thiết kế vẫn được giữ lại, không phải test thất bại.
7. Regression sau tích hợp UGP-45: 18/18 PASS.

## 11. Danh mục minh chứng

### W06

- `docs/weekly/W06/evidence/permission-matrix-pass.log` – ma trận lịch sử trước sửa Root.
- `docs/weekly/W06/evidence/crash-recovery-pass.log` – log recovery và inode orphan.
- `docs/weekly/W06/evidence/persistence-reboot-pass.log` – PREPARE/VERIFY persistence.
- `docs/weekly/W06/permission-review.md` – lỗi phân quyền phát hiện/sửa.
- `docs/weekly/W06/notes/known-issues.md` – ghi nhận hạn chế W06.

### W07 – UGP-44

- `docs/weekly/W07/evidence/uid-gid-chown-boundary-pass.log`
- `docs/weekly/W07/evidence/directory-permission-pass.log`
- `docs/weekly/W07/evidence/path-cwd-pass.log`
- `docs/weekly/W07/evidence/chmod-boundary-pass.log`
- `docs/weekly/W07/evidence/ownership-reboot-pass.log`
- `docs/weekly/W07/evidence/regression-test-quick.log` – regression 16/16 trước khi UGP-45 được tích hợp.

### W07 – UGP-45

- `docs/weekly/W07/privilege-review.md`
- `user/privtest.c`
- `user/negtest.c`
- Output terminal xác nhận `privtest: ALL PASSED`, `negtest: ALL PASSED` và `make test-quick: 18 passed, 0 failed`.

## 12. Việc còn lại để đóng UGP-47

- Cập nhật trạng thái PR UGP-44 sau khi PR được merge (nếu đã merge sau mốc báo cáo này).
- Giữ nguyên hoặc bổ sung log riêng cho các lần chạy lại nếu nhóm yêu cầu evidence dạng file; không sửa log lịch sử W06.
- Rà soát các mục `NOT VERIFIED` trong `known-limitations.md` và quyết định có cần bổ sung test độc lập hay chấp nhận là giới hạn phạm vi.
- Thực hiện review tài liệu và CI theo quy trình của nhóm.
