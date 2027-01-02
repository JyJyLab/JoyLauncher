## Joy Launcher for Android v2.0.1

스위치판 2.0.1 까지의 개선 내용과 터치 조작을 함께 넣은 판입니다.

### 새 기능
- **터치 조작** (컨트롤러가 연결되어 있어도 됨): 목록을 밀어 넘기고, 눌러서 고르고, 고른 것을 다시 눌러 실행. 길게 누르면 옵션, 목록과 엇갈린 방향으로 밀면 이전·다음 카테고리, 화면 아래 도움말의 버튼과 메뉴 창도 누를 수 있음. 게임 화면의 글자 목록은 밀면 선택 막대가 움직이고 화면 끝에서 목록이 넘어감
- **게임 이름 검색**: Y 옵션 → «게임 이름 검색». 모든 카테고리에서 찾음. 띄어쓰기·대소문자·낱말 순서 무관, 한글 초성(ㅅㅍㅁㄹㅇ → 슈퍼 마리오) 가능. B 로 검색 전 자리로 복귀
- **게임 정렬**: 이름 · 최근 실행 · 실행 횟수 · 플레이 시간 순
- **플레이 시간**: 게임 실행부터 런처로 돌아올 때까지를 기록. 게임 목록에서 Y → «이 게임». 기기가 잠든 시간은 빠지고, 게임을 끝내지 않고 다른 앱을 쓴 시간은 들어감 (한 번에 최대 12시간)
- **세이브 백업 · 복원**: 공용 저장소에 있는 에뮬레이터 세이브(원하면 상태 저장까지)를 `/JoyLauncher/backup/` 에 복사하고 되돌림. 복원 전에 지금 세이브를 자동 백업, 수동·자동 각각 최신 5개 보관
  - 안드로이드 11 이상에서 `Android/data` 에 저장하는 에뮬레이터, 3DS, 롬 폴더에 두는 RetroArch 세이브는 백업되지 않음. 중요한 세이브는 PC 로도 복사 필요
- **새 테마 «노안갤러리테마»**: 큰 게임기 그림과 바닥 반사, 옆으로 넘기는 큰 격자. 월스 님 제안

### 바뀐 것
- **화면 컨트롤러 «자동»**: 연결된 컨트롤러가 없을 때만 표시. 컨트롤러가 있는 기기에서는 화면을 눌러도 나타나지 않음 (필요하면 옵션 → 시스템 설정에서 «항상 표시»)
- **시작 방식**: 저장된 게임 목록을 먼저 보여 주고 롬 폴더 확인은 뒤에서. 바뀌었으면 목록을 다시 읽고 알림
- **보기 전환(ZL/ZR) 안내**: 누르면 보기 3개와 지금 보기 설명을 2초간 표시
- **레트로게임갤러리테마 글자·그림 확대**, 기본 테마에 지금 보기 표시 추가. 기존 사용자는 옵션 → 테마 설정 → 테마 선택 → «기본 테마 받기» 로 다시 받아야 적용
- 설정·즐겨찾기·게임 목록 등을 쓰는 도중 꺼져도 이전 내용이나 새 내용이 남게 저장
- **상태·내비게이션 막대 숨김 수정** (1월 3일 재배포): 홈이나 다른 앱에서 런처로 돌아왔을 때 막대가 남던 문제. 먼저 올라온 2.0.1 을 설치했다면 업데이트 알림이 나오지 않으므로 이 apk 를 다시 받아 덮어 설치
- 테마 제작: 스위치판 2.0.1 의 새 문법(바닥 반사, 그림 움직임, 옆 넘김 격자 등) 지원

### English summary
- **Touch** (also with a controller connected): drag lists to scroll, tap to select, tap the selected item again to play. Long press for options, swipe across the list for the previous / next category, and tap hint buttons and menus. In text game lists the selection bar follows the drag and the list scrolls at the edges
- **Search games by name**, **sort** by name / recently played / most launched / play time, and **play time** per game (time until you return to the launcher, device sleep excluded, up to 12 hours per session)
- **Back up · restore saves** found in shared storage to `/JoyLauncher/backup/`. Current saves are backed up before a restore. Emulators that save in `Android/data` (Android 11+), 3DS saves and RetroArch saves kept in ROM folders are not included, so copy important saves to a PC too
- **New theme «Noan Gallery Theme»**, larger text in the Retro Game Gallery Theme (download the stock themes again to get it)
- **On-screen controller «Auto»** now appears only when no controller is connected
- The saved game list is shown first and ROM folders are checked in the background; view switching (ZL/ZR) shows a short guide; record files are written safely; theme syntax of the Switch version 2.0.1 is supported
- Fixed (Jan 3 re-release): the status and navigation bars stayed visible after returning to the launcher. If you installed the earlier 2.0.1, no update notice appears, so download this apk again and install it over the old one
