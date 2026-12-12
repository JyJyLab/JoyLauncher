## Joy Launcher for Android v1.8.0

### 새 기능
- **이 게임 실행기**: 게임 목록에서 Y → «이 게임» → «이 게임 실행기» 로 게임마다 에뮬레이터 지정 (폴더·기종 설정보다 우선, `/JoyLauncher/game_emu.txt` 에 저장)
- **이 게임 롬 삭제**: «롬 파일만(짝 파일 bin·트랙·디스크 포함)» 또는 «롬 + 이 게임의 그림·영상» 삭제, 확인 창에서 한 번 더 확인 (되돌릴 수 없음 · 외장 SD 는 기기에 따라 막힐 수 있음)

### 바뀐 것
- **테마 폴더 .nomedia**: 실행·테마 설치 때 `themes/` 와 각 테마 폴더에 `.nomedia` 를 만들어 갤러리에 테마 그림이 사진으로 보이지 않게 함 (이미 갤러리에 보이는 그림은 갤러리 앱이 다시 읽은 뒤 사라짐)

### English summary
- **Emulator for this game**: in the game list press Y → "This game" → "Emulator for this game" to set a per-game emulator (overrides folder / system settings, saved in `/JoyLauncher/game_emu.txt`)
- **Delete this game's ROM**: delete the ROM files only (with paired bin / track / disc files) or the ROM plus its images and video, after a second confirmation (cannot be undone; external SD may be blocked on some devices)
- **.nomedia in theme folders**: created in `themes/` and every theme folder on start and after installing a theme, so gallery apps no longer list theme images
