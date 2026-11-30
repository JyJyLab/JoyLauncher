## Joy Launcher for Android v1.5.0

스위치판과 테마를 함께 쓰는 Joy Launcher 의 안드로이드판입니다. 이 소스는 `android` 브랜치입니다.

### 바뀐 것
- **업데이트 알림**: 새 버전이 있으면 실행할 때마다 알림 창을 띄웁니다 ([A] 확인). 받기는 지금처럼 옵션(Y) → «새 버전 받기» 링크
- 같은 저장소에 스위치판 · 테마 빌더 · JoyRomName 릴리스가 함께 있어도 안드로이드판(`android-v…`) 릴리스만 찾도록 목록 범위를 넓힘
- 버전 번호를 스위치판과 맞춤 (스위치판 v1.5.0 의 에뮬레이터 지정 기능은 스위치 전용 — 안드로이드판은 지금처럼 목록 파일의 에뮬 지정을 따름)
- 테마 빌더는 별도 릴리스 `builder-v1.5.0` — 빌더로 만든 테마는 두 판 공통

### English summary
- **Update notice** on every start while a newer Android release exists ([A] OK); download from Options → «Get new version» as before
- Looks only at Android releases (`android-v…`) even with Switch / builder / JoyRomName releases in the same repository
- Version number matches the Switch release; theme builder is now its own release `builder-v1.5.0`
