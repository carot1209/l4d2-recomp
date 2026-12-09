# Ghi chú Steam — Left 4 Dead 2 (iOS offline stub)

- **Commit `33e27f2`:** Thêm shim `SteamAPI_Init` (đi qua `InitSafe`) và `SteamAPI_IsSteamRunning` (trả `true`) vì L4D2 dùng Steam SDK cũ hơn Portal 2 / HL2.
- **Vòng 5 (iOS offline stub):** L4D2 gọi `STEAMTIMELINE_INTERFACE_V001::slot3` (`SetTimelineGameMode`, Steam Game Recording mới trong SDK 1.60+, không có trong SDK 1.53a). Đã thêm nhánh stub trả `0` an toàn trên iOS (`TARGET_OS_IPHONE`) trong `runtime/steam.c` cho 4 interface không có trong SDK 1.53a và không cần ở chế độ offline iOS:
  - `STEAMTIMELINE_INTERFACE_*`
  - `STEAMREMOTEPLAY_INTERFACE_*`
  - `SteamGameCoordinator*`
  - `SteamGameStats*`
