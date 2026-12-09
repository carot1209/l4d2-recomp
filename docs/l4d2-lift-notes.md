# Ghi chú Lift — Left 4 Dead 2 (Depot 554)

> Ngày chạy: 2026-12-09 | Công cụ: `tools/lift.py` + `LLVM 23.1.6 llvm-objdump`

## 1. Tổng kết
- **Số module đã nạp (`gameprep`):** 32 (29 module L4D2 + `libgcc_s.so.1` + `libstdc++.so.6` + `hl2_linux` non-PIE).
- **Tổng số hàm dịch sang C:** **135,750 hàm** (17,449,707 lệnh x86) trong **320 shards** (~1,635 MB mã C).
- **Số libc imports trực tiếp:** 477 / 577 imports tổng.
- **Chế độ flags:** Tự động chuyển sang **conservative mode** do 39 địa chỉ `code-pointer root` trong `gameui.so` (13), `serverbrowser.so` (13), `vguimatsurface.so` (13) đọc `zf` tại đầu vào (`jne`, không phải switch case được khôi phục tĩnh).
- **PE plugins (Miles, `bin/linux32/`):**
  - `mssmp3.asi`: 76 hàm, 11,546 lệnh, 0 lỗi.
  - `binkawin.asi`: 79 hàm, 14,369 lệnh, 0 lỗi.
  - `mssmixer.mix`: 86 hàm, 4,833 lệnh, 1 hàm trap (`0x5d72`: `dword ptr cs:[4*eax + @0x10005a2b]`).

## 2. Danh sách 16 hàm `not_compiled` (0.011%)

Mọi hàm chưa dịch sẽ trở thành `rt_trap` nếu bị gọi lúc chạy:

| Nhóm | Số hàm | Địa chỉ / Module | Nguyên nhân | Ghi chú |
|---|---:|---|---|---|
| `xchg` operand form | 4 | `0x17b85199`, `0x17b851a6` (`libstdc++.so.6`) | Dạng `xchg` chưa hỗ trợ | Nằm trong `libstdc++.so.6`, ít khả năng gọi tới. |
| `tzcnt` | 4 | `0x17a030f6`–`0x17a031a0` (`libgcc_s.so.1`) | Lệnh BMI1 `tzcnt` | Đường tối ưu CPU mới trong `libgcc_s`. |
| `fxam` | 6 | `0x17a036a9`–`0x17a05eea` (`libgcc_s.so.1`) | Lệnh x87 `fxam` | Hàm kiểm tra phân loại float hiếm gặp trong `libgcc_s`. |
| `fnstenv` | 1 | `0x17a08b65` (`libgcc_s.so.1`) | Lệnh x87 `fnstenv` | Lưu trạng thái FPU trong `libgcc_s`. |
| `ds` segment | 1 | `0x12e02861` (`engine.so`) | Toán hạng `ds` | Duy nhất 1 hàm trong toàn bộ mã Valve (nếu gọi tới ở G3/G4 sẽ xử lý). |

> **Nhận xét:** Toàn bộ `client.so`, `server.so`, `materialsystem.so`, `shaderapidx9.so`, `shaderapivk.so`, `libtogl.so`, `vphysics.so`, `vscript.so`, `gameui.so`, `vgui2.so`, `vguimatsurface.so`, `matchmaking.so` đều dịch thành công **100% (0 hàm lỗi)** mà chưa cần sửa logic dịch lệnh nào của `lift.py`.
