#include "i18n.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace {

Lang gLang = Lang::Ko;

// { 한국어, English }
const char *const kTable[][2] = {
    // 검색·정렬·세이브 백업·플레이 시간 (2.0)
    {"최근 실행 순", "Recently played"},
    {"실행 횟수 순", "Most launched"},
    {"플레이 시간 순", "Most played time"},
    {"이름 순", "Name"},
    {"게임 정렬: %s", "Sort games: %s"},
    {"기록 없음", "No record"},
    {"1분 미만", "Under 1 min"},
    {"%d분", "%d min"},
    {"%d시간 %d분", "%d h %d min"},
    {"플레이 시간: %s  ·  실행 %d회", "Play time: %s  ·  Launched %d times"},
    {"%s  ·  파일 %d개  ·  %.1f MB", "%s  ·  %d files  ·  %.1f MB"},
    {"  ·  상태 저장 포함", "  ·  with save states"},
    {"  ·  복원 전 자동", "  ·  auto, before restore"},
    {"지금 백업 (세이브만)", "Back up now (saves only)"},
    {"지금 백업 (세이브 + 상태 저장)", "Back up now (saves + save states)"},
    {"게임 이름 검색", "Search games by name"},
    {"세이브 백업 · 복원", "Back up · restore saves"},
    {"# 게임 정렬: name = 이름 순, recent = 최근 실행 순, count = 실행 횟수 순, time = 플레이 시간 순", "# Game order: name, recent = recently played, count = times launched, time = play time"},
    {"이 백업을 지울까요?", "Delete this backup?"},
    {"이 백업으로 되돌릴까요?", "Restore this backup?"},
    {"지운 백업은 되돌릴 수 없습니다", "A deleted backup cannot be recovered"},
    {"지금 세이브를 먼저 자동 백업한 뒤 덮어씁니다", "Your current saves are backed up first, then overwritten"},
    {"[A] 복원   [X] 백업 지우기   [B] 취소", "[A] Restore   [X] Delete backup   [B] Cancel"},
    {"검색: %s", "Search: %s"},
    {"백업할 세이브를 찾지 못했습니다", "No saves found to back up"},
    {"SD 카드 공간이 부족합니다", "Not enough space on the SD card"},
    {"백업 파일이 손상되었습니다", "The backup is damaged"},
    {"파일을 쓰지 못했습니다 · SD 카드를 확인하세요", "Could not write files · check the SD card"},
    {"지금 세이브를 자동 백업 중...", "Backing up current saves..."},
    {"세이브 백업 중...", "Backing up saves..."},
    {"백업을 취소했습니다", "Backup canceled"},
    {"백업 실패: ", "Backup failed: "},
    {"백업했습니다 (파일 %d개 · %.1f MB)", "Backed up (%d files · %.1f MB)"},
    {" · 읽지 못한 파일 %d개", " · %d files could not be read"},
    {" · 롬 폴더에 저장되는 RetroArch 세이브는 빠짐", " · RetroArch saves kept in ROM folders are not included"},
    {"복원을 취소했습니다", "Restore canceled"},
    {"복원하지 않음 · 지금 세이브의 자동 백업 실패: ", "Not restored · could not back up current saves: "},
    {"복원하지 않음 · 지금 세이브 중 읽지 못한 파일 %d개", "Not restored · %d current save files could not be read"},
    {"세이브 복원 중...", "Restoring saves..."},
    {"복원 중단 · 일부만 되돌렸습니다 (이전 세이브는 '복원 전 자동' 백업에 있음)", "Restore stopped · only partly restored (previous saves are in the 'auto, before restore' backup)"},
    {"복원 실패: ", "Restore failed: "},
    {"세이브를 되돌렸습니다 (파일 %d개)", "Saves restored (%d files)"},
    {"데모: 화면 키보드는 스위치에서만 열립니다", "Demo: the on-screen keyboard opens only on Switch"},
    {"게임 이름 (초성 가능)", "Game name"},
    {"찾은 게임이 없습니다: %s", "No games found: %s"},
    {"백업을 지웠습니다", "Backup deleted"},
    {"백업을 다 지우지 못했습니다", "Could not delete the whole backup"},
    {"롬 폴더가 바뀌어 게임 목록을 새로 읽었습니다", "ROM folders changed · game list reloaded"},
    // 옵션 창·메뉴
    {"홈브루 메뉴 (sphaira)", "Homebrew menu (sphaira)"},
    {"홈브루 메뉴 (nx-hbmenu)", "Homebrew menu (nx-hbmenu)"},
    {"홈브루 메뉴 (%s)", "Homebrew menu (%s)"},
    {"기타 (%s)", "Other (%s)"},
    {"Joy Launcher 를 기본 홈브루 메뉴로 다시 설정 (현재: %s)", "Set Joy Launcher as the default homebrew menu again (current: %s)"},
    {"홈브루 메뉴(sphaira / nx-hbmenu 등)가 없습니다 · SD 의 /switch 에 넣은 뒤 다시 여세요", "No homebrew menu (sphaira / nx-hbmenu etc.) found · put one in /switch on the SD card and try again"},
    {"%s 백업(%s)이 없어 되돌릴 수 없습니다", "Cannot restore: %s backup (%s) not found"},
    {"%s 로 되돌렸습니다", "Restored %s"},
    {"cores.txt [user] 에 적은 코어가 없어 기본 코어로 실행합니다: %s · /retroarch/cores 의 파일 이름을 확인하세요",
     "Cores in cores.txt [user] were not found, so the default core is used: %s · check the file names in /retroarch/cores"},
    {"sphaira 의 «hbmenu 교체» 설정이 다시 켜져 있어 껐습니다 (Joy Launcher 를 기본 메뉴로 유지)",
     "sphaira's \"replace hbmenu\" option was on again and has been turned off (Joy Launcher stays the default menu)"},
    {"기본 홈브루 메뉴가 nx-hbmenu %s 로 바뀌었습니다 (Atmosphere 업데이트 등). 백업: %s · 옵션(Y)에서 다시 설정할 수 있습니다",
     "The default homebrew menu was changed to nx-hbmenu %s (Atmosphere update etc.). Backup: %s · Set it again in Options (Y)"},
    {"기본 홈브루 메뉴가 %s 로 바뀌었습니다 · 옵션(Y)에서 다시 설정할 수 있습니다",
     "The default homebrew menu was changed to %s · Set it again in Options (Y)"},
    {"실패", "failed"},
    {"앨범(애플릿) 모드에서는 게임을 실행할 수 없습니다", "Games can't be started in album (applet) mode"},
    {"R 버튼을 누른 채 게임을 실행해 런처를 여세요", "Open the launcher by holding R while starting a game"},
    {"실행 안 함: 앨범(애플릿) 모드", "Not started: album (applet) mode"},
    {"영상 장면 일괄 추출 (남은 게임 %d개)", "Extract video frames (%d games left)"},
    {"게임 목록 새로 고침 (롬·그림·영상을 넣거나 뺐을 때)", "Refresh game list (after adding or removing ROMs, images, videos)"},
    {"업데이트 설치: v%s (현재 v%s)", "Install update: v%s (current v%s)"},
    {"업데이트 확인 (현재 v%s)", "Check for updates (current v%s)"},
    {"기본", "Default"},
    {"언어 / Language: %s", "Language / 언어: %s"},
    {"자동 (%s)", "Auto (%s)"},
    {"화면 효과 (움직임·전환): %s", "Screen effects (motion, transitions): %s"},
    {"목록 가장자리 흐림: %s", "List edge fade: %s"},
    {"흐림 강도: %d / 5", "Fade strength: %d / 5"},
    {"# 목록 가장자리 흐림 (테마 scroll_mode = edge·center): edge_fade = on/off, edge_fade_level = 1~5 (흐려지는 폭)", "# List edge fade (theme scroll_mode = edge/center): edge_fade = on/off, edge_fade_level = 1~5 (fade width)"},
    {"# 화면 효과: on = 테마의 움직임·화면 전환 사용, off = 끔", "# Screen effects: on = use theme motion and transitions, off = none"},
    {"★ 즐겨찾기", "★ Favorites"},
    {"[A] 적용   [X] 삭제   [B] 닫기   (테마 폴더: /JoyLauncher/themes)", "[A] Apply   [X] Delete   [B] Close   (theme folder: /JoyLauncher/themes)"},
    {"'%s' 테마를 지울까요?", "Delete the theme '%s'?"},
    {"SD 의 /JoyLauncher/themes/%s 폴더가 삭제됩니다", "The folder /JoyLauncher/themes/%s on the SD card will be deleted"},
    {"[A] 삭제   [B] 취소", "[A] Delete   [B] Cancel"},
    {"테마를 지웠습니다: %s", "Theme deleted: %s"},
    {"테마를 다 지우지 못했습니다: %s", "Could not delete the whole theme: %s"},
    {"켜짐 (On)", "On"},
    {"꺼짐 (Off)", "Off"},
    {"최근 실행", "Recently played"},
    {"즐겨찾기한 게임이 없습니다", "No favorite games here"},
    {"실행한 게임이 없습니다", "No played games here"},
    {"전체", "All"},
    {"이 카테고리의 모든 게임", "Every game in this category"},
    {"이 카테고리에서 [-] 버튼으로 즐겨찾기한 게임", "Games you marked with [-] in this category"},
    {"이 카테고리에서 최근에 실행한 순서", "Games you played here, newest first"},
    {"[-] 버튼으로 넣은 게임이 여기에 모입니다", "Press [-] on a game to add it here"},
    {"게임을 실행하면 최근 순서로 여기에 쌓입니다", "Games you play show up here, newest first"},
    {"이 테마는 Joy Launcher v%s 이상이 필요합니다 (지금 v%s)", "This theme needs Joy Launcher v%s or later (now v%s)"},
    {"즐겨찾기", "Favorites"},
    {"홈브루", "Homebrew"},
    {"X 버튼 (홈브루 메뉴 열기): %s", "X button (open homebrew menu): %s"},
    {"PSP 에뮬레이터: %s", "PSP emulator: %s"},
    {"3DS 에뮬레이터: %s", "3DS emulator: %s"},
    {"자동", "Auto"},
    {"# 에뮬레이터: psp_emu = auto/ppsspp/ppsspp-nx, n3ds_emu = auto/dekopon/raikopon (auto = 있는 것 중 앞의 것)", "# Emulators: psp_emu = auto/ppsspp/ppsspp-nx, n3ds_emu = auto/dekopon/raikopon (auto = first installed)"},
    {"# X 버튼: on = 홈브루 메뉴 열기, off = 끔 (잘못 눌러 런처를 벗어나지 않게)", "# X button: on = open the homebrew menu, off = disabled (no leaving the launcher by accident)"},
    {"홈브루 즐겨찾기", "Homebrew Favorites"},
    {"[A] 또는 [-] 넣기 / 빼기   [B] 닫기   (%d개)", "[A] or [-] Add / remove   [B] Close   (%d)"},
    {"홈브루 즐겨찾기에서 뺐습니다", "Removed from Homebrew Favorites"},
    {"SD 의 /switch 에 nro 가 없습니다 · 실행할 nro 를 /switch 아래에 넣으세요", "No nro found under /switch on the SD card · put the nro you want under /switch"},
    {"즐겨찾기에 넣었습니다", "Added to favorites"},
    {"즐겨찾기에서 뺐습니다", "Removed from favorites"},
    {"BGM · 소리 설정", "BGM / sound"},
    {"BGM · 소리 설정 (%s · 볼륨 %d%%)", "BGM / sound (%s · volume %d%%)"},
    {"BGM · 소리 설정 (%s)", "BGM / sound (%s)"},
    {"공통 BGM", "Common BGM"},
    {"테마 BGM", "Theme BGM"},
    {"무음", "Silent"},
    {"공통 BGM (%d곡)  /JoyLauncher/bgm", "Common BGM (%d songs)  /JoyLauncher/bgm"},
    {"테마 BGM (%d곡)  themes/%s/bgm", "Theme BGM (%d songs)  themes/%s/bgm"},
    {"테마 BGM (테마 없음)", "Theme BGM (no theme in use)"},
    {"BGM 볼륨: %d%%", "BGM volume: %d%%"},
    {"BGM 순서: 차례대로", "BGM order: In order"},
    {"BGM 순서: 무작위", "BGM order: Shuffle"},
    {"/JoyLauncher/bgm 폴더에 mp3 또는 ogg 파일을 넣으세요", "Put mp3 or ogg files in /JoyLauncher/bgm"},
    {"/JoyLauncher/themes/%s/bgm 폴더에 mp3 또는 ogg 파일을 넣으세요", "Put mp3 or ogg files in /JoyLauncher/themes/%s/bgm"},
    {"테마를 쓰지 않고 있습니다 (테마 BGM 은 테마 폴더의 bgm 에 넣습니다)", "No theme is in use (Theme BGM goes in the bgm folder of a theme)"},
    {"다음 곡", "Next song"},
    {"기본 테마 %d종 다시 받기 (최신으로)", "Download the %d stock themes again"},
    {"기본 테마 받기 (%d종) ▶", "Download stock themes (%d) ▶"},
    {"기본 테마 받기", "Download stock themes"},
    {"전체 다시 받기 (%d종, 최신으로)", "Download all again (%d, latest)"},
    {"전체 받기 (%d종)", "Download all (%d)"},
    {"설치됨 · 다시 받기", "Installed · download again"},
    {"받기", "Download"},
    {"[A] 받기   [B] 뒤로   (최신 릴리스에서 받습니다)", "[A] Download   [B] Back   (from the latest release)"},
    {"%s 테마를 받았습니다 (파일 %d개) · 테마를 골라 A 로 적용합니다", "Downloaded %s (%d files) · pick it and press A"},
    {"기본 테마 %d종 내려받기", "Download the %d stock themes"},
    {"%s 내려받는 중 (%d/%d)  %.1f / %.1f MB", "Downloading %s (%d/%d)  %.1f / %.1f MB"},
    {"기본 테마 %d종 받음 (전체 %d종) · 실패: ", "Got %d of the %d stock themes · failed: "},
    {"기본 테마 %d종을 받았습니다 (파일 %d개) · 테마를 골라 A 로 적용합니다", "Downloaded the %d stock themes (%d files) · pick one and press A"},
    {"  (사용 중)", "  (in use)"},
    {"PC에서 테마 받기 (FTP)", "Receive themes from PC (FTP)"},
    {"FTP 를 열지 못했습니다: ", "Could not open FTP: "},
    {"FTP: 받은 파일 %d개 · 지운 것 %d개 — 테마를 다시 읽었습니다", "FTP: %d files received · %d removed — themes reloaded"},
    {"PC 를 기다리는 중…", "Waiting for the PC…"},
    {"PC 연결됨", "PC connected"},
    {"[B] 닫기 (받은 테마를 다시 읽음) · 이 화면이 열린 동안만 FTP 가 열립니다", "[B] Close (reload received themes) · FTP is open only while this screen is shown"},
    {"데모: 실행 대신 알림 — ", "Demo: no launch — "},
    {"받은 파일 %d개 · 지운 것 %d개", "%d files received · %d removed"},
    {"테마 빌더 → 파일 → 스위치로 보내기 에 위 주소·포트를 적으세요 (사용자·비밀번호 비움)", "In Theme Builder → File → Send to Switch, enter the address and port above (leave user and password empty)"},
    {"최신 릴리스 확인 중...", "Checking the latest release..."},
    {"내려받은 파일을 열 수 없습니다 · 다시 받아 보세요", "Could not open the downloaded file · try downloading again"},
    {"압축 파일이 손상되었습니다", "The archive is damaged"},
    {"압축을 풀지 못했습니다 · SD 빈 공간을 확인한 뒤 다시 받으세요", "Could not unpack the archive · check free space on the SD card and download again"},
    {"지원하지 않는 압축 방식입니다", "Unsupported compression method"},
    {"테마 파일을 쓸 수 없습니다 · SD 빈 공간을 확인하세요", "Could not write the theme files · check free space on the SD card"},
    {"받은 파일에 테마가 없습니다 · zip 안에 theme.txt 가 든 폴더가 있어야 합니다", "The download contains no theme · the zip needs a folder with theme.txt"},
    {"릴리스에 이 테마가 없습니다", "The release does not have this theme"},
    {"런처를 종료합니다", "Exit the launcher?"},
    {"[A] 종료   [B] 돌아가기", "[A] Exit   [B] Back"},
    {"원래 홈브루 메뉴로 되돌리기", "Restore the original homebrew menu"},
    {"기본 홈브루 메뉴를 Joy Launcher 로 업데이트 (현재: 이전 버전)", "Update the default homebrew menu to this Joy Launcher (current: older version)"},
    {"Joy Launcher 를 기본 홈브루 메뉴로 설정 (현재: %s)", "Set Joy Launcher as the default homebrew menu (current: %s)"},
    {"종료 (HOME)", "Exit (HOME)"},
    {"옵션", "Options"},
    {"[A] 선택   [B] 닫기", "[A] Select   [B] Close"},
    {"[A] 선택   ◀ ▶ 조절   [B] 닫기", "[A] Select   ◀ ▶ Adjust   [B] Close"},
    // 화면
    {"애플릿 모드", "Applet mode"},
    {"[A] 열기     [B] 종료     [X] 홈브루     [Y] 옵션     ▲▼◀▶ 선택",
     "[A] Open     [B] Exit     [X] Homebrew     [Y] Options     ▲▼◀▶ Select"},
    {"[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  [ZL][ZR] 보기  ▲▼◀▶ 선택  [-] 즐겨찾기  [X] 홈브루  [Y] 옵션",
     "[A] Play  [B] Categories  [L][R] Category  [ZL][ZR] View  ▲▼◀▶ Select  [-] Favorite  [X] Homebrew  [Y] Options"},
    {"테마 layout.txt 에 문제가 %d건 있습니다\n테마 폴더의 layout_errors.txt 를 확인하세요",
     "The theme's layout.txt has %d problem(s)\nSee layout_errors.txt in the theme folder"},
    {"[A] 열기     [B] 종료     [X] 홈브루     [Y] 옵션     ▲▼ 선택",
     "[A] Open     [B] Exit     [X] Homebrew     [Y] Options     ▲▼ Select"},
    {"[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  [ZL][ZR] 보기  ◀ ▶ 페이지  [-] 즐겨찾기  [X] 홈브루  [Y] 옵션",
     "[A] Play  [B] Categories  [L][R] Category  [ZL][ZR] View  ◀ ▶ Page  [-] Favorite  [X] Homebrew  [Y] Options"},
    {"%s인", "%sP"},
    {"테마 선택", "Select theme"},
    {"기본 (배경 없음)", "Default (no background)"},
    {"[A] 적용   [B] 닫기   (테마 폴더: /JoyLauncher/themes)", "[A] Apply   [B] Close   (theme folder: /JoyLauncher/themes)"},
    {"영상 장면 추출 중  %d / %d", "Extracting video frames  %d / %d"},
    {"[B] 중지  (추출한 장면은 /JoyLauncher/cache 에 저장)", "[B] Stop  (frames are saved in /JoyLauncher/cache)"},
    {"영상 장면 %d개 추출", "Extracted %d video frames"},
    {", 실패 %d", ", %d failed"},
    {" (중지)", " (stopped)"},
    {"게임 목록을 읽는 중...", "Reading the game list..."},
    {"처음 한 번만 오래 걸립니다. 이후에는 저장된 목록을 바로 씁니다.",
     "This takes a while only the first time. After that the saved list is used right away."},
    {"[B] 종료", "[B] Exit"},
    {"[B] 닫기", "[B] Close"},
    {"[B] 취소", "[B] Cancel"},
    {"게임 목록이 없습니다", "No games found"},
    {"SD 카드의 /roms 폴더(또는 /JoyLauncher/roots.txt)를 확인하세요", "Check the /roms folder on the SD card (or /JoyLauncher/roots.txt)"},
    {"프로그램이 없습니다: ", "Program not found: "},
    {"실행을 예약하지 못했습니다 · 런처를 다시 시작한 뒤 실행하세요", "Could not schedule the launch · restart the launcher and try again"},
    {"ARMSX2-nx 코어 없음 · ARMSX2-nx 에서 게임을 한 번 실행한 뒤 다시", "No ARMSX2-nx core · run one game in ARMSX2-nx first"},
    {"ARMSX2-nx launch.ini 쓰기 실패 · SD 카드를 확인하세요", "Could not write ARMSX2-nx launch.ini · check the SD card"},
    {"이 게임을 실행할 프로그램이 정해지지 않았습니다 · 옵션의 «에뮬레이터 지정» 에서 고르세요", "No program is set to run this game · choose one in Options › Emulator assignment"},
    {"업데이트 확인 중...", "Checking for updates..."},
    {"업데이트 확인 실패: ", "Update check failed: "},
    {"최신 버전입니다 (v%s)", "You have the latest version (v%s)"},
    {"v%s 내려받는 중  %.1f / %.1f MB", "Downloading v%s  %.1f / %.1f MB"},
    {"업데이트 실패: ", "Update failed: "},
    {"v%s 설치 완료. 다시 시작합니다...", "v%s installed. Restarting..."},
    {"설치는 끝났습니다. 런처를 다시 실행해 주세요", "Installed. Please start the launcher again"},
    {"새 버전 v%s: A 를 한 번 더 누르면 내려받아 설치합니다", "New version v%s: press A again to download and install"},
    {"게임 목록을 새로 읽었습니다 (%d개)", "Game list reloaded (%d games)"},
    {"확인: A 를 한 번 더 누르면 실행합니다", "Confirm: press A again to proceed"},
    {"홈브루 메뉴(sphaira / nx-hbmenu)가 없습니다 · SD 의 /switch 에 넣은 뒤 다시 여세요", "Homebrew menu (sphaira / nx-hbmenu) not found · put one in /switch on the SD card and try again"},
    {"새 버전 v%s 이 있습니다  ·  Y 옵션에서 설치", "New version v%s is available  ·  install it from Y Options"},
    // 실행 기록 (launch_log.txt)
    {"# Joy Launcher 실행 기록 (최근 %d개, 최신이 위)", "# Joy Launcher launch log (last %d, newest first)"},
    {"  카테고리: ", "  Category: "},
    {"  롬 파일: ", "  ROM file: "},
    {"  원래 코어: ", "  Original core: "},
    {"(메타데이터에 없음)", "(not in metadata)"},
    {"  선택 방법: ", "  Chosen by: "},
    {"  실행: ", "  Launch: "},
    {"(없음)", "(none)"},
    {"  결과: ", "  Result: "},
    {"실패: 실행 설정 없음 (", "Failed: no launch setting ("},
    {"실행 예약됨", "Launch scheduled"},
    {"실패: ", "Failed: "},
    // settings.txt 설명
    {"# 숨길 코어 (스위치 성능 범위 밖 기종). 비우면 모든 기종 표시", "# Cores to hide (systems beyond the Switch's performance). Empty = show all"},
    {"# 영상 장면: auto = 게임을 볼 때 자동 추출, manual = 메뉴의 일괄 추출만",
     "# Video frames: auto = extract when a game is viewed, manual = only from the batch menu item"},
    {"# 자동 업데이트 확인: on = 시작할 때 새 버전 확인 (설치는 옵션 창에서), off = 끔",
     "# Update check: on = check for a new version at start (install from Options), off = disabled"},
    {"# 언어: auto = 스위치 본체 언어, ko = 한국어, en = English", "# Language: auto = Switch system language, ko = Korean, en = English"},
    {"# 소리 (하나만 남): common = 공통 BGM (/JoyLauncher/bgm 의 mp3·ogg), theme = 테마 BGM (지금 테마 폴더의 bgm), off = 무음",
     "# Sound (one at a time): common = Common BGM (mp3/ogg in /JoyLauncher/bgm), theme = Theme BGM (bgm folder of the current theme), off = silent"},
    {"# BGM: bgm_volume = 0~100, bgm_shuffle = on/off (무작위)", "# BGM: bgm_volume = 0-100, bgm_shuffle = on/off"},
    // 홈브루 메뉴 교체 (hbmenu.cpp)
    {"기타", "Other"},
    {"없음", "None"},
    {"Joy Launcher 를 복사하지 못했습니다 · SD 빈 공간을 확인하세요", "Could not copy Joy Launcher · check free space on the SD card"},
    {"Joy Launcher 가 기본 메뉴입니다", "Joy Launcher is the default menu"},
    {"nx-hbmenu 를 백업하지 못했습니다 · SD 빈 공간을 확인하세요", "Could not back up nx-hbmenu · check free space on the SD card"},
    {"sphaira 를 백업하지 못했습니다 · SD 빈 공간을 확인하세요", "Could not back up sphaira · check free space on the SD card"},
    {"sphaira 설정을 바꾸지 못했습니다 · sphaira 를 한 번 실행한 뒤 다시 하세요", "Could not change the sphaira setting · start sphaira once, then try again"},
    {"기존 메뉴를 백업하지 못했습니다 · SD 빈 공간을 확인하세요", "Could not back up the current menu · check free space on the SD card"},
    {"기본 메뉴로 설정 완료 (이전: %s)", "Set as the default menu (previous: %s)"},
    {"sphaira 로 되돌렸습니다", "Restored sphaira"},
    {"nx-hbmenu 로 되돌렸습니다", "Restored nx-hbmenu"},
    {"이전 메뉴로 되돌렸습니다", "Restored the previous menu"},
    {"/hbmenu.nro 를 바꾸지 못했습니다 · SD 빈 공간을 확인한 뒤 다시 하세요", "Could not replace /hbmenu.nro · check free space on the SD card and try again"},
    {"sphaira 가 없어 되돌릴 수 없습니다", "Cannot restore: sphaira is missing"},
    {"/switch/hbmenu.nro 가 없어 되돌릴 수 없습니다", "Cannot restore: /switch/hbmenu.nro is missing"},
    {"백업 파일이 없어 되돌릴 수 없습니다", "Cannot restore: no backup file"},
    {"되돌릴 메뉴 정보가 없습니다", "No menu to restore"},
    // 업데이트 (updater.cpp)
    {"네트워크를 준비하지 못했습니다 (curl) · 런처를 다시 시작하세요", "Could not start networking (curl) · restart the launcher"},
    {"네트워크 오류: ", "Network error: "},
    {"아직 배포된 버전이 없습니다", "No release has been published yet"},
    {"서버 응답 ", "Server response "},
    {"네트워크를 사용할 수 없습니다 · 인터넷 연결을 확인하세요", "Network is not available · check the internet connection"},
    {"릴리스 정보를 읽을 수 없습니다 · 잠시 뒤 다시 확인하세요", "Could not read the release information · try again later"},
    {"내려받을 파일이 없습니다", "No file to download"},
    {"릴리스에 %s 가 없습니다", "The release has no %s"},
    {"임시 파일을 만들 수 없습니다 · SD 빈 공간을 확인하세요", "Could not create a temporary file · check free space on the SD card"},
    {"취소했습니다", "Cancelled"},
    {"내려받기 실패: ", "Download failed: "},
    {"내려받기 실패 (응답 %d)", "Download failed (response %d)"},
    {"파일 크기가 맞지 않습니다", "File size does not match"},
    {"검증 정보(SHA-256)가 없어 설치하지 않았습니다", "Not installed: no SHA-256 checksum"},
    {"받은 파일이 손상되었습니다 (SHA-256 불일치) · 다시 받으세요", "The download is damaged (SHA-256 mismatch) · download it again"},
    {"파일을 바꾸지 못했습니다 · 런처를 다시 시작한 뒤 다시 설치하세요", "Could not replace the file · restart the launcher and install again"},
    {"런처는 업데이트했지만 기본 홈브루 메뉴(/hbmenu.nro) 교체에 실패했습니다. "
     "옵션 창의 \"기본 홈브루 메뉴를 Joy Launcher 로 업데이트\" 로 다시 시도하세요",
     "The launcher was updated, but replacing the default homebrew menu (/hbmenu.nro) failed. "
     "Try again with \"Update the default homebrew menu\" in Options"},
    // 런처가 정한 기종 이름 (롬팩 메타데이터 없이 폴더로 추정한 카테고리)
    {"아케이드 (FBA2012)", "Arcade (FBA2012)"},
    {"아케이드 (FBNeo)", "Arcade (FBNeo)"},
    {"아케이드 (MAME)", "Arcade (MAME)"},
    {"드림캐스트", "Dreamcast"},
    {"게임보이", "Game Boy"},
    {"패미컴", "Famicom"},
    {"슈퍼패미컴", "Super Famicom"},
    {"메가드라이브", "Mega Drive"},
    {"마스터시스템", "Master System"},
    {"게임기어", "Game Gear"},
    {"PC엔진", "PC Engine"},
    {"원더스완", "WonderSwan"},
    {"네오지오 포켓", "Neo Geo Pocket"},
    {"새턴", "Saturn"},
    {"아타리 링크스", "Atari Lynx"},
    {"버추얼보이", "Virtual Boy"},
    // 옵션 창 분류 (1.3.2 초안)
    {"롬 및 홈브루 설정  (새로 고침 · 홈브루 즐겨찾기 · 홈브루 메뉴 실행)", "ROMs & homebrew  (refresh · favorites · launch menus)"},
    {"테마 설정  (현재: %s)", "Theme settings  (current: %s)"},
    {"시스템 설정  (BGM · 소리 · X 버튼 · 기본 홈브루 메뉴)", "System settings  (BGM · X button · default homebrew menu)"},
    {"롬 및 홈브루 설정", "ROMs & homebrew"},
    {"테마 설정", "Theme settings"},
    {"시스템 설정", "System settings"},
    {"테마 선택 (현재: %s)", "Choose theme (current: %s)"},
    {"홈브루 즐겨찾기 목록 관리 (%d개)", "Manage Homebrew Favorites (%d)"},
    {"실행: %s", "Launch: %s"},
    {"[A] 열기   [B] 닫기", "[A] Open   [B] Close"},
    {"[A] 선택   [B] 뒤로", "[A] Select   [B] Back"},
    {"[A] 선택   ◀ ▶ 조절   [B] 뒤로", "[A] Select   ◀ ▶ Adjust   [B] Back"},
};

