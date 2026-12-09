# Nhật ký tiến độ port Left 4 Dead 2 lên iPhone 11

- **2026-12-09 | G0:** Khảo sát `source-recomp`, phát hiện A13 thiếu BC texture (rơi về OpenGL/gl4es) và trần Jetsam ~2 GB trên iPhone 11 (4 GB RAM).
- **2026-12-09 | G1:** Quét 32 module ELF32 i386 của Depot `554`, thêm profile `l4d2` (`VEngineCvar007`, `libstdc++.so.6`/`libgcc_s.so.1`), lift 135,750 hàm (320 shards + 3 PE plugins Miles), 324/324 file pass `clang -target arm64-apple-ios17.0 -Wall -Wextra -Werror`.
- **2026-12-09 | G2:** Build thành công `Left4Dead2-unsigned.ipa` (127 MB) trên GitHub Actions `macos-15` (run `48285244052`, 51m17s, lưu đủ 4 cache), cài lên iPhone 11 (iOS 26) bằng Sideloadly và mở chạy được `hl2_linux::main`.
- **2026-12-09 | G3 Vòng 1:** `game.log` đầu tiên dừng tại `guest trap at 0x17b84e00` do lệch địa chỉ `prep/` giữa Windows và macOS CI (`gameprep.py` sort theo full path thay vì filename). Đã cố định thứ tự `libgcc_s.so.1`/`libstdc++.so.6` trong `gameprep.py` và xuất `Desktop\prep` khớp 100% với IPA đang cài trên iPhone 11.
