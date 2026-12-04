# UGP-45 – Rà soát lỗi vượt quyền (Root và Setuid)

## 1. Kiểm soát quyền kill

- Sửa kkill() trong kernel/proc.c: khi tìm thấy tiến trình đích, kiểm tra UID của tiến trình gọi.
- Chỉ root được kill mọi tiến trình; người dùng thường chỉ kill được tiến trình có cùng RUID.
- Ngăn người dùng thường kill tiến trình của root hoặc của người dùng khác, kể cả init (PID 1).

## 2. Kiểm soát quyền mknod

- Sửa sys_mknod() trong kernel/sysfile.c: từ chối ngay (trả -1) nếu uid != 0, đặt trước begin_op().
- Chỉ root được tạo file thiết bị, kể cả khi người dùng thường có quyền ghi thư mục. init vẫn tạo console bình thường vì chạy bằng root.

## 3. Kiểm thử bảo mật

- Thêm user/privtest.c, kiểm tra: kill tiến trình của root / của user khác / của chính mình / của init, mknod bởi user thường và bởi root, và setuid(0) bởi user thường.
- Dùng lại user/negtest.c (tuần 6) để xác minh chown, chmod, việc xóa bit setuid khi chown / ghi / O_TRUNC, exec file setuid và ruid sau exec.

## 4. Tích hợp kiểm thử

- Thêm $U/_privtest vào UPROGS và privtest vào TESTS_FAST trong Makefile.
- Thêm test_privtest trong test-xv6.py.
- Chạy bằng make test-quick và make test.

## 5. Hạn chế đã biết

- Không có bit setgid; gid không đổi sau exec.
- Không có saved-uid: tiến trình setuid-root đã hạ quyền thì không lấy lại được root.
- Quy tắc kill là "root hoặc cùng RUID", đơn giản hơn Unix.
- Hard link tới file setuid được phép (giống Unix), vì không cho sửa nội dung hay nâng quyền.