// 실행 기록의 "선택 방법" 문구 조각
const char *const kHowParts[][2] = {
    {"메타데이터 없음, ", "no metadata, "},
    {"폴더 이름/확장자로 추정", "guessed from folder name/extension"},
    {"메타데이터의 nro 그대로", "nro from metadata as-is"},
    {"같은 이름 코어", "core with the same name"},
    {"코어 이름으로 기종 판단", "system judged from the core name"},
    {"MAME 롬셋 목록으로 선택", "chosen by the MAME romset list"},
    {"cores.txt [user] 무시: 코어 없음", "cores.txt [user] ignored: core not found"},
    {"기종 판단", "system detected"},
    {"에뮬레이터 지정 (바꾼 기종 %d개)", "Emulator assignment (%d systems changed)"},
    {"에뮬레이터 지정", "Emulator assignment"},
    {"%s 실행기", "%s launcher"},
    {"기종 추가", "Add system"},
    {"기종 추가…", "Add system…"},
    {"NRO 고르기", "Choose NRO"},
    {"자동", "Auto"},
    {"자동 (%s)", "Auto (%s)"},
    {"NRO 직접 선택…", "Choose NRO manually…"},
    {"SD 에서 nro 파일 고르기", "Pick an nro file on the SD card"},
    {"RetroArch 코어", "RetroArch core"},
    {"직접 고른 NRO", "Manually chosen NRO"},
    {"코어 없음", "No core"},
    {"코어 %d개", "%d cores"},
    {"◀ 상위 폴더", "◀ Parent folder"},
    {"[A] 실행기 고르기   [X] 자동으로 되돌리기   [B] 닫기", "[A] Choose launcher   [X] Reset to auto   [B] Close"},
    {"[A] 지정   [B] 뒤로", "[A] Assign   [B] Back"},
    {"[A] 이 기종 지정   [B] 뒤로", "[A] Assign this system   [B] Back"},
    {"[A] 열기 / 고르기   [B] 뒤로", "[A] Open / choose   [B] Back"},
    {"보이지 않는 기종은 자동 · 개별 에뮬은 /switch 아래 2단계에서 찾음", "Systems not listed use auto · standalone emulators are found up to 2 levels under /switch"},
    {"롬 경로를 받지 않는 NRO 는 에뮬만 켜질 수 있음", "An NRO that does not take a ROM path may open without the game"},
    {"지정함 · 롬 경로를 받지 않는 NRO 는 에뮬만 켜질 수 있습니다", "Assigned · an NRO that does not take a ROM path may open without the game"},
    {"cores.txt 는 더 쓰지 않습니다 (옵션 \"에뮬레이터 지정\" 으로 대체, 파일은 cores.txt.old)", "cores.txt is no longer used (replaced by Options \"Emulator assignment\", file kept as cores.txt.old)"},
    {"옮긴 기종: %s", "Moved systems: %s"},
    {"롬 폴더 설정 (기종·예외 에뮬, 수동 %d개)", "ROM folder settings (system · emulator exception, %d manual)"},
    {"에뮬레이터 지정 (기종별, 바꾼 기종 %d개)", "Emulator assignment (per system, %d changed)"},
    {"롬 및 에뮬 설정  (롬 폴더 · 에뮬레이터 지정)", "ROM & emulator settings  (ROM folders · emulator assignment)"},
    {"홈브루 설정  (홈브루 즐겨찾기 · 실행)", "Homebrew settings  (homebrew favorites · launch)"},
    {"롬 및 에뮬 설정", "ROM & emulator settings"},
    {"롬 새로고침 (롬·그림·영상을 넣거나 뺐을 때)", "Refresh ROMs (after adding or removing ROMs, images, videos)"},
    {"홈브루 설정", "Homebrew settings"},
    {"새 버전 v%s 이 있습니다 (현재 v%s)  ·  Y 옵션에서 설치", "New version v%s is available (current v%s)  ·  install from Y Options"},
    {"[A] 확인", "[A] OK"},
    {"목록에 안 보이는 폴더 찾기…", "Find folders missing from the list…"},
    {"목록에 안 보이는 폴더 찾기", "Find folders missing from the list"},
    {"기종을 몰라 빠진 폴더 등", "e.g. folders skipped for unknown system"},
    {"롬 루트", "ROM root"},
    {"폴더 직접 선택…", "Choose a folder…"},
    {"SD 의 다른 상위 폴더", "Another parent folder on the SD card"},
    {"안 보이는 폴더 · %s", "Missing folders · %s"},
    {"찾을 폴더 고르기", "Choose where to search"},
    {"▶ 이 폴더에서 찾기", "▶ Search this folder"},
    {"%s  ·  파일 %d개 · .%s", "%s  ·  %d files · .%s"},
    {"[A] 이 위치에서 찾기   [B] 뒤로", "[A] Search here   [B] Back"},
    {"[A] 기종·에뮬 지정   [B] 뒤로", "[A] Set system / emulator   [B] Back"},
    {"3단계 깊이까지 안 보이는 폴더 없음", "No missing folders within 3 levels"},
    {"3단계 깊이까지 · 지정하면 그 폴더는 항상 읽음", "Up to 3 levels · assigned folders are always read"},
    {"기종 모름", "unknown system"},
    {"제외 기종", "excluded system"},
    {"실행기 없음", "no launcher"},
    {"확장자 불일치", "extension mismatch"},
    {"목록 파일 하위", "under a list file folder"},
    {"숨김 지정", "set to hidden"},
    {"롬 폴더 설정 (수동 지정 %d개)", "ROM folder settings (%d manual)"},
    {"롬 폴더 설정", "ROM folder settings"},
    {"%s 기종", "%s system"},
    {"%s 예외 실행기", "%s exception launcher"},
    {"숨김", "Hidden"},
    {"숨김 (목록에서 뺌)", "Hide (remove from list)"},
    {"수동 · %s", "Manual · %s"},
    {"자동 · %s", "Auto · %s"},
    {"인식 안 됨", "Not recognized"},
    {"자동 · 인식 안 됨", "Auto · not recognized"},
    {"  ·  에뮬 예외: %s", "  ·  emulator exception: %s"},
    {"  ·  예외 폴더 %d개", "  ·  %d exception folders"},
    {"게임 기종", "Game system"},
    {"이 폴더만 다른 에뮬 (예외)", "Different emulator for this folder (exception)"},
    {"없음 (기종 설정: %s)", "None (system setting: %s)"},
    {"없음 (기종 설정 따름)", "None (follow system setting)"},
    {"[A] 폴더 설정   [X] 자동으로 되돌리기   [B] 닫기", "[A] Folder settings   [X] Reset to auto   [B] Close"},
    {"[A] 바꾸기   [X] 자동 / 없음으로   [B] 뒤로", "[A] Change   [X] Auto / none   [B] Back"},
    {"기본은 자동 · 필요한 폴더만 기종·에뮬 예외 지정 (하위 폴더에도 적용)", "Auto by default · set system or emulator exception only where needed (applies to subfolders)"},
    {"실행기 우선순위: 폴더 예외 → 기종별 지정 → 자동", "Launcher priority: folder exception → per-system → auto"},
    {"  실행기 결정: ", "  Launcher chosen by: "},
    {"폴더 예외", "folder exception"},
    {"기종 지정", "system setting"},
    {"옮기지 못한 항목: %s", "Not moved: %s"},
    // 이 게임: 게임별 실행기 (#69) · 롬 삭제 (#70)
    {"이 게임", "This game"},
    {"이 게임: %s", "This game: %s"},
    {"이 게임 실행기: %s", "Emulator for this game: %s"},
    {"지정 없음 (폴더·기종 설정 따름)", "Not set (follow folder / system setting)"},
    {"이 게임 실행기 · %s", "Emulator for this game · %s"},
    {"이 게임의 실행기를 정했습니다", "Emulator for this game set"},
    {"게임 지정", "game setting"},
    {"이 게임 롬 삭제…", "Delete this game's ROM…"},
    {"롬 삭제", "Delete ROM"},
    {"롬 파일만 삭제 (짝 파일 포함: bin·트랙·디스크)", "Delete ROM files only (with paired bin / track / disc files)"},
    {"롬 + 이 게임의 그림·영상 삭제", "Delete ROM + this game's images and video"},
    {"'%s' 롬을 지울까요?", "Delete the ROM of '%s'?"},
    {"롬·짝 파일과 이 게임의 그림·영상이 SD 에서 삭제됩니다 · 되돌릴 수 없습니다", "ROM, paired files and this game's images / video will be deleted from the SD card · cannot be undone"},
    {"롬과 짝 파일(bin·트랙·디스크)이 SD 에서 삭제됩니다 · 되돌릴 수 없습니다", "ROM and paired files (bin / tracks / discs) will be deleted from the SD card · cannot be undone"},
    {"[A] 삭제   [B] 취소", "[A] Delete   [B] Cancel"},
    {"목록에서 이 게임을 찾지 못했습니다", "This game was not found in the list"},
    {"롬 파일을 열 수 없어 지우지 못했습니다 · 한글 이름 파일은 PC 에서 지우세요", "Cannot open the ROM file, not deleted · delete files with non-ASCII names on a PC"},
    {"롬 파일을 지우지 못했습니다 (읽기 전용이거나 사용 중)", "Could not delete the ROM file (read-only or in use)"},
    {"삭제했습니다 (파일 %d개)", "Deleted (%d files)"},
    {" · 지우지 못한 파일 %d개", " · %d files not deleted"},
    {"실행기 우선순위: 게임 지정 → 폴더 예외 → 기종별 지정 → 자동", "Launcher priority: per-game → folder exception → per-system → auto"},
    {"# 숨길 코어 (쉼표 구분, 예: flycast,yabause). 비우면 모든 기종 표시", "# Cores to hide (comma separated, e.g. flycast,yabause). Empty = show all systems"},
    // 1.8 (#54) 추가 기종
    {"아타리 2600", "Atari 2600"}, {"아타리 5200", "Atari 5200"}, {"아타리 7800", "Atari 7800"}, {"아타리 재규어", "Atari Jaguar"},
    {"아타리 ST", "Atari ST"}, {"콜레코비전", "ColecoVision"}, {"인텔리비전", "Intellivision"}, {"벡트렉스", "Vectrex"},
    {"오디세이2", "Odyssey 2"}, {"네오지오 CD", "Neo Geo CD"}, {"포켓몬 미니", "Pokémon mini"}, {"게임&워치", "Game & Watch"},
    {"코모도어 64", "Commodore 64"}, {"아미가", "Amiga"}, {"ZX 스펙트럼", "ZX Spectrum"}, {"암스트라드 CPC", "Amstrad CPC"},
};

