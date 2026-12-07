## Joy Launcher for Android v1.7.0

### 바뀐 것
- **세로 모드 (허용 테마만)**: 아카이브플레이·벽골김씨 테마는 휴대폰을 세로로 돌리면 세로 구성(`layout_9x16.txt`)으로 바뀜 — 위·아래 막대 고정, 좌우 이동 목록은 상하 이동, 가로 배열은 세로 배열. 세로 구성이 없는 테마는 가로 고정
- **스위치속스위치 4:3·1:1**: 4:3 기기(`layout_4x3.txt`)·정사각 기기(`layout_1x1.txt`, RG Rotate 등) 전용 구성
- **가로·세로 전환 때 화면 깨짐·앱 꺼짐 수정**: 화면 효과를 켠 채 회전하면 화면이 갈라지거나 꺼지던 문제 (회전 이벤트를 그리기 스레드에서 처리)
- 목록 가장자리 흐림 자르기 영역을 화면 안으로 제한 (일부 GPU 화면 깨짐 방지)
- 테마 만들기: 화면비별 구성 파일 `layout_9x16.txt`(세로)·`layout_4x3.txt` 지원 (문서 «테마 레이아웃»)

※ 이미 받은 기본 테마에는 새 구성 파일이 없으므로 옵션 → 테마 → «기본 테마 받기» 에서 다시 받으세요.

### English summary
- Portrait mode for themes that allow it (ArchivePlay, WallStreetKim): rotating the phone switches to `layout_9x16.txt` (bars pinned top/bottom, horizontal lists become vertical); other themes stay landscape
- Switch-in-Switch theme layouts for 4:3 and 1:1 screens
- Fixed screen corruption / crash when rotating with screen effects on (window events now handled on the render thread)
- Edge-fade clip area kept on screen (fixes corruption on some GPUs)
- Theme authors: per-aspect `layout_9x16.txt` (portrait) and `layout_4x3.txt`
- Re-download the stock themes (Options → Theme → «Download stock themes») to get the new layout files
