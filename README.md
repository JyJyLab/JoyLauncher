# Joy Launcher

**한국어** | [English](README.en.md)

닌텐도 스위치용 홈브루 게임 런처입니다. 안드로이드용 **페가수스(Pegasus) 롬 모음**을 SD 카드에 그대로 복사하면 `metadata.pegasus.txt` 를 읽어 카테고리별로 보여 주고, 고른 게임을 **RetroArch 코어 / PPSSPP** 로 바로 실행합니다.

> ☕ **후원 / Sponsor** — 국내 [크티(ctee)](https://ctee.kr/place/jayjay) · 해외 [GitHub Sponsors](https://github.com/sponsors/Angler-JJ-Lee) · [Buy Me a Coffee](https://buymeacoffee.com/jyjy)
> 조이런처가 도움이 되었다면 후원으로 응원해 주세요. 시험용 기기 구입과 개발 시간 확보에 쓰입니다. (유료 판매는 하지 않습니다 / no paid version, donations only)

> **안드로이드판**도 있습니다: 같은 테마를 그대로 쓰는 안드로이드용 Joy Launcher — 이 저장소의 [`android` 브랜치](https://github.com/JyJyLab/JoyLauncher/tree/android), 릴리스는 태그 `android-v…` (스위치판 릴리스는 태그 `v…`)

![카테고리 화면](docs/images/01_categories.png)

## 특징
- 롬 폴더 이름·확장자로 기종을 판단해 스위치 에뮬(RetroArch 코어·PPSSPP·DraStic·NetherSX2·ARMSX2-NX·Dekopon 등)로 실행. 기종별 에뮬 지정·폴더별 기종·에뮬 예외 지정 (목록 파일의 안드로이드용 에뮬 지정은 쓰지 않음)
- 보조 프로그램 **JoyRomName**(PC): 스위치가 못 읽는 한글 롬 이름을 로마자로 정리 (릴리스 `romname-v…`)
- 목록 파일이 없어도 기종별 폴더의 롬을 자동 인식, ES-DE 설정 팩(`ES-DE/gamelists`·`downloaded_media`) 지원 — 폴더마다 섞어 써도 됨
- 박스·화면 사진, 화면 사진이 없으면 미리보기 영상에서 장면 추출
- 카테고리별 배경 테마, 테마 팩 8종 포함(**기본테마 · 레트로테마 · 벽골김씨테마 · 레트로게임갤러리테마 · 아카이브플레이테마 · 스위치속스위치테마 · 스위치속스위치테마 다크 · 노안갤러리테마**), 실행 기록, 게임 목록 캐시(빠른 시작)
- 테마의 `layout.txt` 로 화면 구성 바꾸기: 기종 카드 격자, 박스 사진 격자, 요소 위치·글꼴·색, 내 그림·글자 추가
- 테마 확장 문법(v1.1.0~): 칸 안 요소, 조건(`visible_if`·`hidden_if`), 자리표, `[strings]` 문구 바꾸기, ES-DE 기종 이름 자동 연결
- 화면 효과: 부드러운 목록 이동, 가로·세로 캐러셀 목록, 화면 전환(fade·slide), 배경 서서히 바뀜 (옵션 → 테마 설정에서 끄기 가능)
- **테마 빌더 (PC, 윈도우·리눅스)**: 스위치 화면 그대로 보며 테마 만들기, FTP 로 스위치에 보내기 — [docs/테마_빌더.md](docs/테마_빌더.md)
- 런처의 **PC에서 테마 받기 (FTP)** 화면으로 SD 카드를 빼지 않고 테마 받기, 테마 선택 창에서 테마 지우기
- 게임 목록 보기 탭(ZL·ZR): 전체 · 즐겨찾기 · 최근 실행
- 나만의 카테고리(`/JoyLauncher/categories.txt`): 카테고리 묶기·숨기기, 모든 테마에서 쓰는 내 그림 폴더
- NDS 게임은 DraStic 스위치판(`/switch/DrasticDS.nro`)이 있으면 그것으로 실행
- 홈브루 즐겨찾기: 옵션 → 롬 및 홈브루 설정에서 고른 nro 게임(포팅 게임 등)을 카테고리 맨 위에 모아 실행
- 즐겨찾기(− 버튼), 한국어 / 영어 화면, HOME 화면과 같은 배터리 표시
- 배경 음악: 공통 BGM(`/JoyLauncher/bgm`) 또는 **테마 BGM**(테마 폴더의 `bgm`) 중 선택 (v1.2.0~)
- 스위치에 RetroArch 코어(또는 개별 에뮬)가 있는 기종의 게임을 표시 (1.8.0 부터 숨김 기본값 없음, 게임별 실행기 지정·롬 삭제)
- **깃헙 릴리스 자동 업데이트** (Y 옵션 → 업데이트) — 런처 본체만 바뀝니다. 테마 팩은 테마 설정 창의 "기본 테마 받기" (전체 또는 하나씩) 또는 릴리스 zip 으로

## 릴리스 (같은 저장소, 태그로 구분)

| 프로그램 | 태그 | 받을 파일 |
|---|---|---|
| 조이런처 스위치 | `v…` | `JoyLauncher_<버전>.zip` (런처 + 기본 테마) |
| 조이런처 안드로이드 | `android-v…` | `JoyLauncher.apk` |
| 테마 빌더 (PC) | `builder-v…` | `JoyThemeBuilder_win64_<버전>.zip` · `_linux_x86_64_<버전>.tar.gz` |
| JoyRomName (PC, 한글 롬 이름 정리) | `romname-v…` | `JoyRomName_<버전>_windows.zip` · `_linux.zip` |

## 설치
1. [Releases](https://github.com/JyJyLab/JoyLauncher/releases) 에서 최신 `JoyLauncher_<버전>.zip` 을 받아 `switch/` 와 `JoyLauncher/` 를 SD 카드 루트에 복사
2. 스위치용 RetroArch(코어 포함)와 PPSSPP 를 설치
3. 롬 모음을 `/roms` 에 복사하고 앨범(홈브루 메뉴)에서 Joy Launcher 실행
   - 롬 파일·폴더 이름은 영문(ASCII)을 권장합니다 (한글 이름은 목록에서 빠지거나 깨질 수 있음)
   - ES-DE 팩은 롬을 `/roms`, `ES-DE/gamelists`·`downloaded_media` 를 `/ES-DE` 에 복사

자세한 사용법: [docs/설명서.md](docs/설명서.md) · English: [docs/manual-en.md](docs/manual-en.md)

나만의 테마 추가·제작: [docs/테마_만들기.md](docs/테마_만들기.md) · English: [docs/theme-guide-en.md](docs/theme-guide-en.md)

테마로 화면 구성 바꾸기(격자 화면·위치·글꼴·색, `layout.txt`): [docs/테마_레이아웃.md](docs/테마_레이아웃.md) · English: [docs/theme-layout-en.md](docs/theme-layout-en.md)

## 빌드
- 스위치: devkitPro (devkitA64, libnx) + portlibs `switch-sdl2 switch-sdl2_image switch-sdl2_ttf switch-sdl2_mixer switch-ffmpeg switch-curl switch-dav1d` → `make`
- 데스크톱 테스트(리눅스): `make -f Makefile.linux` (SDL2, SDL2_mixer, FFmpeg, libcurl 개발 패키지)
- 테마 빌더(PC): `cd builder && make` (리눅스, SDL2·SDL2_image·SDL2_ttf 개발 패키지 → `builder/build/joythemebuilder`) · `make WIN=1` (윈도우 교차 빌드, mingw-w64 `x86_64-w64-mingw32-g++-posix` + SDL2 mingw 개발 파일 `builder/third_party/sdl-mingw` 또는 `SDLW=<경로>` → `builder/build-win/JoyThemeBuilder.exe`)
- 테마 팩: 기본테마 `python3 tools/make_joybasic.py` (Pillow) → `themes/JoyBasic` · 레트로테마 `tools/make_retropack.py <응애팩 테마 Resource 폴더>` → `themes/RetroPack` · 벽골김씨테마 그림 `tools/make_byeokgolkim.py <원본 폴더>` → `themes/ByeokgolKim`
- 릴리스: `vX.Y.Z` 태그를 올리면 GitHub Actions 가 빌드해 릴리스(`joylauncher.nro`, `.sha256`, zip)를 만듭니다. 런처의 자동 업데이트는 최신 릴리스를 사용합니다.

## 기여자

| 기여자 | 기여도 |
|---|---|
| **월스트리트킴** (레트로게임 갤러리) | 70% |

## 후원

조이런처가 도움이 되었다면 후원으로 응원해 주세요. 시험용 기기 구입과 개발 시간 확보에 쓰입니다.

- 국내: [크티(ctee)](https://ctee.kr/place/jayjay) — 카드·간편결제
- 해외 / International: [Buy Me a Coffee](https://buymeacoffee.com/jyjy) — 가입 없이 카드 결제 / no account needed
- 해외 / International: [GitHub Sponsors](https://github.com/sponsors/Angler-JJ-Lee)

## 라이선스
- Joy Launcher: GPL-3.0 (`LICENSE`) — GPL 로 빌드된 FFmpeg 를 정적 링크하므로
- 나눔고딕 글꼴: SIL Open Font License 1.1 (`OFL.txt`)
- stb_image_write: Public Domain / MIT
- 롬·BIOS 는 포함하지 않습니다.
- 테마 팩: **기본테마**(`themes/JoyBasic`)는 자체 제작으로 자유롭게 쓰고 고칠 수 있습니다. **레트로테마**(`themes/RetroPack`)는 응애팩 테마 그림 발췌, **벽골김씨테마**(`themes/ByeokgolKim`)는 벽골김씨 님이 ES-DE 테마 Canvas(Siddy212, CC0 1.0)를 바탕으로 구성한 테마이며 글꼴은 Cafe24 Ohsquare air·Noto Sans KR Bold(SIL OFL 1.1) 입니다. 두 팩의 게임기 사진·로고·상표의 권리는 각 권리자에게 있고, 런처의 GPL 과는 별개입니다. **레트로게임갤러리테마**(`themes/DcGall`)는 글꼴 Noto Sans KR (SIL OFL 1.1, `fonts/OFL-NotoSansKR.txt`), 아이콘 ES-DE 테마 Canvas(Siddy212, CC0)이며, "dcinside" 글자는 패러디 표기로 디시인사이드와 관계없습니다. **아카이브플레이테마**(`themes/ArchivePlay`)는 글꼴 Noto Sans KR (SIL OFL 1.1)·Nimbus Sans (URW, AGPL-3 + 글꼴 예외), 기종 카드는 시안을 바탕으로 새로 만든 그림이며 게임기 외형·로고·상표의 권리는 각 권리자에게 있습니다 (`licenses/`). **스위치속스위치테마**(`themes/SwitchInSwitch`, 다크판 `SwitchInSwitchDark`)는 월스트리트김 님 제작, 기종 그림·로고 Horizon ES-DE 테마(CC BY-NC-SA, 비상업), 글꼴 Noto Sans KR (SIL OFL 1.1), 닌텐도 스위치 화면 디자인·상표의 권리는 닌텐도에 있는 비공식 팬메이드입니다 (`licenses/`). **노안갤러리테마**(`themes/NoanGallery`)는 월스 님의 제안을 바탕으로 만들었고, 게임기 그림·로고는 아카이브플레이테마(레갤 월스트리트김) 기반, 전시장 배경은 AI 생성, 글꼴 Noto Sans KR (SIL OFL 1.1) 입니다. (각 폴더의 `README.txt`)
- 테마 빌더 라이브러리: Horizon·Iconic 그림은 CC BY-NC-SA (비상업·저작자 표시·같은 조건, `library/<세트>/CREDITS-LICENSE.txt`)