const std::unordered_map<std::string, const char *> &Map() {
    static std::unordered_map<std::string, const char *> m = [] {
        std::unordered_map<std::string, const char *> r;
        for (const auto &p : kTable) r[p[0]] = p[1];
        return r;
    }();
    return m;
}

}  // namespace

void SetLang(Lang l) { gLang = l; }
Lang CurrentLang() { return gLang; }

Lang SystemLang() {
#ifdef __SWITCH__
    Lang out = Lang::Ko;
    if (R_SUCCEEDED(setInitialize())) {
        u64 code = 0;
        SetLanguage sl;
        if (R_SUCCEEDED(setGetSystemLanguage(&code)) && R_SUCCEEDED(setMakeLanguage(code, &sl)))
            out = sl == SetLanguage_KO ? Lang::Ko : Lang::En;
        setExit();  // 서비스는 바로 닫는다 (다음 nro 로 새지 않게)
    }
    return out;
#else
    const char *l = getenv("JOY_LANG");
    if (!l) l = getenv("LANG");
    return l && strncmp(l, "ko", 2) == 0 ? Lang::Ko : Lang::En;
#endif
}

static const std::map<std::string, std::string> *gOvKo = nullptr, *gOvEn = nullptr;
void SetStringOverrides(const std::map<std::string, std::string> *ko, const std::map<std::string, std::string> *en) {
    gOvKo = ko && !ko->empty() ? ko : nullptr;
    gOvEn = en && !en->empty() ? en : nullptr;
}
// 영어 화면: [strings.en], 한국어 화면: [strings]
const char *StringOverride(const char *key) {
    const auto *m = gLang == Lang::En ? gOvEn : gOvKo;
    if (!key || !m) return nullptr;
    auto it = m->find(key);
    return it != m->end() ? it->second.c_str() : nullptr;
}

const char *T(const char *ko) {
    if (const char *o = StringOverride(ko)) return o;
    if (gLang == Lang::Ko || !ko) return ko;
    auto it = Map().find(ko);
    return it != Map().end() ? it->second : ko;
}

std::string T(const std::string &ko) {
    if (const char *o = StringOverride(ko.c_str())) return o;
    if (gLang == Lang::Ko) return ko;
    auto it = Map().find(ko);
    if (it != Map().end()) return it->second;
    // 실행 기록의 선택 방법처럼 여러 조각을 이어 붙인 문구
    std::string s = ko;
    for (const auto &p : kHowParts) {
        size_t pos = s.find(p[0]);
        if (pos != std::string::npos) s.replace(pos, strlen(p[0]), p[1]);
    }
    return s;
}

std::string Fmt(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return buf;
}
