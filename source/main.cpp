// Joy Launcher (안드로이드): 롬 폴더(페가수스 metadata.pegasus.txt · ES-DE gamelist.xml · 롬 파일만)를 읽어
// 카테고리(플랫폼)별로 보여 주고, 에뮬레이터 앱을 게임 파일과 함께 실행한다 (emulators.cpp).
// 설정·테마는 공용 저장소 루트의 /JoyLauncher (themes/<테마>/ 에 카테고리별 배경·로고):
// 스위치판(JyJyLab/JoyLauncher)과 폴더 구성·테마 문법이 같아 테마를 그대로 서로 쓸 수 있다.
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <strings.h>
#include <fstream>
#include <iterator>
#include <deque>
#include <list>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#ifndef _WIN32
#include <unistd.h>
#endif
#include <vector>

#include "apps.h"
#include "bgm.h"
#include "emulators.h"
#include "esde.h"
#include "ftpserver.h"
#include "i18n.h"
#include "layout.h"
#include "libwatch.h"
#include "overlay.h"
#include "pegasus.h"
#include "platform.h"
#include "romfiles.h"
#include "safefile.h"
#include "savebackup.h"
#include "textsearch.h"
#include "touch.h"
#include "uistyle.h"
#include "updater.h"
#include "userdata.h"
#include "video.h"

static std::string gRoot = "roms";         // 데스크톱 시험판: --root (안드로이드는 저장소에서 롬 폴더를 찾음)
// gHome (설정·상태·테마 폴더, 안드로이드: <공용 저장소>/JoyLauncher) 은 userdata.cpp

// 화면 좌표 크기 (캔버스). 기본 1280x720, 테마의 [theme] canvas 로 바뀜 (정사각 화면용 layout_1x1.txt 는 기본 720x720)
static int W = 1280, H = 720;
static float gOutAspect = 1280.0f / 720.0f;  // 기기 화면의 가로/세로 (UpdateScale 이 갱신)
static int PopW(int w) { return std::min(w, W - 32); }  // 팝업 폭: 좁은 캔버스에서는 화면 안으로
static const SDL_Color kWhite = {235, 235, 240, 255};
static const SDL_Color kGrey = {150, 150, 165, 255};
static const SDL_Color kAccent = {255, 196, 64, 255};
static const SDL_Color kDark = {20, 20, 26, 255};
static const SDL_Color kSel = {70, 70, 96, 255};
static const int kRowH = 42, kRows = 13;

// 옵션 창(Y)의 항목
enum class MenuAct { Theme, FtpRecv, Video, Refresh, Update, Language, Effects, BgmMenu, SoundCommon, SoundTheme, SoundVideo, SoundOff, BgmVolume, BgmOrder, BgmNext, AppFav, EmuPick, SwapAB, Overlay, RootPick, Exit, EdgeFade, EdgeFadeLevel,
                     CatRom, CatTheme, CatSystem,
                     CatGame, GameEmu, GameDelete, GameDelRom, GameDelAll,
                     Info, Search, Sort, CatBackup, BackupNow, BackupAll, BackupItem };  // Cat* = 옵션 창 맨 위의 분류 (A 로 그 분류 창), 이 게임 (A49 실행기 · A50 롬 삭제)
struct MenuItem {
    std::string label;
    MenuAct act;
    bool on = false;  // 켜져 있는 상태 (BGM 재생 중 등): 초록색 글자
    std::string arg;  // BackupItem: 백업 폴더
};
// 켜짐 초록색은 메뉴 창 꾸밈(uistyle.cpp MenuStyle::on)
static std::vector<MenuItem> gMenu;      // 옵션 창 맨 위: 롬 및 앱 설정 · 테마 설정 · 시스템 설정 · 언어 · 업데이트 · 종료
static std::vector<MenuItem> gRomMenu;   // 롬 및 앱 설정: 게임 목록 새로 고침 · 롬 폴더 설정 · 앱 즐겨찾기 목록 관리 · 에뮬레이터 선택
static std::vector<MenuItem> gThemeMenu; // 테마 설정: 테마 선택 · 화면 효과 · 미리보기 영상 · PC에서 테마 받기
static std::vector<MenuItem> gSysMenu;   // 시스템 설정: BGM · 소리 설정 · A·B 버튼 바꾸기 · 화면 컨트롤러
static std::vector<MenuItem> gBgmMenu;  // BGM · 소리 설정 창 (X 버튼, 또는 옵션 창에서)
static std::vector<MenuItem> gGameMenu;  // 이 게임 (게임 목록에서 Y): 실행기 고르기 · 롬 삭제 (A49·A50)
static std::vector<MenuItem> gDelMenu;   // 롬 삭제 범위: 롬만 · 롬 + 그림·영상
static std::vector<MenuItem> gBackupMenu;  // 세이브 백업 · 복원: 지금 백업 둘 · 저장된 백업들 (arg = 백업 폴더)
static std::vector<BackupInfo> gBackups;   // 저장된 백업 (분류 창을 열 때·작업 뒤에 다시 읽음)
static int gSort = 0;  // 게임 정렬: 0 이름(목록 순서) / 1 최근 실행 / 2 실행 횟수 / 3 플레이 시간
static const char *const kSortIds[] = {"name", "recent", "count", "time"};
// 게임 목록에서 옵션을 연 게임 (A49·A50). file 이 비면 "이 게임" 분류 없음
struct GameCtx { std::string file, title; };
static GameCtx gGameCtx;
static bool gDemo = false;  // 데스크톱 시험판의 데모 창 (--demo): 게임·앱 실행 대신 알림, 업데이트 확인 안 함
static std::string gThemeName;  // 현재 테마 폴더 이름 ("" = 기본)
static std::string ThemeTitle(const std::string &folder);  // 테마의 화면 이름
static bool gVideoOn = true;                // 설정: 고른 게임의 미리보기 영상 재생 (video)
static std::string gAutoUpdate = "on";      // on: 시작할 때 깃헙에서 새 버전 확인 (받기는 옵션 창의 링크로)
static bool gUpdateFound = false;           // 새 버전을 찾았는지
static UpdateInfo gUpdate;
static std::string gLanguage = "auto";      // auto: 기기 언어, ko, en
static Lang gSystemLang = Lang::Ko;         // 기기 언어 (시작할 때 한 번 읽음)
static bool gSwapAB = false;                // 설정: A·B 의 선택·취소를 서로 바꿈 (swap_ab)
static std::string gOverlayMode = "auto";   // 설정: 화면 컨트롤러 auto(컨트롤러가 없을 때) / on(항상) / off(끔)
static bool gTouchUi = false;              // 마지막 입력이 터치 (메뉴의 ◀ ▶ 를 누를 수 있게 보여 줌)
static bool gPadStartSelect = false;        // 지금 쓰는 컨트롤러가 닌텐도 계열이 아님: [+] [-] 를 START·SELECT 로 표시
// 설정: 소리 선택 (sound). 넷 중 하나만 난다 — common 공통 BGM(/JoyLauncher/bgm) / theme 테마 BGM(지금 테마 폴더의 bgm)
// / video 미리보기 영상의 소리 / off 무음
static std::string gSound = "video";
static bool gBgmLive = false;               // 시작 준비가 끝남 (그 전과 데스크톱 스냅샷에서는 오디오를 열지 않음)
static int gBgmVolume = 60;                 // 0~100
static bool gBgmShuffle = false;
static bool gEffects = true;      // 설정: 화면 효과 (effects=on/off)
static bool gEdgeFade = true;     // 설정: 목록 가장자리 흐림 (edge_fade=on/off, v1.5.2)
static int gEdgeFadeLevel = 3;    // 설정: 흐림 강도 1~5 (흐려지는 폭 ×0.5 ×0.75 ×1 ×1.5 ×2)
// 테마의 흐림 폭에 옵션(켬/끔·강도)을 적용
static int EdgeFadePx(int w) {
    static const float kMul[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
    return gEdgeFade && w > 0 ? std::max(1, (int)(w * kMul[std::max(1, std::min(5, gEdgeFadeLevel)) - 1])) : 0;
}
static bool gAnimAllowed = true;  // 데스크톱 스냅샷에서는 끔
static bool AnimOn() { return gEffects && gAnimAllowed; }
static float Ease(float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    return 1 - (1 - t) * (1 - t) * (1 - t);
}
static float Approach(float cur, float target, float dt, int ms) {
    if (ms <= 0) return target;
    cur += (target - cur) * (1 - expf(-dt / (ms / 3.0f)));
    return fabsf(target - cur) < 0.002f ? target : cur;
}

static void ApplyLanguage() {
    SetLang(gLanguage == "ko" ? Lang::Ko : gLanguage == "en" ? Lang::En : gSystemLang);
}

// 소리 선택에 따른 BGM 곡 폴더 ("" = 없음): 공통 = /JoyLauncher/bgm, 테마 = 지금 테마 폴더의 bgm
static std::string BgmDir(const std::string &mode) {
    if (mode == "common") return gHome + "/bgm";
    if (mode == "theme" && !gThemeName.empty()) return gHome + "/themes/" + gThemeName + "/bgm";
    return "";
}

// 소리 선택·테마가 바뀌었을 때: 곡 폴더를 다시 읽고(달라졌으면 그 곡으로) BGM 을 켜거나 끈다
static void ApplyBgm() {
    if (!gBgmLive) return;
    bool bgm = gSound == "common" || gSound == "theme";
    BgmScan(bgm ? BgmDir(gSound) : "");
    BgmConfigure(bgm, gBgmVolume, gBgmShuffle);
}

static const char *SoundLabel() {
    return gSound == "common" ? T("공통 BGM") : gSound == "theme" ? T("테마 BGM") : gSound == "video" ? T("영상 소리") : T("무음");
}

static std::string LanguageLabel() {
    std::string sys = gSystemLang == Lang::Ko ? "한국어" : "English";
    std::string v = gLanguage == "ko" ? "한국어" : gLanguage == "en" ? "English" : Fmt(T("자동 (%s)"), sys.c_str());
    return Fmt(T("언어 / Language: %s"), v.c_str());
}

static const char *OverlayLabel() {
    return gOverlayMode == "on" ? T("항상 표시") : gOverlayMode == "off" ? T("끔") : T("자동 (컨트롤러가 없을 때)");
}
static std::string SortLabel() {
    const char *v = gSort == 1 ? T("최근 실행 순") : gSort == 2 ? T("실행 횟수 순") : gSort == 3 ? T("플레이 시간 순") : T("이름 순");
    return Fmt(T("게임 정렬: %s"), v);
}
static std::string PlayTimeLabel(const std::string &file) {
    auto t = gPlayTime.find(file);
    auto c = gPlay.find(file);
    long long min = t == gPlayTime.end() ? 0 : t->second / 60;
    std::string v = t == gPlayTime.end() ? std::string(T("기록 없음"))
                    : min < 1 ? std::string(T("1분 미만"))
                    : min < 60 ? Fmt(T("%d분"), (int)min) : Fmt(T("%d시간 %d분"), (int)(min / 60), (int)(min % 60));
    return Fmt(T("플레이 시간: %s  ·  실행 %d회"), v.c_str(), c == gPlay.end() ? 0 : c->second.count);
}
static std::string BackupLabel(const BackupInfo &b) {
    std::string when = b.name;  // 2026-12-24_153012 -> 2026-12-24 15:30
    if (when.size() >= 17 && when[10] == '_') when = when.substr(0, 10) + " " + when.substr(11, 2) + ":" + when.substr(13, 2);
    std::string v = Fmt(T("%s  ·  파일 %d개  ·  %.1f MB"), when.c_str(), b.files, b.bytes / 1048576.0);
    if (b.states) v += T("  ·  상태 저장 포함");
    if (b.autoMade) v += T("  ·  복원 전 자동");
    return v;
}

static std::vector<std::string> RootsTxtFolders();

static void BuildMenu() {
    const char *onOff[2] = {T("꺼짐 (Off)"), T("켜짐 (On)")};
    int nRoots = (int)RootsTxtFolders().size();
    std::string theme = gThemeName.empty() ? T("기본") : ThemeTitle(gThemeName);
    // 롬 및 앱 설정
    gRomMenu.clear();
    gRomMenu.push_back({T("게임 목록 새로 고침 (롬·그림·영상을 넣거나 뺐을 때)"), MenuAct::Refresh});
    gRomMenu.push_back({Fmt(T("롬 폴더 설정 (등록 %d개)"), nRoots), MenuAct::RootPick});
    gRomMenu.push_back({Fmt(T("앱 즐겨찾기 목록 관리 (%d개)"), (int)gAppFav.size()), MenuAct::AppFav, !gAppFav.empty()});
    gRomMenu.push_back({T("에뮬레이터 선택 (지금 카테고리)"), MenuAct::EmuPick});
    // 테마 설정
    gThemeMenu.clear();
    gThemeMenu.push_back({Fmt(T("테마 선택 (현재: %s)"), theme.c_str()), MenuAct::Theme});
    gThemeMenu.push_back({Fmt(T("화면 효과 (움직임·전환): %s"), onOff[gEffects]), MenuAct::Effects, gEffects});
    gThemeMenu.push_back({Fmt(T("목록 가장자리 흐림: %s"), onOff[gEdgeFade]), MenuAct::EdgeFade, gEdgeFade});
    gThemeMenu.push_back({Fmt(T("흐림 강도: %d / 5"), gEdgeFadeLevel), MenuAct::EdgeFadeLevel});
    gThemeMenu.push_back({Fmt(T("미리보기 영상 재생: %s"), onOff[gVideoOn]), MenuAct::Video, gVideoOn});
    gThemeMenu.push_back({T("PC에서 테마 받기 (FTP)"), MenuAct::FtpRecv});
    // 시스템 설정. BGM · 소리 설정 창: 소리는 넷 중 하나 (● = 지금 고른 것), 아래는 BGM 볼륨·순서
    bool bgmMode = gSound == "common" || gSound == "theme";
    gSysMenu.clear();
    gSysMenu.push_back({bgmMode ? Fmt(T("BGM · 소리 설정 (%s · 볼륨 %d%%)"), SoundLabel(), gBgmVolume) : Fmt(T("BGM · 소리 설정 (%s)"), SoundLabel()),
                        MenuAct::BgmMenu, bgmMode});
    gSysMenu.push_back({Fmt(T("A·B 버튼 바꾸기 (선택 ↔ 취소): %s"), onOff[gSwapAB]), MenuAct::SwapAB, gSwapAB});
    gSysMenu.push_back({Fmt(T("화면 컨트롤러 (터치): %s"), OverlayLabel()), MenuAct::Overlay, gOverlayMode == "on"});
    gBgmMenu.clear();
    auto mode = [](const char *id, const std::string &label, MenuAct act) {
        bool cur = gSound == id;
        gBgmMenu.push_back({(cur ? "● " : "○ ") + label, act, cur});
    };
    mode("common", Fmt(T("공통 BGM (%d곡)  /JoyLauncher/bgm"), BgmCountIn(BgmDir("common"))), MenuAct::SoundCommon);
    mode("theme", gThemeName.empty() ? std::string(T("테마 BGM (테마 없음)"))
                                     : Fmt(T("테마 BGM (%d곡)  themes/%s/bgm"), BgmCountIn(BgmDir("theme")), gThemeName.c_str()),
         MenuAct::SoundTheme);
    mode("video", T("영상 소리 (미리보기 영상)"), MenuAct::SoundVideo);
    mode("off", T("무음"), MenuAct::SoundOff);
    gBgmMenu.push_back({Fmt(T("BGM 볼륨: %d%%"), gBgmVolume), MenuAct::BgmVolume});
    gBgmMenu.push_back({gBgmShuffle ? T("BGM 순서: 무작위") : T("BGM 순서: 차례대로"), MenuAct::BgmOrder});
    if (bgmMode && BgmCountIn(BgmDir(gSound)) > 0) gBgmMenu.push_back({T("다음 곡"), MenuAct::BgmNext});
    // 이 게임 (A49·A50)
    gGameMenu.clear();
    gDelMenu.clear();
    if (!gGameCtx.file.empty()) {
        std::string v = EmuGameValue(gGameCtx.file);
        gGameMenu.push_back({Fmt(T("이 게임 실행기: %s"), v.empty() ? T("지정 없음 (폴더·기종 설정 따름)") : v.c_str()), MenuAct::GameEmu, !v.empty()});
        gGameMenu.push_back({PlayTimeLabel(gGameCtx.file), MenuAct::Info});
        gGameMenu.push_back({T("이 게임 롬 삭제…"), MenuAct::GameDelete});
        gDelMenu.push_back({T("롬 파일만 삭제 (짝 파일 포함: bin·트랙·디스크)"), MenuAct::GameDelRom});
        gDelMenu.push_back({T("롬 + 이 게임의 그림·영상 삭제"), MenuAct::GameDelAll});
    }
    gBackupMenu.clear();
    gBackupMenu.push_back({T("지금 백업 (세이브만)"), MenuAct::BackupNow});
    gBackupMenu.push_back({T("지금 백업 (세이브 + 상태 저장)"), MenuAct::BackupAll});
    for (const auto &b : gBackups) gBackupMenu.push_back({BackupLabel(b), MenuAct::BackupItem, false, b.dir});
    // 맨 위: (이 게임) · 검색 · 정렬 · 분류 셋 · 세이브 백업 + 언어 · 업데이트 · 종료
    gMenu.clear();
    if (!gGameCtx.file.empty()) gMenu.push_back({Fmt(T("이 게임: %s"), gGameCtx.title.c_str()), MenuAct::CatGame});
    gMenu.push_back({T("게임 이름 검색"), MenuAct::Search});
    gMenu.push_back({SortLabel(), MenuAct::Sort, gSort != 0});
    gMenu.push_back({T("롬 및 앱 설정  (새로 고침 · 롬 폴더 · 앱 즐겨찾기 · 에뮬레이터)"), MenuAct::CatRom});
    gMenu.push_back({Fmt(T("테마 설정  (현재: %s)"), theme.c_str()), MenuAct::CatTheme});
    gMenu.push_back({T("시스템 설정  (BGM · 소리 · A·B 버튼 · 화면 컨트롤러)"), MenuAct::CatSystem});
    gMenu.push_back({T("세이브 백업 · 복원"), MenuAct::CatBackup});
    gMenu.push_back({LanguageLabel(), MenuAct::Language});
    if (UpdaterEnabled())
        gMenu.push_back({gUpdateFound ? Fmt(T("새 버전 v%s 받기 (현재 v%s)"), gUpdate.version.c_str(), CurrentVersion())
                                      : Fmt(T("업데이트 확인 (현재 v%s)"), CurrentVersion()),
                         MenuAct::Update});
    gMenu.push_back({T("종료"), MenuAct::Exit});
}
// 옵션 창의 단계: 0 = 맨 위, 1 = 롬 및 앱 설정, 2 = 테마 설정, 3 = 시스템 설정, 4 = 이 게임, 5 = 롬 삭제 범위, 6 = 세이브 백업
static std::vector<MenuItem> &OptItems(int cat) {
    return cat == 1 ? gRomMenu : cat == 2 ? gThemeMenu : cat == 3 ? gSysMenu : cat == 4 ? gGameMenu : cat == 5 ? gDelMenu : cat == 6 ? gBackupMenu : gMenu;
}
static const char *OptTitle(int cat) {
    return cat == 1 ? T("롬 및 앱 설정") : cat == 2 ? T("테마 설정") : cat == 3 ? T("시스템 설정") : cat == 4 ? T("이 게임") : cat == 5 ? T("롬 삭제") : cat == 6 ? T("세이브 백업 · 복원") : T("옵션");
}
static int OptCatOf(MenuAct m) {
    return m == MenuAct::CatRom ? 1 : m == MenuAct::CatTheme ? 2 : m == MenuAct::CatSystem ? 3 : m == MenuAct::CatGame ? 4 : m == MenuAct::GameDelete ? 5 : m == MenuAct::CatBackup ? 6 : 0;
}
static int OptParent(int cat) { return cat == 5 ? 4 : 0; }  // 분류 창에서 B 로 돌아갈 단계

// ---------------------------------------------------------------- 기기 화면 배율
// 화면은 늘 1280x720 좌표로 그린다 (테마의 좌표 그대로, SDL 이 기기 화면에 맞춰 늘림).
// 다만 글자와 줄여 올리는 그림은 기기의 실제 해상도로 만들어 늘린 화면에서도 또렷하게 한다.
// gScale = 실제 점 / 화면 좌표. 1.0 (1280x720 화면) 이면 예전과 점 하나까지 같다.
static float gScale = 1.0f;
// 자르기 영역을 화면(캔버스) 안으로 줄여 건다. 빈 영역이면 false (그리지 않음).
// 흐림 띠에 쓰던 ±4000 영역은 배율 2 기기에서 실제 픽셀 1만 6천 이상이 되어 GPU 가위 영역 한도(보통 16384)를 넘음
// → 일부 GPU(갤럭시 SM-S948N)에서 자르기가 무시·어긋나 화면이 띠 모양으로 깨지고 그 상태가 남음 (A47, 2026-12-07)
static bool ClipOnScreen(SDL_Renderer *r, SDL_Rect c);
static int ToPx(int v) { return gScale == 1.0f ? v : (int)lroundf(v * gScale); }      // 화면 좌표 → 실제 점

// 창 이벤트(크기 바뀜·최소화 등)는 렌더 스레드에서만 SDL 에 넘긴다 (A47).
// 안드로이드는 회전 때 자바 UI 스레드가 창 이벤트를 보내는데, SDL 렌더러의 이벤트 감시가 그 스레드에서
// 렌더 대상을 바꾸고(화면 효과로 그림 대상이 잡혀 있으면) 쌓인 그리기 명령을 실행한다 → 다른 스레드에서 GL 호출
// (EGL_BAD_ACCESS) + 렌더 스레드와 명령 큐 경쟁 → 화면 깨짐·SDL_SetRenderTarget 안에서 꺼짐.
// 다른 스레드의 창 이벤트는 거르고 모아 두었다가, 렌더 스레드가 이벤트를 읽기 직전에 다시 넣는다
static SDL_threadID gMainTid = 0;
static SDL_mutex *gWinEvMx = nullptr;
static std::vector<SDL_Event> gWinEvLater;
static int SDLCALL DeferForeignWindowEvents(void *, SDL_Event *e) {
    if (e->type != SDL_WINDOWEVENT || !gWinEvMx || SDL_ThreadID() == gMainTid) return 1;
    SDL_LockMutex(gWinEvMx);
    gWinEvLater.push_back(*e);
    SDL_UnlockMutex(gWinEvMx);
    return 0;
}
static void WindowEventsInit() {
    gMainTid = SDL_ThreadID();
    gWinEvMx = SDL_CreateMutex();
    SDL_SetEventFilter(DeferForeignWindowEvents, nullptr);
}
static void ReplayWindowEvents() {
    if (!gWinEvMx) return;
    std::vector<SDL_Event> v;
    SDL_LockMutex(gWinEvMx);
    v.swap(gWinEvLater);
    SDL_UnlockMutex(gWinEvMx);
    for (auto &e : v) SDL_PushEvent(&e);  // 이 스레드에서 다시 넣으면 렌더러 감시도 이 스레드에서 돈다
}
static int FromPx(int px) { return gScale == 1.0f ? px : (int)lroundf(px / gScale); }  // 실제 점 → 화면 좌표
static bool ClipOnScreen(SDL_Renderer *r, SDL_Rect c) {
    int x0 = std::max(c.x, 0), y0 = std::max(c.y, 0), x1 = std::min(c.x + c.w, W), y1 = std::min(c.y + c.h, H);
    if (x1 <= x0 || y1 <= y0) return false;
    SDL_Rect k = {x0, y0, x1 - x0, y1 - y0};
    SDL_RenderSetClipRect(r, &k);
    return true;
}
static int FontH(TTF_Font *f) { return FromPx(TTF_FontHeight(f)); }
static int FontAsc(TTF_Font *f) { return FromPx(TTF_FontAscent(f)); }
// 실제 해상도로 만든 그림(글자·버튼)을 화면 좌표 (x, y) 에, 실제 점에 딱 맞춰 그린다 (반 점에 걸려 흐려지지 않게).
// src: 그림 안에서 그릴 자리 (실제 점, nullptr = 전체)
static void CopyPx(SDL_Renderer *r, SDL_Texture *t, const SDL_Rect *src, int x, int y) {
    int pw, ph;
    if (src) { pw = src->w; ph = src->h; }
    else SDL_QueryTexture(t, nullptr, nullptr, &pw, &ph);
    if (gScale == 1.0f) {
        SDL_Rect d = {x, y, pw, ph};
        SDL_RenderCopy(r, t, src, &d);
        return;
    }
    SDL_FRect d = {roundf(x * gScale) / gScale, roundf(y * gScale) / gScale, pw / gScale, ph / gScale};
    SDL_RenderCopyF(r, t, src, &d);
}

struct TextCache {
    SDL_Renderer *r = nullptr;
    std::map<std::string, SDL_Texture *> map;
    void Clear() {
        for (auto &kv : map) SDL_DestroyTexture(kv.second);
        map.clear();
    }
    SDL_Texture *Get(TTF_Font *f, const std::string &s, SDL_Color c, int wrap = 0) {
        if (s.empty()) return nullptr;
        char key[64];
        snprintf(key, sizeof(key), "%p|%02x%02x%02x|%d|", (void *)f, c.r, c.g, c.b, wrap);
        std::string k = key + s;
        auto it = map.find(k);
        if (it != map.end()) return it->second;
        if (map.size() > 800) Clear();
        SDL_Surface *surf = wrap > 0 ? TTF_RenderUTF8_Blended_Wrapped(f, s.c_str(), c, ToPx(wrap))
                                     : TTF_RenderUTF8_Blended(f, s.c_str(), c);
        if (!surf) return nullptr;
        SDL_Texture *t = SDL_CreateTextureFromSurface(r, surf);
        SDL_FreeSurface(surf);
        map[k] = t;
        return t;
    }
};

// ---------------------------------------------------------------- 그림 파일 읽기
// SDL2_image 로 읽고, 못 읽는 형식(webp·avif 등 — 페가수스 JoiPlay 목록의 그림)은 기기의 그림 해석기로 (안드로이드)
static SDL_Surface *LoadImageFile(const std::string &path) {
    SDL_Surface *s = IMG_Load(path.c_str());
    if (!s) s = plat::DecodeImage(path, 2048);
    return s;
}

// ---------------------------------------------------------------- 그림 읽기 스레드
// 파일 읽기·풀기·줄이기는 스레드에서, 텍스처 만들기는 메인에서 (SDL 렌더러는 메인 스레드 전용).
// 큰 그림을 넘길 때 화면이 멈칫하지 않게 한다. 데스크톱 스냅샷·테마 빌더는 바로 읽음 (gAsyncImg = false)
struct ImgJob {
    std::string key, path;
    int w = 0, h = 0;
    bool cover = false, thumb = false;
    void *cache = nullptr;
    Uint32 tick = 0, seq = 0;  // 요청한 프레임 (최근 프레임 것부터), 요청 순서
};
struct ImgDone { ImgJob job; SDL_Surface *s = nullptr; };
static bool gAsyncImg = false;
static Uint32 gFrameTick = 0;
static void ImgRequest(const ImgJob &j);

// 박스아트 텍스처 LRU 캐시
struct ImageCache {
    SDL_Renderer *r = nullptr;
    std::map<std::string, SDL_Texture *> map;
    std::list<std::string> order;
    size_t cap = 40;
    SDL_Texture *Find(const std::string &p) {
        auto it = map.find(p);
        if (it == map.end()) return nullptr;
        order.remove(p);
        order.push_front(p);
        return it->second;
    }
    SDL_Texture *Load(const std::string &p) {
        if (p.empty()) return nullptr;
        if (SDL_Texture *t = Find(p)) return t;
        if (map.count(p)) return nullptr;  // 읽기에 실패했던 그림: 다시 읽지 않음
        if (gAsyncImg) {
            ImgJob j;
            j.key = j.path = p;
            j.cache = this;
            ImgRequest(j);
            return nullptr;
        }
        SDL_Surface *s = LoadImageFile(p);
        SDL_Texture *t = s ? SDL_CreateTextureFromSurface(r, s) : nullptr;
        if (s) SDL_FreeSurface(s);
        return Insert(p, t);
    }
    SDL_Texture *Insert(const std::string &p, SDL_Texture *t) {
        if (map.count(p)) {  // 이미 있음 (같은 그림을 두 번 받음)
            if (t) SDL_DestroyTexture(t);
            return Find(p);
        }
        map[p] = t;  // 실패도 기록해 재시도 방지
        order.push_front(p);
        while (order.size() > cap) {
            std::string old = order.back();
            order.pop_back();
            if (map[old]) SDL_DestroyTexture(map[old]);
            map.erase(old);
        }
        return t;
    }
    void Clear() {
        for (auto &kv : map)
            if (kv.second) SDL_DestroyTexture(kv.second);
        map.clear();
        order.clear();
    }
};

// 큰 그림을 정수 배율로 줄인다 (면적 평균). 표시 크기의 2배 이상일 때만. 원본은 해제하고 새 것을 돌려준다
static SDL_Surface *ShrinkSurface(SDL_Surface *src, int k) {
    if (k < 2) return src;
    SDL_Surface *c = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
    if (!c) return src;
    int nw = c->w / k, nh = c->h / k;
    SDL_Surface *d = nw > 0 && nh > 0 ? SDL_CreateRGBSurfaceWithFormat(0, nw, nh, 32, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (!d) { SDL_FreeSurface(c); return src; }
    for (int y = 0; y < nh; y++) {
        Uint8 *out = (Uint8 *)d->pixels + y * d->pitch;
        for (int x = 0; x < nw; x++) {
            unsigned r = 0, g = 0, b = 0, al = 0;
            for (int j = 0; j < k; j++) {
                const Uint8 *in = (const Uint8 *)c->pixels + (y * k + j) * c->pitch + x * k * 4;
                for (int i = 0; i < k; i++, in += 4) {
                    r += in[0] * in[3]; g += in[1] * in[3]; b += in[2] * in[3]; al += in[3];  // 투명한 점의 색이 섞이지 않게
                }
            }
            out[x * 4 + 0] = al ? r / al : 0;
            out[x * 4 + 1] = al ? g / al : 0;
            out[x * 4 + 2] = al ? b / al : 0;
            out[x * 4 + 3] = al / (k * k);
        }
    }
    SDL_FreeSurface(c);
    SDL_FreeSurface(src);
    return d;
}

// 표시 크기에 맞춰 줄여 올리는 그림 캐시 (테마 아이콘·칸 바탕·격자의 박스 사진).
// 큰 그림을 그대로 올리면 메모리를 많이 쓰고 줄여 그릴 때 거칠게 보인다.
struct ThumbCache {
    struct Item { SDL_Texture *t; Uint32 used; };
    SDL_Renderer *r = nullptr;
    std::map<std::string, Item> map;
    size_t cap = 240;
    Uint32 tick = 0;  // 프레임마다 +1 (가장 오래 안 쓴 것부터 버림)
    static std::string Key(const std::string &p, int w, int h) { return p + "|" + std::to_string(w) + "x" + std::to_string(h); }
    // known: 읽은 적이 있는지 (읽기에 실패한 그림도 true, 다시 읽지 않음)
    SDL_Texture *Find(const std::string &p, int w, int h, bool &known) {
        auto it = map.find(Key(p, w, h));
        known = it != map.end();
        if (!known) return nullptr;
        it->second.used = tick;
        return it->second.t;
    }
    // w x h 칸에 그릴 그림. cover: 칸을 가득 채우는 용도 (작은 쪽 배율 기준)
    SDL_Texture *Load(const std::string &p, int w, int h, bool cover) {
        if (gAsyncImg) {
            ImgJob j;
            j.key = Key(p, w, h);
            j.path = p;
            j.w = w;
            j.h = h;
            j.cover = cover;
            j.thumb = true;
            j.cache = this;
            ImgRequest(j);
            return nullptr;
        }
        SDL_Surface *s = LoadImageFile(p);
        if (s && w > 0 && h > 0) {
            float kx = s->w / (w * gScale), ky = s->h / (h * gScale);
            s = ShrinkSurface(s, (int)(cover ? std::min(kx, ky) : std::max(kx, ky)));
        }
        SDL_Texture *t = s ? SDL_CreateTextureFromSurface(r, s) : nullptr;
        if (s) SDL_FreeSurface(s);
        return Insert(Key(p, w, h), t);
    }
    SDL_Texture *Insert(const std::string &key, SDL_Texture *t) {
        if (map.count(key)) {
            if (t) SDL_DestroyTexture(t);
            return map[key].t;
        }
        if (t) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);  // 줄이거나 늘릴 때 부드럽게
        if (map.size() >= cap) {
            auto old = map.begin();
            for (auto it = map.begin(); it != map.end(); ++it)
                if (it->second.used < old->second.used) old = it;
            if (old->second.t) SDL_DestroyTexture(old->second.t);
            map.erase(old);
        }
        map[key] = {t, tick};
        return t;
    }
    void Clear() {
        for (auto &kv : map)
            if (kv.second.t) SDL_DestroyTexture(kv.second.t);
        map.clear();
    }
};

static SDL_mutex *gImgMx = nullptr;
static SDL_cond *gImgCv = nullptr;
static SDL_Thread *gImgTh = nullptr;
static std::deque<ImgJob> gImgQ;
static std::vector<ImgDone> gImgDone;
static std::set<std::string> gImgPending;
static bool gImgQuit = false;
static Uint32 gImgSeq = 0;

static int ImgWorker(void *) {
    SDL_LockMutex(gImgMx);
    while (!gImgQuit) {
        if (gImgQ.empty()) {
            SDL_CondWait(gImgCv, gImgMx);
            continue;
        }
        // 가장 최근 프레임의 요청부터, 같은 프레임 안에서는 요청 순서대로 (보이는 칸 → 미리 읽기)
        size_t pick = 0;
        for (size_t i = 1; i < gImgQ.size(); i++)
            if (gImgQ[i].tick > gImgQ[pick].tick || (gImgQ[i].tick == gImgQ[pick].tick && gImgQ[i].seq < gImgQ[pick].seq)) pick = i;
        ImgJob j = gImgQ[pick];
        gImgQ.erase(gImgQ.begin() + pick);
        SDL_UnlockMutex(gImgMx);
        SDL_Surface *s = LoadImageFile(j.path);
        if (s && j.thumb && j.w > 0 && j.h > 0) {
            float kx = s->w / (j.w * gScale), ky = s->h / (j.h * gScale);
            s = ShrinkSurface(s, (int)(j.cover ? std::min(kx, ky) : std::max(kx, ky)));
        }
        SDL_LockMutex(gImgMx);
        gImgDone.push_back({j, s});
    }
    SDL_UnlockMutex(gImgMx);
    return 0;
}

static void ImgLoaderStart() {
    if (gImgTh) return;
    gImgMx = SDL_CreateMutex();
    gImgCv = SDL_CreateCond();
    gImgQuit = false;
    gImgTh = SDL_CreateThread(ImgWorker, "imgload", nullptr);
    gAsyncImg = gImgTh != nullptr;
}

static void ImgLoaderStop() {
    if (!gImgTh) return;
    SDL_LockMutex(gImgMx);
    gImgQuit = true;
    gImgQ.clear();
    SDL_CondSignal(gImgCv);
    SDL_UnlockMutex(gImgMx);
    SDL_WaitThread(gImgTh, nullptr);
    gImgTh = nullptr;
    gAsyncImg = false;
    for (auto &d : gImgDone)
        if (d.s) SDL_FreeSurface(d.s);
    gImgDone.clear();
    gImgPending.clear();
}

static void ImgRequest(const ImgJob &job) {
    if (!gImgTh) return;
    SDL_LockMutex(gImgMx);
    if (!gImgPending.count(job.key)) {
        ImgJob j = job;
        j.tick = gFrameTick;
        j.seq = ++gImgSeq;
        gImgPending.insert(j.key);
        gImgQ.push_back(j);
        // 너무 쌓이면 가장 오래된 요청을 버림 (빠르게 넘긴 동안의 칸)
        while (gImgQ.size() > 48) {
            size_t old = 0;
            for (size_t i = 1; i < gImgQ.size(); i++)
                if (gImgQ[i].tick < gImgQ[old].tick || (gImgQ[i].tick == gImgQ[old].tick && gImgQ[i].seq < gImgQ[old].seq)) old = i;
            gImgPending.erase(gImgQ[old].key);
            gImgQ.erase(gImgQ.begin() + old);
        }
        SDL_CondSignal(gImgCv);
    }
    SDL_UnlockMutex(gImgMx);
}

// 매 프레임: 다 읽은 그림을 텍스처로 올려 캐시에 넣는다 (한 프레임에 너무 많이 올리지 않게 최대 6장)
static void ImgPump(SDL_Renderer *r) {
    gFrameTick++;
    if (!gImgTh) return;
    std::vector<ImgDone> done;
    SDL_LockMutex(gImgMx);
    size_t n = std::min<size_t>(gImgDone.size(), 6);
    done.assign(gImgDone.begin(), gImgDone.begin() + n);
    gImgDone.erase(gImgDone.begin(), gImgDone.begin() + n);
    for (const auto &d : done) gImgPending.erase(d.job.key);
    SDL_UnlockMutex(gImgMx);
    for (auto &d : done) {
        SDL_Texture *t = d.s ? SDL_CreateTextureFromSurface(r, d.s) : nullptr;
        if (d.s) SDL_FreeSurface(d.s);
        if (d.job.thumb) ((ThumbCache *)d.job.cache)->Insert(d.job.key, t);
        else ((ImageCache *)d.job.cache)->Insert(d.job.path, t);
    }
}

// ---------------------------------------------------------------- 테마
// /JoyLauncher/themes/<테마>/
//   backgrounds/<롬 폴더>.jpg|png    /roms/<롬 폴더> 와 이름이 같은 그림을 그 카테고리 배경으로 (대소문자 무시)
//                                    (없으면 collection 의 shortname, collection 이름 순으로 찾음)
//   backgrounds/default.jpg          카테고리 화면·배경이 없는 카테고리용
//   logos/<롬 폴더>.png              게임 목록 제목 대신 표시할 로고 (선택, 이름 규칙은 배경과 같음)
//   theme.txt                        dim=0~255 (배경 어둡게, 기본 150)
//                                    <카테고리 또는 롬 폴더>=<그림 파일 이름>  (한글 이름 대신 영문 파일 쓰기용)
//                                      예) 액션-아케이드=arcade_action   (backgrounds/arcade_action.jpg, logos/arcade_action.png)
// 페가수스 테마의 Resource 폴더(Background_image1, Logo1)를 그대로 넣어도 인식한다.
struct Theme {
    std::string name;
    std::map<std::string, std::string> bg, logo;  // 소문자 이름 -> 파일 경로
    std::map<std::string, std::string> alias;     // 소문자 카테고리/폴더 이름 -> 그림 파일 이름 (theme.txt)
    int dim = 150;
    std::string base;                             // 테마 폴더 ("" = 테마 없음)
    Layout layout;                                // 화면 구성 (layout.txt, 없으면 기본)
    std::string layoutFile;                       // 읽은 구성 파일 (layout.txt / layout_1x1.txt, "" = 없음)
    int fitKey = 0;                               // 읽을 때의 화면비 (LayoutFitKey): 바뀌면 다시 읽음
    std::map<std::string, std::map<std::string, std::string>> folders;  // 그 밖의 그림 폴더 (icons 등): 처음 쓸 때 읽음
    // alias 만 있는 테마는 의미 없음
    bool Active() const { return !bg.empty() || !logo.empty() || layout.custom; }
};
static Theme gTheme;
static Uint32 gThemeSerial = 0;
static bool ButtonIconsOn() { return gTheme.layout.buttonIcons; }  // 테마를 바꿀 때마다 +1 (글꼴·그림 캐시 비우기용)

static std::string LowerAscii(std::string s) {
    for (auto &c : s)
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    return s;
}

static bool IsDirPath(const std::string &p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
static bool IsFilePath(const std::string &p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static std::vector<std::string> ListSubdirs(const std::string &dir) {
    std::vector<std::string> out;
    if (DIR *d = opendir(dir.c_str())) {
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            // 항목 종류는 d_type 으로 (모를 때만 stat): 롬 수천 개 폴더에서 항목마다 stat 하면 SD 카드에서 매우 느림
            bool isDir = e->d_type == DT_DIR || (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK ? IsDirPath(dir + "/" + n) : false);
            if (isDir) out.push_back(n);
        }
        closedir(d);
    }
    std::sort(out.begin(), out.end());
    return out;
}

static void IndexImages(const std::string &dir, std::map<std::string, std::string> &out) {
    DIR *d = opendir(dir.c_str());
    if (!d) return;
    while (dirent *e = readdir(d)) {
        std::string n = e->d_name;
        size_t dot = n.find_last_of('.');
        if (n.empty() || n[0] == '.' || dot == std::string::npos) continue;
        std::string ext = LowerAscii(n.substr(dot + 1));
        if (ext != "jpg" && ext != "jpeg" && ext != "png") continue;
        std::string key = LowerAscii(n.substr(0, dot));
        if (!out.count(key)) out[key] = dir + "/" + n;
    }
    closedir(d);
}

static std::vector<std::string> ThemeNames() { return ListSubdirs(gHome + "/themes"); }

// 폴더 통째로 지우기 (테마 삭제). 성공하면 true
static bool RemoveTree(const std::string &path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) return false;
    if (!S_ISDIR(st.st_mode)) return remove(path.c_str()) == 0;
    bool ok = true;
    if (DIR *d = opendir(path.c_str())) {
        std::vector<std::string> names;
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            if (n != "." && n != "..") names.push_back(n);
        }
        closedir(d);
        for (const auto &n : names) ok = RemoveTree(path + "/" + n) && ok;
    }
    return rmdir(path.c_str()) == 0 && ok;
}

// 런처와 함께 배포하는 테마 팩 (릴리스의 <폴더>.zip, 테마 선택 창에서 내려받기)
struct ThemePack {
    const char *folder, *ko, *en;
    const char *oldKo, *oldEn;  // 1.0.0 의 이름: SD 에 남은 예전 theme.txt 의 name 을 지금 이름으로 보여 준다
};
static const ThemePack kPacks[] = {
    {"JoyBasic", "기본테마", "Basic Theme", "기본팩", "Basic Pack"},
    {"RetroPack", "레트로테마", "Retro Theme", "레트로팩", "Retro Pack"},
    {"ByeokgolKim", "벽골김씨테마", "WallStreetKim's Theme", "벽골김씨팩", "Byeokgol Kim Pack"},
    {"DcGall", "레트로게임갤러리테마", "Retro Game Gallery Theme", "디시 갤러리 (시험)", "DC Gallery (test)"},
    {"ArchivePlay", "아카이브플레이테마", "Archive Play Theme", "아카이브 플레이", "Archive / Play"},
    {"SwitchInSwitch", "스위치속스위치테마", "Switch in Switch Theme", "", ""},
    {"SwitchInSwitchDark", "스위치속스위치테마 - 다크", "Switch in Switch Theme - Dark", "", ""},
    {"NoanGallery", "노안갤러리테마", "Noan Gallery Theme", "노안 갤러리", "NOAN GALLERY"},
};
static const int kPackCount = (int)(sizeof(kPacks) / sizeof(kPacks[0]));

// theme.txt 한 줄을 key / value 로 (설명·빈 줄이면 false)
static bool ThemeTxtLine(std::string line, bool first, std::string &k, std::string &v) {
    if (first && line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
        (unsigned char)line[2] == 0xBF)
        line = line.substr(3);  // UTF-8 BOM (메모장 저장)
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
    size_t lead = line.find_first_not_of(" \t");
    if (lead == std::string::npos || line[lead] == '#' || line[lead] == ';' || line[lead] == '[') return false;
    line = line.substr(lead);
    size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    k = line.substr(0, eq);
    v = line.substr(eq + 1);
    // 줄 끝 설명: 공백 뒤의 # 또는 ; 부터 끝까지 버림 (예: snes=SFC   # 슈퍼패미컴)
    for (size_t i = 1; i < v.size(); i++)
        if ((v[i] == '#' || v[i] == ';') && (v[i - 1] == ' ' || v[i - 1] == '\t')) {
            v.erase(i);
            break;
        }
    while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
    while (!v.empty() && (v[0] == ' ' || v[0] == '\t')) v.erase(0, 1);
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
    return !k.empty();
}

// 테마의 화면 이름: theme.txt 의 name (영어 화면이면 name_en 우선) → 함께 배포하는 팩의 이름 → 폴더 이름
static std::string ThemeTitle(const std::string &folder) {
    bool en = CurrentLang() == Lang::En;
    std::string name, nameEn, line, k, v;
    std::ifstream in(gHome + "/themes/" + folder + "/theme.txt");
    for (int n = 0; n < 200 && std::getline(in, line); n++) {
        if (!ThemeTxtLine(line, n == 0, k, v)) continue;
        std::string lk = LowerAscii(k);
        if (lk == "name") name = v;
        else if (lk == "name_en") nameEn = v;
    }
    const ThemePack *pack = nullptr;
    for (const auto &p : kPacks)
        if (folder == p.folder) pack = &p;
    if (pack && *pack->oldKo && name == pack->oldKo) name = pack->ko;
    if (pack && *pack->oldEn && nameEn == pack->oldEn) nameEn = pack->en;
    if (en && !nameEn.empty()) return nameEn;
    if (!name.empty()) return name;
    if (pack) return en ? pack->en : pack->ko;
    return folder;
}

// motion 그림의 지금 상태 (요소 이름별, 테마를 바꾸면 비움)
struct ImgMotion { std::string cur; float p = 1; Uint32 last = 0; bool init = false; };
static std::map<std::string, ImgMotion> gImgMotion;

static void LoadTheme(const std::string &nameArg) {
    // 값으로 복사: LoadTheme(gThemeName) (화면 회전·크기 변경 때) 에서 아래 gThemeName.clear() 가 이름까지 지우던 문제
    const std::string name = nameArg;
    SetStringOverrides(nullptr, nullptr);  // gTheme 를 바꾸기 전에 (문구 표가 사라짐)
    gTheme = Theme();
    gImgMotion.clear();
    gThemeSerial++;
    gThemeName.clear();
    gTheme.fitKey = LayoutFitKey(gOutAspect);
    std::string base = name.empty() ? "" : gHome + "/themes/" + name;
    if (!base.empty() && !IsDirPath(base)) base.clear();
    // 화면비에 맞는 구성: 정사각이면 layout_1x1.txt (또는 내장 1:1), 4:3 근처는 layout_4x3.txt, 세로는 layout_9x16.txt,
    // 그 밖(16:10 등)은 layout.txt 를 폭에 맞춤
    LayoutLoadFit(gTheme.layout, base, gOutAspect, gTheme.layoutFile);
    // 세로 화면은 세로 구성이 있는 테마에서만 (v1.7): 없는 테마로 바꾸면 가로로 돌아감
    {
        static int lastPortrait = -1;
        int want = (!base.empty() && IsFilePath(base + "/layout_9x16.txt")) ? 1 : 0;
        if (want != lastPortrait) { lastPortrait = want; plat::SetPortraitAllowed(want == 1); }
    }
    if (base.empty()) {
        gTheme.layout.custom = false;
        return;
    }
    gTheme.name = gThemeName = name;
    gTheme.base = base;
    if (!gTheme.layout.minVersion.empty() && CompareVersions(gTheme.layout.minVersion, std::string(CurrentVersion()).substr(0, std::string(CurrentVersion()).find('-'))) > 0)
        gTheme.layout.problems.insert(gTheme.layout.problems.begin(),
                                      Fmt(T("이 테마는 Joy Launcher v%s 이상이 필요합니다 (지금 v%s)"), gTheme.layout.minVersion.c_str(), CurrentVersion()));
    SetStringOverrides(&gTheme.layout.strings, &gTheme.layout.stringsEn);
    // layout.txt 의 문제는 테마 폴더의 layout_errors.txt 에 적어 둔다 (문제가 없으면 지움)
    if (gTheme.layout.custom) {
        std::string lf = gTheme.layoutFile.empty() ? std::string("layout.txt") : gTheme.layoutFile;
        std::string ep = base + "/" + lf.substr(0, lf.size() - 4) + "_errors.txt";  // layout_1x1.txt -> layout_1x1_errors.txt
        if (gTheme.layout.problems.empty()) {
            remove(ep.c_str());
        } else {
            std::ostringstream eo;
            eo << gTheme.layoutFile << " problems (line: what)\r\n";
            for (const auto &pr : gTheme.layout.problems) eo << pr << "\r\n";
            SafeWrite(ep, eo.str());
        }
    }
    for (const char *d : {"backgrounds", "Background_image1", "Resource/Background_image1"}) IndexImages(base + "/" + d, gTheme.bg);
    for (const char *d : {"logos", "Logo1", "Resource/Logo1"}) IndexImages(base + "/" + d, gTheme.logo);
    std::ifstream in(base + "/theme.txt");
    std::string line, k, v;
    bool first = true;
    while (std::getline(in, line)) {
        bool ok = ThemeTxtLine(line, first, k, v);
        first = false;
        if (!ok) continue;
        std::string lk = LowerAscii(k);
        if (lk == "dim") gTheme.dim = std::max(0, std::min(255, atoi(v.c_str())));
        else if (lk == "name" || lk == "name_en") continue;  // 화면 이름 (ThemeTitle)
        else if (!v.empty()) {
            // 확장자를 적었으면 떼고 이름만 (backgrounds 는 jpg/png, logos 는 png 를 각각 찾음)
            size_t dot = v.find_last_of('.');
            if (dot != std::string::npos) {
                std::string ext = LowerAscii(v.substr(dot + 1));
                if (ext == "jpg" || ext == "jpeg" || ext == "png") v = v.substr(0, dot);
            }
            gTheme.alias[lk] = LowerAscii(v);
        }
    }
    ApplyBgm();  // 소리 선택이 테마 BGM 이면 이 테마의 곡으로
}

// 내 그림 폴더: /JoyLauncher/categories/{backgrounds,logos,icons}/<이름>.png|jpg — 테마를 바꿔도 쓰는 카테고리 그림
// (폴더 바로 안의 그림은 아이콘으로). 테마에 그림이 없을 때 찾는다 (나만의 카테고리는 기종 그림보다 먼저)
static std::map<std::string, std::map<std::string, std::string>> gUserImg;
static void LoadUserImages() {
    gUserImg.clear();
    for (const char *k : {"backgrounds", "logos", "icons"}) IndexImages(gHome + "/categories/" + k, gUserImg[k]);
    IndexImages(gHome + "/categories", gUserImg["icons"]);
}
static std::string UserFind(const char *kind, const Collection *c) {
    if (!kind || !c) return "";
    auto it = gUserImg.find(kind);
    if (it == gUserImg.end()) return "";
    for (const std::string &k : {c->shortName, c->name}) {
        if (k.empty()) continue;
        auto f = it->second.find(LowerAscii(k));
        if (f != it->second.end()) return f->second;
    }
    return "";
}

// kind: backgrounds / logos / icons … (내 그림 폴더에서도 찾을 때)
static std::string ThemeFind(const std::map<std::string, std::string> &m, const Collection *c, const char *kind = nullptr) {
    if (m.empty()) return UserFind(kind, c);
    auto alias = [&](const std::string &k) -> std::string {
        auto al = gTheme.alias.find(LowerAscii(k));
        if (al == gTheme.alias.end()) return "";
        auto it = m.find(al->second);
        return it != m.end() ? it->second : "";
    };
    auto direct = [&](const std::string &k) -> std::string {
        auto it = m.find(LowerAscii(k));
        return it != m.end() ? it->second : "";
    };
    auto first = [](std::initializer_list<std::string> v) {
        for (const auto &s : v)
            if (!s.empty()) return s;
        return std::string();
    };
    if (!c) {
        for (const char *k : {"default", "main", "전체게임", "모든게임", "all"}) {
            std::string r = first({alias(k), direct(k)});
            if (!r.empty()) return r;
        }
        return "";
    }
    // 앱 즐겨찾기: appfav 그림이 있으면 그것 (없으면 아래에서 스위치판 테마의 hbfav 그림을 그대로 씀)
    if (c->virt && c->shortName == "hbfav") {
        std::string af = first({alias("appfav"), direct("appfav"), alias("홈브루 즐겨찾기")});
        if (!af.empty()) return af;
    }
    // 1) theme.txt 에 카테고리 이름(또는 shortname)으로 지정한 그림 (직접 지정이 항상 우선)
    std::string r = first({alias(c->name), c->shortName.empty() ? "" : alias(c->shortName)});
    if (!r.empty()) return r;
    // 2) 롬 폴더가 하나인 카테고리: 폴더 이름의 그림
    if (c->folders.size() == 1) {
        r = first({alias(c->folders[0]), direct(c->folders[0])});
        if (!r.empty()) return r;
    }
    // 3) 카테고리 shortname / 이름과 같은 그림
    r = first({c->shortName.empty() ? "" : direct(c->shortName), direct(c->name)});
    if (!r.empty()) return r;
    // 나만의 카테고리 (categories.txt): 내 그림 폴더가 포함한 기종 그림보다 먼저
    if (c->custom) {
        r = UserFind(kind, c);
        if (!r.empty()) return r;
    }
    // 내장 기종 이름 표 (FC -> nes, 액션-아케이드 -> arcade_action …): ES-DE 이름의 그림을 theme.txt 없이 찾음
    auto esde = [&](const std::string &k) -> std::string {
        if (k.empty()) return "";
        std::string id = EsdeSystemName(LowerAscii(k));
        // 에뮬레이터 표의 기종: 롬 폴더 이름이 "PS2 한글"·"Nintendo 3DS" 같은 꼴이어도 그 기종 그림을 찾는다
        if (id.empty())
            if (const EmuSystem *s = EmuSystemForFolder(k)) id = s->theme.empty() ? s->name : s->theme;
        if (id.empty()) return "";
        std::string r2 = first({alias(id), direct(id)});
        // megadrivejp → megadrive 처럼 지역판 기종은 본래 기종의 그림으로
        if (r2.empty()) {
            std::string base = EsdeArtFallback(id);
            if (!base.empty()) r2 = first({alias(base), direct(base)});
        }
        return r2;
    };
    // 4) 여러 폴더를 합친 카테고리: 그림이 있는 첫 폴더 (예: psx+psp+ps2 를 합친 "Play Station"), 폴더 이름의 기종 이름까지
    for (const auto &f : c->folders) {
        r = first({alias(f), direct(f), c->custom ? esde(f) : std::string()});
        if (!r.empty()) return r;
    }
    // 5) 내장 기종 이름 표 (FC -> nes, 액션-아케이드 -> arcade_action …): ES-DE 이름의 그림을 theme.txt 없이 찾음
    r = first({esde(c->name), esde(c->shortName)});
    if (!r.empty()) return r;
    for (const auto &f : c->folders) {
        r = esde(f);
        if (!r.empty()) return r;
    }
    return UserFind(kind, c);
}

static void SaveSettings() {
    mkdir(gHome.c_str(), 0777);
    std::ostringstream o;
    o << "theme=" << gThemeName << "\n";
    o << T("# 미리보기 영상: on = 고른 게임에 영상이 있으면 화면 사진 자리에서 재생, off = 끔") << "\n";
    o << "video=" << (gVideoOn ? "on" : "off") << "\n";
    o << T("# 자동 업데이트 확인: on = 시작할 때 새 버전 확인 (설치는 옵션 창에서), off = 끔") << "\n";
    o << "auto_update=" << gAutoUpdate << "\n";
    o << T("# 언어: auto = 기기 언어, ko = 한국어, en = English") << "\n";
    o << "language=" << gLanguage << "\n";
    o << T("# 소리 (하나만 남): common = 공통 BGM (/JoyLauncher/bgm 의 mp3·ogg), theme = 테마 BGM (지금 테마 폴더의 bgm), video = 미리보기 영상의 소리, off = 무음") << "\n";
    o << "sound=" << gSound << "\n";
    o << T("# BGM: bgm_volume = 0~100, bgm_shuffle = on/off (무작위)") << "\n";
    o << "bgm_volume=" << gBgmVolume << "\n";
    o << "bgm_shuffle=" << (gBgmShuffle ? "on" : "off") << "\n";
    o << T("# 화면 효과: on = 테마의 움직임·화면 전환 사용, off = 끔") << "\n";
    o << "effects=" << (gEffects ? "on" : "off") << "\n";
    o << T("# 목록 가장자리 흐림 (테마 scroll_mode = edge·center): edge_fade = on/off, edge_fade_level = 1~5 (흐려지는 폭)") << "\n";
    o << "edge_fade=" << (gEdgeFade ? "on" : "off") << "\n";
    o << "edge_fade_level=" << gEdgeFadeLevel << "\n";
    o << T("# A·B 버튼 바꾸기: off = A 선택·B 취소, on = B 선택·A 취소") << "\n";
    o << "swap_ab=" << (gSwapAB ? "on" : "off") << "\n";
    o << T("# 화면 컨트롤러(터치): auto = 컨트롤러가 없을 때, on = 항상, off = 끔") << "\n";
    o << "overlay=" << gOverlayMode << "\n";
    o << T("# 게임 정렬: name = 이름 순, recent = 최근 실행 순, count = 실행 횟수 순, time = 플레이 시간 순") << "\n";
    o << "sort=" << kSortIds[gSort] << "\n";
    SafeWrite(gHome + "/settings.txt", o.str());
}

static void LoadSettings() {
    std::ifstream in(gHome + "/settings.txt");
    std::string line, theme;
    bool found = false, haveSound = false;
    int oldBgm = -1, oldVideoSound = -1;  // 1.1 까지의 설정 (bgm=on/off, video_sound=on/off)
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind("theme=", 0) == 0) { theme = line.substr(6); found = true; }
        if (line.rfind("sound=", 0) == 0) {
            std::string v = line.substr(6);
            if (v == "common" || v == "theme" || v == "video" || v == "off") { gSound = v; haveSound = true; }
        }
        if (line.rfind("video=", 0) == 0) gVideoOn = line.substr(6) != "off";
        if (line.rfind("video_sound=", 0) == 0) oldVideoSound = line.substr(12) != "off";
        if (line.rfind("auto_update=", 0) == 0) gAutoUpdate = line.substr(12) == "off" ? "off" : "on";
        if (line.rfind("language=", 0) == 0) {
            std::string v = line.substr(9);
            gLanguage = v == "ko" || v == "en" ? v : "auto";
        }
        if (line.rfind("bgm=", 0) == 0) oldBgm = line.substr(4) == "on";
        if (line.rfind("bgm_volume=", 0) == 0) gBgmVolume = std::max(0, std::min(100, atoi(line.c_str() + 11)));
        if (line.rfind("bgm_shuffle=", 0) == 0) gBgmShuffle = line.substr(12) == "on";
        if (line.rfind("effects=", 0) == 0) gEffects = line.substr(8) != "off";
        if (line.rfind("edge_fade=", 0) == 0) gEdgeFade = line.substr(10) != "off";
        if (line.rfind("edge_fade_level=", 0) == 0) gEdgeFadeLevel = std::max(1, std::min(5, atoi(line.c_str() + 16)));
        if (line.rfind("swap_ab=", 0) == 0) gSwapAB = line.substr(8) == "on";
        if (line.rfind("overlay=", 0) == 0) {
            std::string v = line.substr(8);
            gOverlayMode = v == "on" || v == "off" ? v : "auto";
        }
        if (line.rfind("sort=", 0) == 0) {
            gSort = 0;
            for (int i = 1; i < 4; i++)
                if (line.substr(5) == kSortIds[i]) gSort = i;
        }
    }
    // 예전 설정을 소리 선택으로: BGM 을 켜 두었으면 공통 BGM, 영상 소리를 꺼 두었으면 무음
    if (!haveSound && (oldBgm >= 0 || oldVideoSound >= 0)) gSound = oldBgm == 1 ? "common" : oldVideoSound == 0 ? "off" : "video";
    ApplyLanguage();
    // 설정이 없으면 기본 테마 JoyBasic (없으면 첫 번째 테마)
    if (!found) {
        auto names = ThemeNames();
        if (std::find(names.begin(), names.end(), "JoyBasic") != names.end()) theme = "JoyBasic";
        else if (!names.empty()) theme = names[0];
    }
    LoadTheme(theme);
    if (!found) SaveSettings();  // 처음 실행: 기본 설정 파일 만들기
}

// 사용자가 파일을 넣는 폴더와 안내 파일. 안내 파일이 없으면 만들고,
// 런처가 만든 옛 안내(첫 줄이 같음)면 새 내용으로 바꾼다. 사용자가 첫 줄을 고친 파일은 그대로 둔다.
static void WriteGuide(const std::string &dir, const char *text) {
    mkdir(dir.c_str(), 0777);
    std::string p = dir + "/README.txt";
    {
        std::ifstream in(p, std::ios::binary);
        if (in) {
            std::string cur((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::string want(text);
            if (cur == want) return;
            size_t nl = want.find('\n');
            if (nl == std::string::npos || cur.compare(0, nl + 1, want, 0, nl + 1) != 0) return;
        }
    }
    SafeWrite(p, text);
}

// 안드로이드 갤러리가 테마 그림을 사진으로 모으지 않게: themes/ 와 각 테마 폴더에 빈 .nomedia
static void EnsureThemeNoMedia() {
    const std::string root = gHome + "/themes";
    std::vector<std::string> dirs{root};
    for (const auto &t : ListSubdirs(root)) dirs.push_back(root + "/" + t);
    for (const auto &d : dirs) {
        const std::string p = d + "/.nomedia";
        struct stat st;
        if (stat(p.c_str(), &st) == 0) continue;
        if (FILE *f = fopen(p.c_str(), "wb")) fclose(f);
    }
}

static void MakeUserFolders() {
    mkdir(gHome.c_str(), 0777);
    mkdir((gHome + "/cache").c_str(), 0777);
    WriteGuide(gHome + "/themes",
               "Joy Launcher 테마 폴더 / Theme folder\r\n"
               "\r\n"
               "[한국어]\r\n"
               "테마 하나 = 이 안의 폴더 하나입니다. 예) themes/MyTheme/\r\n"
               "  backgrounds/<롬 폴더 이름>.jpg|png   카테고리 배경 (예: backgrounds/GBA.jpg -> 롬 폴더 GBA)\r\n"
               "  backgrounds/favorites.jpg            즐겨찾기 카테고리 배경 (앱 즐겨찾기는 hbfav 또는 appfav)\r\n"
               "  backgrounds/default.jpg              \"게임 목록이 없습니다\" 화면 배경\r\n"
               "  logos/<롬 폴더 이름>.png             게임 목록 제목 대신 표시할 로고 (선택)\r\n"
               "  theme.txt                            dim=0~255 (배경 어둡게), <카테고리 이름>=<그림 파일 이름>\r\n"
               "  bgm/<곡>.mp3|ogg                     테마 BGM (선택): BGM · 소리 설정에서 \"테마 BGM\" 을 고르면 이 테마를 쓰는 동안 재생\r\n"
               "배경이 없는 카테고리는 테마를 끈 화면으로 보입니다.\r\n"
               "폴더·파일 이름은 영문(ASCII)을 권장합니다. Y 옵션 > 테마 설정에서 고릅니다.\r\n"
               "  layout.txt                           화면 구성 바꾸기 (격자, 위치, 글꼴·색): 테마_레이아웃.md\r\n"
               "스위치판 Joy Launcher 의 테마를 그대로 넣어 쓸 수 있습니다 (문법이 같습니다).\r\n"
               "자세한 방법: github.com/JyJyLab/JoyLauncher/blob/main/docs/테마_만들기.md\r\n"
               "\r\n"
               "[English]\r\n"
               "One theme = one folder in here, e.g. themes/MyTheme/\r\n"
               "  backgrounds/<rom folder>.jpg|png   category background (e.g. backgrounds/GBA.jpg -> ROM folder GBA)\r\n"
               "  backgrounds/favorites.jpg          Favorites category background (App Favorites: hbfav or appfav)\r\n"
               "  backgrounds/default.jpg            background of the \"No games found\" screen\r\n"
               "  logos/<rom folder>.png             logo shown instead of the game list title (optional)\r\n"
               "  theme.txt                          dim=0-255 (darken backgrounds), <category name>=<image file name>\r\n"
               "  bgm/<song>.mp3|ogg                 theme BGM (optional): plays while this theme is in use when \"Theme BGM\" is chosen in BGM / sound\r\n"
               "Categories without a background look like the no-theme screen.\r\n"
               "Use ASCII folder and file names. Pick a theme in Y Options > Theme.\r\n"
               "  layout.txt                         change the screen layout (grids, positions, fonts, colors): theme-layout-en.md\r\n"
               "Themes made for the Switch version of Joy Launcher work as they are (same syntax).\r\n"
               "Details: github.com/JyJyLab/JoyLauncher/blob/main/docs/theme-guide-en.md\r\n");
    WriteGuide(gHome + "/bgm",
               "Joy Launcher BGM 폴더 / BGM folder\r\n"
               "\r\n"
               "[한국어]\r\n"
               "이 폴더에 mp3 또는 ogg 파일을 넣으면 런처 화면에서 배경 음악(공통 BGM)으로 재생합니다.\r\n"
               "X 버튼(또는 Y 옵션)의 \"BGM · 소리 설정\" 에서 소리를 고릅니다: 공통 BGM / 테마 BGM / 영상 소리 / 무음.\r\n"
               "  공통 BGM = 이 폴더의 곡,  테마 BGM = 테마 폴더 안 bgm 폴더의 곡 (themes/<테마>/bgm)\r\n"
               "볼륨과 순서(차례대로/무작위)도 같은 창에서 바꿉니다.\r\n"
               "파일 이름은 영문(ASCII)을 권장합니다. 런처에는 음악이 들어 있지 않습니다.\r\n"
               "\r\n"
               "[English]\r\n"
               "Put mp3 or ogg files in this folder to play them as background music (Common BGM) in the launcher.\r\n"
               "Choose the sound in \"BGM / sound\" (X button, or Y Options): Common BGM / Theme BGM / Video sound / Silent.\r\n"
               "  Common BGM = the songs in this folder,  Theme BGM = the songs in the bgm folder of the theme (themes/<theme>/bgm)\r\n"
               "Volume and order (in order / shuffle) are in the same window.\r\n"
               "Use ASCII file names. No music is included with the launcher.\r\n");
    // 롬 폴더 목록: 없을 때만 설명이 든 빈 파일을 만든다 (사용자가 고친 파일은 건드리지 않음)
    std::string roots = gHome + "/roots.txt";
    if (!std::ifstream(roots).good()) {
        std::ofstream o(roots, std::ios::binary);
        o << "# Joy Launcher 롬 폴더 / ROM folders\r\n"
             "#\r\n"
             "# [한국어] 한 줄에 폴더 하나 (예: /storage/emulated/0/Roms, 기종 폴더 하나만 적어도 됨). 적지 않아도 저장소마다\r\n"
             "#   맨 위나 한 단계 아래의 ROMs·Roms·roms 폴더, 기종 폴더(GBA·NDS…)가 모인 폴더,\r\n"
             "#   페가수스의 game_dirs.txt, ES-DE 의 롬 폴더를 자동으로 찾습니다.\r\n"
             "#   auto=off                              자동으로 찾지 않고 여기 적은 폴더만 씀\r\n"
             "#   esde=/storage/emulated/0/ES-DE        ES-DE 폴더 (gamelists · downloaded_media) 위치\r\n"
             "# [English] One folder per line (a single system folder works too). Without any line the launcher finds\r\n"
             "#   ROMs / Roms / roms at the top of every storage or one level below, folders holding system folders,\r\n"
             "#   the folders in Pegasus' game_dirs.txt and the ES-DE ROM folder by itself.\r\n"
             "#   auto=off   use only the folders listed here      esde=<path>   where the ES-DE folder is\r\n";
    }
    EnsureThemeNoMedia();
}

enum class Mode { Categories, Games };

// 롬 폴더 고르기 창의 한 줄
struct RootItem {
    std::string label, path;
    int kind = 0;          // 0 이 폴더 사용 / 1 위로 / 2 하위 폴더 / 3 저장소 / 4 등록된 폴더 / 5 자동으로 찾은 폴더
                           // 6 폴더 추가 (파일 관리자) / 7 앱 안에서 찾아보기 / 8 자동 찾기 켜기·끄기 / 9 처음 실행: 찾은 폴더 / 10 처음 실행: 없음
                           // 11 안내 줄 (고를 수 없음)
    int systems = 0;       // 그 안의 기종 이름 폴더 수
    std::string sysNames;  // 그 기종 폴더 이름 몇 개
    bool isSystem = false; // 폴더 이름 자체가 기종 (GBA 등)
};

struct App {
    SDL_Renderer *r = nullptr;
    TTF_Font *fTitle = nullptr, *fBig = nullptr, *fList = nullptr, *fInfo = nullptr, *fDesc = nullptr;
    TextCache text;
    ImageCache images;
    ImageCache backs;            // 테마 배경 (작은 캐시)
    ThumbCache thumbs;           // 표시 크기로 줄인 그림 (테마 아이콘·격자 칸)
    std::string lastBack;        // 새 배경을 읽기 전까지 보여줄 직전 배경
    bool themePick = false;      // 테마 선택 창
    bool optPick = false;        // 옵션 창 (Y): 맨 위 = 분류(롬 및 앱 · 테마 · 시스템) · 언어 · 업데이트 · 종료
    int optSel = 0;
    int optCat = 0;              // 옵션 창 단계 (OptItems): 0 = 맨 위, 1 = 롬 및 앱 설정, 2 = 테마 설정, 3 = 시스템 설정
    bool bgmPick = false;        // BGM 창 (옵션 창 위에 한 겹 더)
    int bgmSel = 0;
    bool appPick = false;        // 앱 목록 창 (X, 또는 옵션 창에서): 설치된 앱 실행, 앱 즐겨찾기에 넣고 빼기
    int appSel = 0;
    std::vector<Game> appList;   // 실행할 수 있는 앱 전부
    bool emuPick = false;        // 에뮬레이터 선택 창 (옵션 창 위에 한 겹 더)
    int emuSel = 0;
    std::vector<EmuChoice> emuList;
    std::string emuKey, emuSystem;  // 고른 것을 적어 둘 이름(롬 폴더·카테고리), 그 기종
    std::string emuGame;         // 이 게임 실행기로 연 경우 그 롬 파일 (비면 카테고리 단위, A49)
    int delAsk = 0;              // 롬 삭제 마지막 확인 (0 = 아님, 1 = 롬만, 2 = 롬 + 그림·영상, A50)
    std::string messageHint;     // 확인 창 아래 안내 ("" = [B] 닫기)
    bool exitAsk = false;        // 맨 위 화면에서 B: 종료 확인
    bool rootPick = false;       // 롬 폴더 고르기 창 (처음 실행·옵션·게임 없음 화면) — 고른 폴더는 roots.txt 에 저장
    bool rootFirst = false;      // 처음 실행 때 연 창 (B = 나중에)
    std::string rootDir;         // 보고 있는 폴더 ("" = 처음 목록: 자동으로 찾은 폴더·등록된 폴더·저장소)
    std::vector<RootItem> rootItems;
    int rootSel = 0;
    std::string rootSummary;     // 롬 폴더 설정 창 머리말: 지금 쓰는 폴더 수
    bool textAsking = false;     // 글 입력 창(게임 이름 검색)이 열려 있음 — 결과를 기다림
    bool folderPicking = false;  // 안드로이드 파일 관리자(폴더 선택)가 열려 있음 — 결과를 기다림
    bool pickAutoOff = false;    // 처음 실행 때 직접 고르는 중: 고르면 자동 찾기를 끔 (roots.txt auto=off)
    bool updLink = false;        // 업데이트 창: 새 버전 알림 + 릴리스 페이지 주소 (A = 브라우저로 열기)
    std::string updErr;          // 업데이트 확인 실패 이유 (있으면 창에 표시)
    std::vector<std::string> themeList;  // [0] = 기본, 그다음 테마 폴더 이름, 끝에 내려받기 항목
    std::vector<std::string> themeTitles;  // themeList 와 같은 순서의 화면 이름
    int themeSel = 0;
    int themeDelAsk = -1;        // 테마 선택 창: 지울지 묻는 중인 줄 (-1 = 아님)
    bool packPick = false;       // 기본 테마 받기 창 (0 = 전체, 1~ = 팩 하나씩)
    int packSel = 0;
    bool ftpOpen = false;        // PC에서 테마 받기 (FTP) 화면
    std::vector<Collection> cols;
    Mode mode = Mode::Categories;
    int catSel = 0, catTop = 0;  // 카테고리 화면 선택 (cols + 메뉴)
    int col = 0, sel = 0, top = 0;
    Uint32 selChanged = 0;       // 선택 변경 시각 (박스아트 지연 로드)
    std::string message;
    Uint32 messageUntil = 0;
    bool messageModal = false;  // B 로 닫을 때까지 떠 있는 알림 (그동안 다른 입력 무시)
    SDL_Color messageColor = {120, 40, 40, 240};
    // 보기 탭 (게임 화면, ZL/ZR): 0 전체 / 1 즐겨찾기 / 2 최근 실행
    int view = 0, viewFor = -1;
    Uint32 viewTipUntil = 0;  // ZL/ZR 로 보기를 바꾼 직후 안내 창을 보여 줄 끝 시각
    Collection viewCol;
    unsigned viewSig = 0;
    // 세이브 백업: 고른 백업에 할 일을 묻는 창 (0 없음 / 1 복원·지우기 고르기 / 2 지우기 확인)
    int backupAsk = 0;
    BackupInfo backupSel;
    // 검색을 시작한 자리 (검색 결과에서 B 로 나가면 돌아갈 곳)
    struct { std::string colKey, catKey, file; Mode mode = Mode::Categories; int view = 0; } searchBack;
};
static const char *const kSearchCat = "joysearch";  // 검색 결과 임시 카테고리의 shortName. 언제나 cols 의 맨 끝, 저장하지 않음
static bool InSearch(const App &a) { return !a.cols.empty() && a.cols.back().virt && a.cols.back().shortName == kSearchCat; }

// 게임 화면이 보는 목록: 보기가 "전체"면 카테고리 그대로, 아니면 걸러 만든 목록
static const Collection &CurCol(App &a) {
    static Collection empty;
    if (a.cols.empty()) return empty;
    if (a.viewFor != a.col) { a.view = 0; a.viewFor = a.col; }
    const Collection &src = a.cols[a.col];
    int sort = a.view == 2 || src.shortName == "hbfav" ? 0 : gSort;  // 최근 실행 보기·앱 즐겨찾기는 정한 순서 그대로
    if (a.view == 0 && sort == 0) return src;
    unsigned sig = (gViewVersion * 131u + (unsigned)a.col * 7u + (unsigned)a.view + (unsigned)src.games.size() * 1009u) * 4u + (unsigned)sort;
    if (a.viewSig != sig || a.viewCol.name != src.name) {
        Collection &v = a.viewCol;
        v.name = src.name;
        v.sortBy = src.sortBy;
        v.shortName = src.shortName;
        v.virt = src.virt;
        v.custom = src.custom;
        v.folders = src.folders;
        v.games.clear();
        if (a.view == 0) {
            v.games = src.games;
        } else if (a.view == 1) {
            for (const auto &g : src.games)
                if (gFavSet.count(g.file) || src.shortName == "hbfav" || (src.virt && src.shortName == "favorites")) v.games.push_back(g);
        } else {
            std::vector<std::pair<long long, const Game *>> played;
            for (const auto &g : src.games) {
                auto it = gPlay.find(g.file);
                if (it != gPlay.end() && it->second.count > 0) played.push_back({it->second.last, &g});
            }
            std::stable_sort(played.begin(), played.end(), [](const std::pair<long long, const Game *> &x, const std::pair<long long, const Game *> &y) { return x.first > y.first; });
            for (const auto &p : played) v.games.push_back(*p.second);
        }
        if (sort) {  // 기록이 큰 것부터, 같으면(기록 없음 포함) 원래 순서
            std::vector<std::pair<long long, size_t>> order;
            for (size_t i = 0; i < v.games.size(); i++) {
                long long k = 0;
                if (sort == 3) {
                    auto it = gPlayTime.find(v.games[i].file);
                    if (it != gPlayTime.end()) k = it->second;
                } else {
                    auto it = gPlay.find(v.games[i].file);
                    if (it != gPlay.end()) k = sort == 1 ? it->second.last : it->second.count;
                }
                order.push_back({k, i});
            }
            std::stable_sort(order.begin(), order.end(), [](const std::pair<long long, size_t> &x, const std::pair<long long, size_t> &y) { return x.first > y.first; });
            std::vector<Game> sorted;
            sorted.reserve(order.size());
            for (const auto &o : order) sorted.push_back(std::move(v.games[o.second]));
            v.games.swap(sorted);
        }
        a.viewSig = sig;
    }
    return a.viewCol;
}
static const char *ViewName(int v) { return v == 1 ? T("★ 즐겨찾기") : v == 2 ? T("최근 실행") : ""; }
static const char *ViewLabel(int v) { return v == 0 ? T("전체") : ViewName(v); }  // 전체도 이름이 있음

// ---------------------------------------------------------------- 나만의 카테고리 (/JoyLauncher/categories.txt)
//   [이름]                    화면에 보일 카테고리 이름
//   image = playstation       그림 이름 (테마 → 내 그림 폴더 /JoyLauncher/categories → 포함한 기종 그림 순)
//   include = PS1, PS2, PSP   롬 폴더·카테고리 이름 (쉼표, * = 모두)
//   exclude = …               뺄 롬 폴더·카테고리
//   genre = RPG, 액션         장르에 이 글이 들어간 게임만 (쉼표)
//   games = mypick.txt        롬 경로 목록 파일 (/JoyLauncher 기준, 즐겨찾기와 같은 형식)
//   hide_included = on        묶은 원래 카테고리를 목록에서 숨김 (기본 on, genre 를 쓰면 숨기지 않음)
//   position = top | bottom | after:<카테고리 이름>
//   [hide]                    목록에서 숨길 카테고리 (한 줄에 하나)
struct CustomCat {
    std::string name, image, gamesFile, position = "top";
    std::vector<std::string> include, exclude, genres;
    bool hideIncluded = true;
};
static std::vector<CustomCat> gCustomCats;
static std::vector<std::string> gHideCats;
static std::vector<std::string> SplitList(const std::string &v) {
    std::vector<std::string> out;
    std::stringstream ss(v);
    for (std::string p; std::getline(ss, p, ',');) {
        size_t a = p.find_first_not_of(" \t"), b = p.find_last_not_of(" \t\r");
        if (a != std::string::npos) out.push_back(p.substr(a, b - a + 1));
    }
    return out;
}
static void LoadCustomCategories() {
    gCustomCats.clear();
    gHideCats.clear();
    std::ifstream in(gHome + "/categories.txt");
    std::string line, section;
    bool first = true;
    while (std::getline(in, line)) {
        if (first && line.size() >= 3 && (unsigned char)line[0] == 0xEF) line = line.substr(3);
        first = false;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        size_t lead = line.find_first_not_of(" \t");
        if (lead == std::string::npos) continue;
        line = line.substr(lead);
        if (line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') {
            section = line.substr(1, line.find(']') == std::string::npos ? std::string::npos : line.find(']') - 1);
            if (LowerAscii(section) != "hide") {
                gCustomCats.push_back(CustomCat());
                gCustomCats.back().name = section;
            }
            continue;
        }
        if (LowerAscii(section) == "hide") {
            for (const auto &h : SplitList(line)) gHideCats.push_back(h);
            continue;
        }
        if (gCustomCats.empty()) continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = LowerAscii(line.substr(0, line.find_last_not_of(" \t", eq - 1) + 1)), v = line.substr(eq + 1);
        size_t vs = v.find_first_not_of(" \t");
        v = vs == std::string::npos ? "" : v.substr(vs);
        CustomCat &cc = gCustomCats.back();
        if (k == "image") cc.image = v;
        else if (k == "include") cc.include = SplitList(v);
        else if (k == "exclude") cc.exclude = SplitList(v);
        else if (k == "genre") cc.genres = SplitList(v);
        else if (k == "games") cc.gamesFile = v;
        else if (k == "hide_included") cc.hideIncluded = LowerAscii(v) != "off" && v != "0" && LowerAscii(v) != "no";
        else if (k == "position") cc.position = v;
    }
}
static bool CatMatch(const Collection &c, const std::string &key) {
    if (key == "*") return true;
    std::string k = LowerAscii(key);
    if (LowerAscii(c.name) == k || LowerAscii(T(c.name)) == k || (!c.shortName.empty() && LowerAscii(c.shortName) == k)) return true;
    for (const auto &f : c.folders)
        if (LowerAscii(f) == k) return true;
    return false;
}
static void ApplyCustomCategories(std::vector<Collection> &cols) {
    if (gCustomCats.empty() && gHideCats.empty()) return;
    std::set<size_t> hide;
    std::vector<Collection> made;
    std::map<std::string, const Game *> byFile;
    for (const auto &cc : gCustomCats) {
        Collection n;
        n.name = cc.name;
        n.sortBy = cc.name;
        n.shortName = cc.image.empty() ? cc.name : cc.image;
        n.custom = true;
        std::set<std::string> seen;
        bool all = std::find(cc.include.begin(), cc.include.end(), "*") != cc.include.end();
        // include 에 적은 순서대로 (그림을 대신할 첫 기종 = 처음 적은 것)
        std::vector<std::pair<size_t, size_t>> picks;
        for (size_t i = 0; i < cols.size(); i++) {
            const Collection &c = cols[i];
            if (c.virt || c.custom) continue;
            size_t at = cc.include.size();
            bool out = false;
            for (size_t k = 0; k < cc.include.size(); k++)
                if (at == cc.include.size() && CatMatch(c, cc.include[k])) at = k;
            for (const auto &k : cc.exclude) out = out || CatMatch(c, k);
            if (at < cc.include.size() && !out) picks.push_back({at, i});
        }
        std::stable_sort(picks.begin(), picks.end());
        for (const auto &pk : picks) {
            size_t i = pk.second;
            const Collection &c = cols[i];
            for (const auto &f : c.folders)
                if (std::find(n.folders.begin(), n.folders.end(), f) == n.folders.end()) n.folders.push_back(f);
            for (const auto &g : c.games) {
                if (!cc.genres.empty()) {
                    bool ok = false;
                    for (const auto &ge : cc.genres) ok = ok || LowerAscii(g.genre).find(LowerAscii(ge)) != std::string::npos;
                    if (!ok) continue;
                }
                if (seen.insert(g.file).second) n.games.push_back(g);
            }
            if (cc.hideIncluded && cc.genres.empty() && !all) hide.insert(i);
        }
        if (!cc.gamesFile.empty()) {
            if (byFile.empty())
                for (const auto &c : cols)
                    for (const auto &g : c.games) byFile[g.file] = &g;
            std::ifstream gl(gHome + "/" + cc.gamesFile);
            for (std::string l; std::getline(gl, l);) {
                while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
                auto it = byFile.find(l);
                if (it != byFile.end() && seen.insert(l).second) {
                    n.games.push_back(*it->second);
                    for (const auto &c : cols)
                        if (&c.games.front() <= it->second && it->second <= &c.games.back())
                            for (const auto &f : c.folders)
                                if (std::find(n.folders.begin(), n.folders.end(), f) == n.folders.end()) n.folders.push_back(f);
                }
            }
        }
        std::stable_sort(n.games.begin(), n.games.end(), [](const Game &x, const Game &y) {
            return LowerAscii(x.sortKey.empty() ? x.title : x.sortKey) < LowerAscii(y.sortKey.empty() ? y.title : y.sortKey);
        });
        made.push_back(std::move(n));
    }
    for (size_t i = 0; i < cols.size(); i++)
        for (const auto &h : gHideCats)
            if (CatMatch(cols[i], h)) hide.insert(i);
    std::vector<Collection> rest;
    for (size_t i = 0; i < cols.size(); i++)
        if (!hide.count(i)) rest.push_back(std::move(cols[i]));
    int topAt = 0;
    for (size_t k = 0; k < made.size(); k++) {
        const std::string &pos = gCustomCats[k].position;
        if (made[k].games.empty()) continue;  // 게임이 없는 카테고리는 만들지 않음
        if (LowerAscii(pos) == "bottom") {
            rest.push_back(std::move(made[k]));
        } else if (LowerAscii(pos).rfind("after:", 0) == 0) {
            std::string target = pos.substr(6);
            size_t at = rest.size();
            for (size_t i = 0; i < rest.size(); i++)
                if (CatMatch(rest[i], target)) at = i + 1;
            rest.insert(rest.begin() + at, std::move(made[k]));
        } else {
            rest.insert(rest.begin() + topAt++, std::move(made[k]));
        }
    }
    cols = std::move(rest);
}
#ifdef JOY_BUILDER
static std::vector<Collection> gBaseCols;  // 테마 빌더: 나만의 카테고리 다시 적용용 원래 목록
#endif

static std::vector<char> gFontReg, gFontBold;

static bool ReadAll(const char *path, std::vector<char> &buf) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return false;
    fseek(fp, 0, SEEK_END);
    long n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    buf.resize(n > 0 ? n : 0);
    size_t got = n > 0 ? fread(buf.data(), 1, n, fp) : 0;
    fclose(fp);
    return got == (size_t)n && n > 0;
}

// size: 1280x720 화면 기준 글자 크기 (실제로는 기기 배율만큼 크게 연다)
static TTF_Font *OpenFontMem(std::vector<char> &buf, int size) {
    return TTF_OpenFontRW(SDL_RWFromConstMem(buf.data(), (int)buf.size()), 1, ToPx(size));
}

// 긴 글자 가로 스크롤: 처음 그린 때부터 0.8초 멈춤 → 천천히 왼쪽으로 → 끝에서 1초 멈춤 → 처음부터 반복.
// 글자·위치별로 시작 시각을 기억하고, 한 프레임이라도 안 그려지면(선택이 바뀌면) 지워서 처음부터 다시
struct Marquee {
    Uint32 start;
    Uint32 frame;
};
static std::map<std::string, Marquee> gMarquee;
static Uint32 gFrameNo = 0;
static Uint32 gMarqueeShift = 0;  // 데스크톱 스냅샷: 스크롤 중간 모습 (JOY_MARQUEE_MS)

static void MarqueeNextFrame() {
    gFrameNo++;
    for (auto it = gMarquee.begin(); it != gMarquee.end();)
        it = it->second.frame + 1 < gFrameNo ? gMarquee.erase(it) : std::next(it);
}

static int MarqueeOffset(const std::string &key, int over, int pxPerSec, Uint32 kWait = 800, Uint32 kEnd = 1000) {
    auto it = gMarquee.find(key);
    if (it == gMarquee.end()) it = gMarquee.insert({key, {SDL_GetTicks() - gMarqueeShift, gFrameNo}}).first;
    it->second.frame = gFrameNo;
    Uint32 run = (Uint32)over * 1000 / pxPerSec;
    Uint32 t = (SDL_GetTicks() - it->second.start) % (kWait + run + kEnd);
    if (t < kWait) return 0;
    if (t < kWait + run) return (int)((t - kWait) * pxPerSec / 1000);
    return over;
}

// maxW 를 넘는 한 줄 글자: scroll 이면 가로로 흐르고(선택된 줄·알림), 아니면 끝을 «…» 로
// 지금 그리는 것 전체의 불투명도 (캐러셀 양옆 칸 흐리게): 글자·네모·그림에 곱함
static int gAlpha = 255;
static void AlphaMod(SDL_Texture *t, bool on) {
    if (gAlpha >= 255 || !t) return;
    static Uint8 saved = 255;
    static SDL_BlendMode savedBlend = SDL_BLENDMODE_BLEND;
    if (on) {
        SDL_GetTextureAlphaMod(t, &saved);
        SDL_SetTextureAlphaMod(t, (Uint8)(saved * gAlpha / 255));
        SDL_GetTextureBlendMode(t, &savedBlend);  // 알파 없는 그림(RGB)은 섞기가 꺼져 있어 흐림이 안 먹음
        if (savedBlend == SDL_BLENDMODE_NONE) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    } else {
        SDL_SetTextureAlphaMod(t, saved);
        if (savedBlend == SDL_BLENDMODE_NONE) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE);
    }
}

// 테마 빌더: 요소마다 실제로 그린 자리 모으기 (선택·끌기용)
static bool gTrackBox = false;
static SDL_Rect gDrawBox = {0, 0, 0, 0};
static void TrackBox(const SDL_Rect &r) {
    if (!gTrackBox || r.w <= 0 || r.h <= 0) return;
    if (gDrawBox.w <= 0 || gDrawBox.h <= 0) { gDrawBox = r; return; }
    SDL_Rect u;
    SDL_UnionRect(&gDrawBox, &r, &u);
    gDrawBox = u;
}

// ---- 도움말의 버튼 표시: "[A]" "[ZL]" "[-]" "[L/R]" … 를 스위치 버튼 모양 그림으로
// A·B·X·Y·+·− 는 동그라미, L·R·ZL·ZR 은 둥근 막대. 글자 부분은 비워(투명) 어느 바탕에서도 읽힌다
static TTF_Font *FontRaw(bool bold, int size, bool theme);
static bool ButtonIconsOn();
static bool IsButtonLabel(const std::string &b) {
    static const char *k[] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "-", "−", "START", "SELECT"};
    for (const char *x : k)
        if (b == x) return true;
    return false;
}
// 도움말의 버튼 이름을 지금 상황에 맞게: 닌텐도 계열이 아닌 컨트롤러면 [+] [-] → [START] [SELECT],
// A·B 바꾸기를 켰으면 [A] ↔ [B]. 테마가 적은 도움말(스위치판과 같은 글)에도 그대로 적용된다
static std::string PadHint(const std::string &s) {
    if ((!gPadStartSelect && !gSwapAB) || s.find('[') == std::string::npos) return s;
    std::string out;
    for (size_t i = 0; i < s.size();) {
        size_t e = s[i] == '[' ? s.find(']', i) : std::string::npos;
        if (e == std::string::npos || e - i > 8) { out += s[i++]; continue; }
        std::stringstream in(s.substr(i + 1, e - i - 1));
        std::string rep, part;
        bool ok = true, first = true;
        while (std::getline(in, part, '/')) {
            if (!IsButtonLabel(part)) { ok = false; break; }
            if (gPadStartSelect && part == "+") part = "START";
            else if (gPadStartSelect && (part == "-" || part == "−")) part = "SELECT";
            else if (gSwapAB && part == "A") part = "B";
            else if (gSwapAB && part == "B") part = "A";
            rep += (first ? "" : "/") + part;
            first = false;
        }
        if (!ok || first) { out += s[i++]; continue; }
        out += "[" + rep + "]";
        i = e + 1;
    }
    return out;
}
// 글자를 [버튼] 과 나머지로 나눔. 버튼이 하나도 없으면 false
struct HintPart { std::string text; bool button; };
static bool SplitButtons(const std::string &s, std::vector<HintPart> &out) {
    out.clear();
    bool any = false;
    size_t i = 0;
    std::string cur;
    while (i < s.size()) {
        size_t e = s[i] == '[' ? s.find(']', i) : std::string::npos;
        if (e != std::string::npos && e - i <= 8) {
            std::string in = s.substr(i + 1, e - i - 1);
            std::vector<std::string> keys;
            size_t sl = in.find('/');
            if (sl != std::string::npos) keys = {in.substr(0, sl), in.substr(sl + 1)};
            else keys = {in};
            bool ok = true;
            for (const auto &k : keys) ok = ok && IsButtonLabel(k);
            if (ok) {
                if (!cur.empty()) out.push_back({cur, false});
                cur.clear();
                for (const auto &k : keys) out.push_back({k == "-" ? "−" : k, true});
                any = true;
                i = e + 1;
                continue;
            }
        }
        cur += s[i++];
    }
    if (!cur.empty()) out.push_back({cur, false});
    return any;
}
// 버튼 그림 (색 c, 높이 lh: 화면 좌표). 그림은 실제 점으로 만든다. TextCache 에 함께 둠
static SDL_Texture *ButtonTexture(App &a, const std::string &label, int lh, SDL_Color c) {
    char key[64];
    snprintf(key, sizeof(key), "\x01btn|%d|%02x%02x%02x|", lh, c.r, c.g, c.b);
    int h = ToPx(lh);
    std::string k = key + label;
    auto it = a.text.map.find(k);
    if (it != a.text.map.end()) return it->second;
    bool round = label == "A" || label == "B" || label == "X" || label == "Y" || label == "+" || label == "−";
    bool word = label == "START" || label == "SELECT";  // 글자가 긴 버튼: 글자 폭에 맞춘 둥근 막대
    int w = round ? h : (int)(h * (label.size() > 1 ? 1.8f : 1.5f));
    int fs = std::max(8, (int)(lh * (round ? 0.78f : word ? 0.56f : 0.7f)));  // FontRaw 가 배율을 곱해 연다
    if (word)
        if (TTF_Font *wf = FontRaw(true, fs, false)) {
            int tw = 0;
            if (TTF_SizeUTF8(wf, label.c_str(), &tw, nullptr) == 0) w = tw + (int)(h * 0.72f);
        }
    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!sf) return nullptr;
    // 모양: 동그라미 / 둥근 막대 (가장자리 부드럽게, 4x4 표본)
    float r = h / 2.0f;
    for (int y = 0; y < h; y++) {
        Uint8 *row = (Uint8 *)sf->pixels + y * sf->pitch;
        for (int x = 0; x < w; x++) {
            int in = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    float px = x + (sx + 0.5f) / 4, py = y + (sy + 0.5f) / 4;
                    float cx = std::min(std::max(px, r), w - r);  // 막대: 가운데 부분은 곧게
                    float dx = px - cx, dy = py - r;
                    if (dx * dx + dy * dy <= r * r) in++;
                }
            row[x * 4 + 0] = c.r;
            row[x * 4 + 1] = c.g;
            row[x * 4 + 2] = c.b;
            row[x * 4 + 3] = (Uint8)(c.a * in / 16);
        }
    }
    // + · − 는 직접 그림 (글꼴마다 모양·높이가 달라서)
    if (label == "+" || label == "−") {
        int len = (int)(h * 0.56f), th = std::max(2, (int)(h * 0.14f + 0.5f));
        auto cut = [&](int x0, int y0, int ww, int hh) {
            for (int y = y0; y < y0 + hh; y++)
                for (int x = x0; x < x0 + ww; x++)
                    if (x >= 0 && y >= 0 && x < w && y < h) ((Uint8 *)sf->pixels)[y * sf->pitch + x * 4 + 3] = 0;
        };
        cut((w - len) / 2, (h - th) / 2, len, th);
        if (label == "+") cut((w - th) / 2, (h - len) / 2, th, len);
    }
    // 글자 자리는 비움 (내장 굵은 글꼴)
    if (label != "+" && label != "−")
    if (TTF_Font *lf = FontRaw(true, fs, false)) {
        SDL_Surface *ls = TTF_RenderUTF8_Blended(lf, label.c_str(), SDL_Color{255, 255, 255, 255});
        if (ls) {
            SDL_Surface *lc = SDL_ConvertSurfaceFormat(ls, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(ls);
            if (lc) {
                int minx, maxx, miny, maxy, adv;
                int ox = (w - lc->w) / 2, oy = (h - lc->h) / 2;
                // 대문자 높이 기준으로 세로 가운데 (글꼴의 아래 여백 보정)
                Uint32 ch = (unsigned char)label[0];
                if (TTF_GlyphMetrics32(lf, ch, &minx, &maxx, &miny, &maxy, &adv) == 0)
                    oy = (h - (maxy - miny)) / 2 - (TTF_FontAscent(lf) - maxy);
                for (int y = 0; y < lc->h; y++) {
                    int ty = y + oy;
                    if (ty < 0 || ty >= h) continue;
                    const Uint8 *src = (const Uint8 *)lc->pixels + y * lc->pitch;
                    Uint8 *dst = (Uint8 *)sf->pixels + ty * sf->pitch;
                    for (int x = 0; x < lc->w; x++) {
                        int tx = x + ox;
                        if (tx < 0 || tx >= w) continue;
                        dst[tx * 4 + 3] = (Uint8)(dst[tx * 4 + 3] * (255 - src[x * 4 + 3]) / 255);
                    }
                }
                SDL_FreeSurface(lc);
            }
        }
    }
    SDL_Texture *t = SDL_CreateTextureFromSurface(a.r, sf);
    SDL_FreeSurface(sf);
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    if (a.text.map.size() > 800) a.text.Clear();
    a.text.map[k] = t;
    return t;
}
// 버튼 그림이 섞인 한 줄. 다 들어가지 않으면 false (보통 글자로 그림)
// ---- 터치: 도움말의 버튼("[A] 실행")을 손가락으로 눌러도 되게 자리를 적어 둔다. 게임 이름 등에 든 "[B]" 는 버튼이 아니므로
// 도움말을 그릴 때(HintScope)만
static bool gTouchHint = false;
struct HintScope {
    bool old;
    explicit HintScope(bool on = true) : old(gTouchHint) { gTouchHint = on; }
    ~HintScope() { gTouchHint = old; }
};
// 버튼 이름 → 런처 버튼 번호. 글자는 PadHint 를 거쳐 A·B 바꾸기가 반영된 것이므로 뜻(선택·취소)으로 되돌림
static int ButtonOfLabel(const std::string &l) {
    static const std::pair<const char *, int> k[] = {{"A", 0}, {"B", 1}, {"X", 2}, {"Y", 3}, {"L", 6}, {"R", 7}, {"ZL", 8}, {"ZR", 9},
                                                     {"+", 10}, {"START", 10}, {"-", 11}, {"−", 11}, {"SELECT", 11}};
    for (const auto &p : k)
        if (l == p.first) return gSwapAB && p.second < 2 ? 1 - p.second : p.second;
    return -1;
}
// 버튼 뒤의 설명 글 중 그 버튼에 딸린 부분: 공백이 둘 이상 이어지는 곳(다음 묶음) 전까지
static std::string HintWord(const std::string &t) {
    size_t i = t.find_first_not_of(' ');
    if (i == std::string::npos) return "";
    size_t e = t.find("  ", i);
    return t.substr(0, e);
}
static int TextW(TTF_Font *f, const std::string &t) {
    int w = 0;
    if (!t.empty()) TTF_SizeUTF8(f, t.c_str(), &w, nullptr);
    return FromPx(w);
}
// 버튼 그림을 쓰지 않는 글: 글자 폭으로 자리를 잼. x0 = 글의 왼쪽 끝, [lo, hi) = 보이는 범위
static void HintZones(TTF_Font *f, const std::string &s, int x0, int y, int lo, int hi) {
    for (size_t i = 0; i < s.size();) {
        size_t e = s[i] == '[' ? s.find(']', i) : std::string::npos;
        if (e == std::string::npos || e - i > 8) { i++; continue; }
        int b = ButtonOfLabel(s.substr(i + 1, e - i - 1));
        if (b >= 0) {
            size_t next = s.find('[', e);
            std::string word = HintWord(s.substr(e + 1, next == std::string::npos ? std::string::npos : next - e - 1));
            int l = std::max(lo, x0 + TextW(f, s.substr(0, i))), r = std::min(hi, x0 + TextW(f, s.substr(0, e + 1) + word));
            TouchAddButton(b, {l, y, r - l, FontH(f)});
        }
        i = e + 1;
    }
}
static bool DrawTextButtons(App &a, TTF_Font *f, const std::string &s, int x, int y, SDL_Color c, int maxW, int align) {
    std::vector<HintPart> parts;
    if (!SplitButtons(s, parts)) return false;
    int fh = FontH(f), asc = FontAsc(f);
    int bh = std::max(12, asc * 100 / 100);             // 버튼 높이 ≈ 글자 윗선~바닥선
    int by = y + asc - bh + std::max(1, bh / 10);       // 글자 바닥선보다 조금 아래까지
    int gap = std::max(2, bh / 4);
    struct Piece { SDL_Texture *t; int w, h; bool button; std::string text; };
    std::vector<Piece> ps;
    int total = 0;
    for (size_t i = 0; i < parts.size(); i++) {
        SDL_Texture *t;
        if (parts[i].button) t = ButtonTexture(a, parts[i].text, bh, c);
        else {
            // 버튼 바로 뒤 공백 하나는 버튼 간격으로
            std::string tx = parts[i].text;
            if (i > 0 && parts[i - 1].button && !tx.empty() && tx[0] == ' ') tx.erase(0, 1);
            if (tx.empty()) continue;
            t = a.text.Get(f, tx, c);
        }
        if (!t) return false;
        int w, h;
        SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
        w = FromPx(w);
        h = FromPx(h);
        if (!ps.empty()) total += parts[i].button && ps.back().button ? gap / 2 : gap;
        ps.push_back({t, w, h, parts[i].button, parts[i].text});
        total += w;
    }
    if (maxW > 0 && total > maxW) return false;
    int dx = align == 1 ? x - total / 2 : align == 2 ? x - total : x;
    int cx = dx;
    for (size_t i = 0; i < ps.size(); i++) {
        if (i > 0) cx += ps[i].button && ps[i - 1].button ? gap / 2 : gap;
        AlphaMod(ps[i].t, true);
        CopyPx(a.r, ps[i].t, nullptr, cx, ps[i].button ? by : y);
        AlphaMod(ps[i].t, false);
        if (gTouchHint && ps[i].button) {
            int w = ps[i].w;
            if (i + 1 < ps.size() && !ps[i + 1].button) w += gap + std::min(ps[i + 1].w, TextW(f, HintWord(ps[i + 1].text)));
            TouchAddButton(ButtonOfLabel(ps[i].text), {cx, y, w, fh});
        }
        cx += ps[i].w;
    }
    TrackBox({dx, y, total, fh});
    return true;
}

static void DrawText(App &a, TTF_Font *f, const std::string &s, int x, int y, SDL_Color c, int maxW = 0,
                     int align = 0, int wrap = 0, int clipH = 0, int scroll = 0) {
    if (wrap == 0 && clipH == 0 && s.find('[') != std::string::npos && ButtonIconsOn() &&
        DrawTextButtons(a, f, s, x, y, c, maxW, align))
        return;
    SDL_Texture *t = a.text.Get(f, s, c, wrap);
    if (!t) return;
    // pw·ph·src 는 실제 점, 그 밖은 화면 좌표
    int pw, ph;
    SDL_QueryTexture(t, nullptr, nullptr, &pw, &ph);
    int tw = FromPx(pw), th = FromPx(ph);
    SDL_Rect src = {0, 0, pw, ph};
    SDL_Texture *ell = nullptr;
    int ellW = 0, boxW = tw, drawW = tw, drawH = th;
    if (maxW > 0 && tw > maxW) {
        boxW = drawW = maxW;
        src.w = std::min(pw, ToPx(maxW));
        if (wrap == 0 && scroll > 0) {
            src.x = ToPx(MarqueeOffset(s + "@" + std::to_string(x) + "," + std::to_string(y), tw - maxW, scroll));
            src.x = std::max(0, std::min(src.x, pw - src.w));
        } else if (wrap == 0 && (ell = a.text.Get(f, "…", c))) {
            int epw;
            SDL_QueryTexture(ell, nullptr, nullptr, &epw, nullptr);
            ellW = FromPx(epw);
            drawW = std::max(0, maxW - ellW);
            src.w = std::min(pw, ToPx(drawW));
        }
    }
    if (clipH > 0 && th > clipH) {
        int ls = TTF_FontLineSkip(f), clipPx = ToPx(clipH);
        src.h = std::min(ph, (wrap > 0 && ls > 0) ? clipPx / ls * ls : clipPx);  // 여러 줄이면 줄 단위로 자름
        drawH = FromPx(src.h);
        // 긴 설명: 3초 읽을 시간 → 천천히 위로 → 끝에서 3초 → 처음부터
        if (wrap > 0 && scroll > 0) {
            src.y = ToPx(MarqueeOffset(s + "@" + std::to_string(x) + "," + std::to_string(y), th - drawH, scroll, 3000, 3000));
            src.y = std::max(0, std::min(src.y, ph - src.h));
        }
    }
    int dx = x;
    if (align == 1) dx = x - boxW / 2;
    if (align == 2) dx = x - boxW;
    AlphaMod(t, true);
    CopyPx(a.r, t, &src, dx, y);
    AlphaMod(t, false);
    TrackBox({dx, y, boxW, drawH});
    if (gTouchHint && wrap == 0 && s.find('[') != std::string::npos) HintZones(f, s, dx - FromPx(src.x), y, dx, dx + boxW);
    if (ell) {
        AlphaMod(ell, true);
        CopyPx(a.r, ell, nullptr, dx + drawW, y);
        AlphaMod(ell, false);
    }
}

// 누를 수 있는 도움말 줄
static void DrawHint(App &a, TTF_Font *f, const std::string &s, int x, int y, SDL_Color c, int maxW = 0, int align = 0, int wrap = 0, int clipH = 0,
                     int scroll = 0) {
    HintScope on;
    DrawText(a, f, s, x, y, c, maxW, align, wrap, clipH, scroll);
}

// 스크롤 속도 (px/초): 목록·제목은 천천히, 알림 상자는 조금 빠르게 (긴 오류도 끝까지 읽을 수 있게)
static const int kScroll = 40, kScrollMsg = 80, kScrollDesc = 14;

static void Fill(App &a, int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(a.r, c.r, c.g, c.b, (Uint8)(c.a * gAlpha / 255));
    SDL_Rect rc = {x, y, w, h};
    SDL_RenderFillRect(a.r, &rc);
    TrackBox(rc);
}

// ---- 메뉴 창 꾸밈 (uistyle.cpp, 스위치판과 같은 파일): 테마 색에 맞춘 판·테두리·글자 + 둥근 모서리. 테마 없음은 예전 색 그대로
static MenuStyle Menu() {
    MenuStyle m;
    MenuStyleFrom(gTheme.layout, !gTheme.base.empty(), m);
    return m;
}

// 둥근 네모: 귀퉁이 4개는 실제 해상도(gScale)로 만든 그림(부드럽게, TextCache 에 둠), 나머지는 서로 겹치지 않는 네모
static void DrawRound(App &a, int x, int y, int w, int h, int r, int bw, SDL_Color fill, SDL_Color border) {
    if (w <= 0 || h <= 0) return;
    if (bw <= 0) { bw = 0; border = fill; }
    r = std::max(0, std::min(r, std::min(w, h) / 2));
    if (r == 0) {
        if (bw == 0) { Fill(a, x, y, w, h, fill); return; }
        bw = std::min(bw, std::min(w, h) / 2);
        Fill(a, x, y, w, bw, border);
        Fill(a, x, y + h - bw, w, bw, border);
        Fill(a, x, y + bw, bw, h - 2 * bw, border);
        Fill(a, x + w - bw, y + bw, bw, h - 2 * bw, border);
        Fill(a, x + bw, y + bw, w - 2 * bw, h - 2 * bw, fill);
        return;
    }
    bw = std::min(bw, r);
    int R = std::max(1, ToPx(r)), BW = bw ? std::max(1, ToPx(bw)) : 0;  // 그림은 실제 점 크기로
    char key[96];
    snprintf(key, sizeof(key), "\x02rnd|%d|%d|%02x%02x%02x%02x|%02x%02x%02x%02x", R, BW, fill.r, fill.g, fill.b, fill.a, border.r,
             border.g, border.b, border.a);
    SDL_Texture *t = nullptr;
    auto it = a.text.map.find(key);
    if (it != a.text.map.end()) {
        t = it->second;
    } else {
        if (a.text.map.size() > 800) a.text.Clear();
        std::vector<Uint8> px;
        RoundCornerPixels(R, BW, fill, border, px);
        if (SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), 2 * R, 2 * R, 32, 8 * R, SDL_PIXELFORMAT_RGBA32)) {
            t = SDL_CreateTextureFromSurface(a.r, sf);
            SDL_FreeSurface(sf);
        }
        if (t) {
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
            a.text.map[key] = t;
        }
    }
    if (t) {
        AlphaMod(t, true);
        SDL_Rect s[4] = {{0, 0, R, R}, {R, 0, R, R}, {0, R, R, R}, {R, R, R, R}};
        SDL_FRect d[4] = {{(float)x, (float)y, (float)r, (float)r},
                          {(float)(x + w - r), (float)y, (float)r, (float)r},
                          {(float)x, (float)(y + h - r), (float)r, (float)r},
                          {(float)(x + w - r), (float)(y + h - r), (float)r, (float)r}};
        for (int i = 0; i < 4; i++) SDL_RenderCopyF(a.r, t, &s[i], &d[i]);
        AlphaMod(t, false);
    }
    int mw = w - 2 * r, mh = h - 2 * r;
    if (mw > 0) {
        if (bw) {
            Fill(a, x + r, y, mw, bw, border);
            Fill(a, x + r, y + h - bw, mw, bw, border);
        }
        Fill(a, x + r, y + bw, mw, r - bw, fill);
        Fill(a, x + r, y + h - r, mw, r - bw, fill);
    }
    if (mh > 0) {
        if (bw) {
            Fill(a, x, y + r, bw, mh, border);
            Fill(a, x + w - bw, y + r, bw, mh, border);
        }
        Fill(a, x + bw, y + r, w - 2 * bw, mh, fill);
    }
}

// 메뉴 창: 화면을 어둡게 덮고 판. panelA: 테마 없음일 때 판 불투명도를 따로 (-1 = 꾸밈 그대로)
static void MenuPanel(App &a, const MenuStyle &m, int x, int y, int w, int h, int dimA = 120, int panelA = -1) {
    TouchLayer({x, y, w, h});
    if (dimA > 0) Fill(a, 0, 0, W, H, {0, 0, 0, (Uint8)dimA});
    SDL_Color p = m.panel;
    if (panelA >= 0 && !m.themed) p.a = (Uint8)panelA;
    DrawRound(a, x, y, w, h, m.radius, m.borderW, p, m.border);
}
static void MenuSel(App &a, const MenuStyle &m, int x, int y, int w, int h) { DrawRound(a, x, y, w, h, m.selRadius, 0, m.sel, m.sel); }
// 메뉴 창 목록을 터치로: 줄 하나 (y = 글자 줄의 by + 66 + …), 목록 전체
static void MenuTouchRow(int idx, int bx, int y, int bw) { TouchAddItem(idx, {bx + 16, y - 4, bw - 32, kRowH}); }
// 창 목록의 맨 윗줄: 고른 줄이 가운데. 터치로 넘긴 뒤에는 그 자리 그대로 (고른 줄이 보이는 동안)
static int MenuTop(const char *key, int sel, int rows, int n) {
    float c = 0;
    if (TouchScrolling(key, c) || TouchHeld(key, c)) {
        int t = std::max(0, std::min((int)lroundf(c) - rows / 2, n - rows));
        if (sel >= t && sel < t + rows) return t;
    }
    return std::max(0, std::min(sel - rows / 2, n - rows));
}
static void MenuTouchList(const char *key, int *sel, int rows, int top, int n, int tap) {
    TouchList l;
    l.key = key;
    l.linePx = (float)kRowH;
    l.n = n;
    l.center = top + rows / 2;
    l.sel = sel;
    l.tap = tap;
    TouchSetList(l);
}
// 뜻이 있는 색의 상자 (오류 빨강·완료 초록·삭제 확인): 색은 그대로, 둥근 모서리 + 테마면 밝은 같은 색 테두리
static void NoticeBox(App &a, const MenuStyle &m, int x, int y, int w, int h, SDL_Color c) {
    SDL_Color b = {(Uint8)std::min(255, c.r + 80), (Uint8)std::min(255, c.g + 80), (Uint8)std::min(255, c.b + 80), 255};
    DrawRound(a, x, y, w, h, m.radius, m.themed ? m.borderW : 0, c, b);
}
// 진행 막대 (frac 0~1)
static void ProgressBar(App &a, const MenuStyle &m, int x, int y, int w, int h, double frac) {
    DrawRound(a, x, y, w, h, h / 2, 0, m.track, m.track);
    int fw = (int)(w * std::max(0.0, std::min(1.0, frac)));
    if (fw > 0) DrawRound(a, x, y, fw, h, h / 2, 0, m.title, m.title);
}
// 도움말의 "[X] <이름>": 이 판의 X 버튼은 BGM · 소리 설정 → 스위치판 테마의 "[X] 홈브루" 등 어떤 이름이든 BGM 으로
static std::string FixX(const std::string &s) { return FixXLabel(s, "BGM", true); }

// k: 불투명도 0~1 (화면 사진과 미리보기 영상이 서로 바뀔 때)
static SDL_Rect DrawImage(App &a, SDL_Texture *t, int x, int y, int w, int h, float k = 1.0f) {
    int bw, bh;
    SDL_QueryTexture(t, nullptr, nullptr, &bw, &bh);
    float s = std::min(w / (float)bw, h / (float)bh);
    SDL_Rect d = {x + (int)(w - bw * s) / 2, y + (int)(h - bh * s) / 2, (int)(bw * s), (int)(bh * s)};
    if (k < 1.0f) {
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureAlphaMod(t, (Uint8)(255 * std::max(0.0f, k)));
    }
    AlphaMod(t, true);
    SDL_RenderCopy(a.r, t, nullptr, &d);
    AlphaMod(t, false);
    if (k < 1.0f) SDL_SetTextureAlphaMod(t, 255);
    TrackBox(d);
    return d;
}


// 화면 가득 채우기 (비율 유지, 넘치는 부분은 잘라냄)
static void DrawCover(App &a, SDL_Texture *t) {
    int bw, bh;
    SDL_QueryTexture(t, nullptr, nullptr, &bw, &bh);
    float s = std::max(W / (float)bw, H / (float)bh);
    int sw = (int)(W / s), sh = (int)(H / s);
    SDL_Rect src = {(bw - sw) / 2, (bh - sh) / 2, sw, sh};
    SDL_RenderCopy(a.r, t, &src, nullptr);
}

// ---------------------------------------------------------------- 배터리 (HOME 화면과 같은 오른쪽 위)
struct Battery {
    int percent = -1;  // -1: 모름 (표시 안 함)
    bool charging = false;
    Uint32 nextRead = 0;
};
static Battery gBattery;

static void ReadBattery() {
    if (SDL_GetTicks() < gBattery.nextRead) return;
    gBattery.nextRead = SDL_GetTicks() + 5000;
    bool charging = false;
    int pct = plat::Battery(charging);  // 데스크톱 시험판: JOY_BATTERY=76 또는 76,c (충전 중)
    if (pct >= 0) {
        gBattery.percent = pct;
        gBattery.charging = charging;
    }
}

// 오른쪽 끝을 right 에 맞춰 «76% [■■■ ]» 를 그리고, 차지한 왼쪽 x 를 돌려준다
static int DrawBattery(App &a, int right, int y, SDL_Color base = kWhite) {
    ReadBattery();
    if (gBattery.percent < 0) return right;
    const int bw = 40, bh = 20, nub = 4;
    int bx = right - nub - bw, by = y;
    bool low = gBattery.percent <= 15 && !gBattery.charging;
    SDL_Color fill = low ? SDL_Color{235, 60, 60, 255} : gBattery.charging ? SDL_Color{80, 220, 120, 255} : base;
    // 테두리 (모서리를 깎아 둥글게)
    SDL_SetRenderDrawColor(a.r, base.r, base.g, base.b, 255);
    SDL_Rect edges[] = {{bx + 2, by, bw - 4, 2}, {bx + 2, by + bh - 2, bw - 4, 2}, {bx, by + 2, 2, bh - 4},
                        {bx + bw - 2, by + 2, 2, bh - 4}, {bx + 1, by + 1, 1, 1}, {bx + bw - 2, by + 1, 1, 1},
                        {bx + 1, by + bh - 2, 1, 1}, {bx + bw - 2, by + bh - 2, 1, 1},
                        {bx + bw, by + 6, nub - 1, bh - 12}};
    SDL_RenderFillRects(a.r, edges, (int)(sizeof edges / sizeof edges[0]));
    int inner = bw - 8;
    int fw = std::max(gBattery.percent > 0 ? 2 : 0, inner * std::min(100, gBattery.percent) / 100);
    Fill(a, bx + 4, by + 4, fw, bh - 8, fill);
    if (gBattery.charging) {
        // 번개 (가운데)
        float cx = bx + bw / 2.0f, cy = by + bh / 2.0f;
        SDL_Color k = {20, 20, 26, 255};
        SDL_Vertex v[6] = {
            {{cx + 2, cy - 8}, k, {0, 0}}, {{cx - 5, cy + 1}, k, {0, 0}}, {{cx + 1, cy + 1}, k, {0, 0}},
            {{cx - 2, cy + 8}, k, {0, 0}}, {{cx + 5, cy - 1}, k, {0, 0}}, {{cx - 1, cy - 1}, k, {0, 0}},
        };
        SDL_RenderGeometry(a.r, nullptr, v, 6, nullptr, 0);
    }
    char txt[16];
    snprintf(txt, sizeof txt, "%d%%", gBattery.percent);
    SDL_Texture *t = a.text.Get(a.fInfo, txt, low ? fill : base);
    int tw = 0, th = 0;
    if (t) SDL_QueryTexture(t, nullptr, nullptr, &tw, &th);
    tw = FromPx(tw);
    th = FromPx(th);
    int tx = bx - 8 - tw;
    if (t) CopyPx(a.r, t, nullptr, tx, by + bh / 2 - th / 2);
    return tx;
}

// 지금 화면에 테마 배경이 깔렸는지 (배경이 있을 때만 반투명 스타일)
static bool gBackDrawn = false;
static int gBatteryLeft = W;  // 배터리 표시가 시작되는 x (그 왼쪽에 다른 표시)
static bool Themed() { return gBackDrawn; }

// col: 배경·로고를 고를 카테고리 (nullptr = 기본 배경)
static void Frame(App &a, const std::string &title, const std::string &hint, const Collection *col = nullptr,
                  bool logoTitle = false) {
    SDL_SetRenderDrawColor(a.r, 30, 30, 38, 255);
    SDL_RenderClear(a.r);
    bool themed = gTheme.Active();
    if (themed) {
        // 카테고리(플랫폼)별 배경. 그 카테고리 배경이 없으면 배경 없이 기본 화면
        // (카테고리가 아닌 메뉴 항목에서는 테마의 default 배경)
        std::string bg = ThemeFind(gTheme.bg, col, "backgrounds");
        SDL_Texture *t = nullptr;
        if (!bg.empty()) {
            t = a.backs.Find(bg);
            // 빠르게 넘길 때는 디스크에서 읽지 않고 직전 배경 유지
            if (!t && SDL_GetTicks() - a.selChanged > 150) t = a.backs.Load(bg);
            if (t) a.lastBack = bg;
            else if (!a.lastBack.empty()) t = a.backs.Find(a.lastBack);
        } else {
            a.lastBack.clear();
        }
        if (t) {
            DrawCover(a, t);
            Fill(a, 0, 0, W, H, {0, 0, 0, (Uint8)gTheme.dim});
        }
        gBackDrawn = t != nullptr;
    } else {
        gBackDrawn = false;
    }
    Uint8 barA = gBackDrawn ? 200 : 255;
    Fill(a, 0, 0, W, 76, {kDark.r, kDark.g, kDark.b, barA});
    Fill(a, 0, H - 52, W, 52, {kDark.r, kDark.g, kDark.b, barA});
    std::string logo = col && logoTitle ? ThemeFind(gTheme.logo, col, "logos") : "";
    SDL_Texture *lt = logo.empty() ? nullptr : a.images.Load(logo);
    if (lt) DrawImage(a, lt, W / 2 - 220, 8, 440, 60);
    else DrawText(a, a.fTitle, title, W / 2, 18, kAccent, 640, 1, 0, 0, kScroll);
    gBatteryLeft = DrawBattery(a, W - 24, 28);
    DrawText(a, a.fInfo, hint, W / 2, H - 40, kWhite, 0, 1);
}

// ---------------------------------------------------------------- 미리보기 영상
// 게임 화면에서 고른 게임에 영상이 있으면 화면 사진 자리(media 요소, source = screenshot 인 그림)에서 재생한다.
// 선택이 잠시 멈춘 뒤 시작하고, 첫 장면이 올 때까지는 화면 사진(없으면 박스 사진)을 그대로 보여 준다
static bool gShotMode = false;            // 데스크톱 스냅샷
static const Game *gVideoGame = nullptr;  // 게임 화면에서 지금 고른 게임 (이 게임의 영상만 재생)
// 게임·앱을 실행한 직후: 그 앱이 화면에 뜰 때까지(런처는 아직 돌고 있음) 영상을 다시 시작하지 않는다. 돌아오면 0
static Uint32 gVideoHoldUntil = 0;

// 데스크톱 스냅샷에서는 재생하지 않는다 (JOY_SHOT_VIDEO 를 주면 첫 장면을 기다려 찍음)
static void ApplyVideo() { VideoConfigure(gVideoOn && (!gShotMode || getenv("JOY_SHOT_VIDEO")), gSound == "video"); }

// 그 게임의 미리보기 영상 그림 (재생 중일 때만). k = 나타나는 정도 0~1.
// first = 영상을 보여 줄 게임 (영상이 있으면 영상, 없으면 사진. 영상을 읽는 동안은 사진을 보이다가 첫 장면이 나오면 겹치며 바뀜)
static SDL_Texture *GameVideo(App &a, const Game *g, float &k, bool &first) {
    k = 1.0f;
    first = false;
    if (!g || g != gVideoGame || g->video.empty()) return nullptr;
    first = VideoUsable(g->video);
    Uint32 ms = 0;
    SDL_Texture *t = VideoWant(a.r, g->video, &ms);
    const Uint32 kFadeMs = 250;
    if (t && AnimOn() && ms < kFadeMs) k = ms / (float)kFadeMs;
    return t;
}

static SDL_Color SelColor() { return Themed() ? SDL_Color{70, 70, 110, 210} : kSel; }

// ---------------------------------------------------------------- 화면 구성 그리기 (layout.txt)
// 화면은 요소(그림·글자·목록 …)의 모음이다. 기본 구성은 layout.cpp 에 있고, 테마의 layout.txt 가 덮어쓴다.

// 색 이름 → 실제 색. bar·selection 은 배경 그림이 깔렸을 때 반투명 (테마가 값을 정하면 그 값)
static SDL_Color LC(const LColor &c) {
    if (c.name.empty()) return {c.r, c.g, c.b, c.a};
    auto it = gTheme.layout.colors.find(c.name);
    if (it != gTheme.layout.colors.end()) return {it->second.r, it->second.g, it->second.b, it->second.a};
    if (c.name == "dim") return kGrey;
    if (c.name == "scrollbar") return LC(LColor{"dim"});  // color.scrollbar 가 없으면 dim 색
    if (c.name == "accent") return kAccent;
    if (c.name == "selection") return SelColor();
    if (c.name == "bar") return {kDark.r, kDark.g, kDark.b, (Uint8)(gBackDrawn ? 200 : 255)};
    return kWhite;  // text, selected, 모르는 이름
}

// 작은 스크롤바: 바탕(같은 색 25%) + 손잡이. pos = 맨 위(왼쪽)에 보이는 항목(소수 가능), visible = 한 번에 보이는 수
static void DrawScrollbar(App &a, int x, int y, int len, int thick, bool vertical, float pos, float visible, int n, SDL_Color thumb) {
    if (n <= 0 || len <= thick * 2 || thick <= 0) return;
    SDL_Color track = thumb;
    track.a = (Uint8)(thumb.a / 4);
    int r = thick / 2;
    if (vertical) DrawRound(a, x, y, thick, len, r, 0, track, track);
    else DrawRound(a, x, y, len, thick, r, 0, track, track);
    float frac = std::min(1.0f, visible / (float)n);
    int tl = std::min(len, std::max(thick * 3, (int)lroundf(len * frac)));
    float maxPos = std::max(0.0f, n - visible);
    float t = maxPos > 0 ? std::max(0.0f, std::min(1.0f, pos / maxPos)) : 0.0f;
    int off = (int)lroundf((len - tl) * t);
    if (vertical) DrawRound(a, x, y + off, thick, tl, r, 0, thumb, thumb);
    else DrawRound(a, x + off, y, tl, thick, r, 0, thumb, thumb);
}

// 목록 요소의 스크롤바 (scrollbar = auto 면 넘칠 때만). 줄·격자: 오른쪽 세로, 캐러셀: 가로는 아래 가운데·세로는 오른쪽
// edge: 막대를 놓을 바깥 끝 (세로 = 오른쪽 x, 가로 = 아래 y, -1 = 요소 자리 끝). 확대된 캐러셀 칸과 겹치지 않게
static void ElemScrollbar(App &a, const Elem &e, bool overflow, bool vertical, int len, float pos, float visible, int n, int edge = -1) {
    if (e.scrollbar == 2 || (e.scrollbar == 0 && !overflow) || n <= 0) return;
    int t = e.sbW, x, y;
    if (vertical) {
        x = std::min((edge >= 0 ? edge : e.x + e.w) + 6, W - t - 2);
        y = e.y + (e.h - len) / 2;
    } else {
        x = e.x + (e.w - len) / 2;
        y = std::min((edge >= 0 ? edge : e.y + e.h) + 6, H - t - 2);
    }
    DrawScrollbar(a, x + e.sbX, y + e.sbY, len, t, vertical, pos, visible, n, LC(e.sbColor));
}

// 메뉴 창(옵션·테마 선택·홈브루 즐겨찾기) 목록의 스크롤바: 창 오른쪽 안쪽
static void MenuScrollbar(App &a, const MenuStyle &m, int bx, int by, int bw, int rows, int top, int n, int listTop = 62) {
    if (n <= rows) return;
    DrawScrollbar(a, bx + bw - 12, by + listTop, rows * kRowH, 4, true, (float)top, (float)rows, n, m.dim);
}

// 테마 폴더 기준 파일 경로 (폴더 밖으로 나가는 경로는 무시)
static std::string ThemeFile(const std::string &rel) {
    if (rel.empty() || gTheme.base.empty() || rel[0] == '/' || rel[0] == '\\' || rel.find("..") != std::string::npos ||
        rel.find(':') != std::string::npos)
        return "";
    return gTheme.base + "/" + rel;
}

// backgrounds·logos 밖의 그림 폴더 (icons 등): 처음 쓸 때 읽어 둔다
static const std::map<std::string, std::string> &ThemeFolder(const std::string &folder) {
    std::string key = LowerAscii(folder);
    auto it = gTheme.folders.find(key);
    if (it != gTheme.folders.end()) return it->second;
    auto &m = gTheme.folders[key];
    std::string dir = ThemeFile(folder);
    if (!dir.empty()) IndexImages(dir, m);
    return m;
}

// 글꼴: 내장 나눔고딕 + 테마 글꼴(layout.txt 의 font / font_bold). 크기별로 열어 둔다.
struct FontSet {
    std::vector<char> reg, bold;       // 테마 글꼴 파일 내용 (없으면 빔)
    std::map<int, TTF_Font *> fonts;   // 크기*4 + 굵게*2 + 테마
    std::map<std::string, bool> covers[2];  // 테마 글꼴에 그 글의 글자가 다 있는지 (일반 / 굵게)
    std::map<std::string, bool> appCovers[2];  // 런처 글꼴(나눔고딕)에 다 있는지 — 없으면 한중일 대체 글꼴로
    Uint32 serial = 0xffffffffu;
};
static FontSet gFonts;

// 테마가 바뀌었으면 글꼴·글자·작은 그림 캐시를 비우고 테마 글꼴을 읽는다
static void FontsSync(App &a) {
    if (gFonts.serial == gThemeSerial) return;
    gFonts.serial = gThemeSerial;
    a.text.Clear();
    a.thumbs.Clear();
    for (auto &kv : gFonts.fonts)
        if (kv.second) TTF_CloseFont(kv.second);
    gFonts.fonts.clear();
    gFonts.covers[0].clear();
    gFonts.covers[1].clear();
    gFonts.appCovers[0].clear();
    gFonts.appCovers[1].clear();
    gFonts.reg.clear();
    gFonts.bold.clear();
    std::string fr = ThemeFile(gTheme.layout.font), fb = ThemeFile(gTheme.layout.fontBold);
    if (!fr.empty() && !ReadAll(fr.c_str(), gFonts.reg)) gFonts.reg.clear();
    if (!fb.empty() && !ReadAll(fb.c_str(), gFonts.bold)) gFonts.bold.clear();
    if (gFonts.bold.empty()) gFonts.bold = gFonts.reg;  // 굵은 글꼴을 안 정했으면 일반 글꼴로
}

static TTF_Font *FontRaw(bool bold, int size, bool theme) {
    int key = size * 4 + (bold ? 2 : 0) + (theme ? 1 : 0);
    auto it = gFonts.fonts.find(key);
    if (it != gFonts.fonts.end()) return it->second;
    std::vector<char> &buf = theme ? (bold ? gFonts.bold : gFonts.reg) : (bold ? gFontBold : gFontReg);
    TTF_Font *f = buf.empty() ? nullptr : OpenFontMem(buf, size);
    gFonts.fonts[key] = f;
    return f;
}

// s 를 그릴 글꼴. 테마 글꼴에 없는 글자(한글 등)가 섞인 글은 내장 글꼴로 그린다.
// 글꼴에 그 글의 글자가 모두 있는지 (결과를 기억)
static bool FontCovers(TTF_Font *f, std::map<std::string, bool> &memo, const std::string &s) {
    auto it = memo.find(s);
    if (it != memo.end()) return it->second;
    bool ok = true;
    const unsigned char *p = (const unsigned char *)s.c_str();
    while (*p && ok) {
        Uint32 cp = *p;
        int extra = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
        if (extra) cp &= 0x3F >> extra;
        p++;
        for (int i = 0; i < extra && *p; i++) cp = (cp << 6) | (*p++ & 0x3F);
        if (cp > 0x20 && !TTF_GlyphIsProvided32(f, cp)) ok = false;
    }
    if (memo.size() > 4000) memo.clear();
    memo[s] = ok;
    return ok;
}

// 한중일 대체 글꼴: 런처 글꼴(나눔고딕)에 없는 일본어 가나·한자 등이 든 글. 기기에 있는 글꼴을 쓴다 (앱에 넣지 않음)
static std::string FallbackFontPath() {
    static std::string path = [] {
        static const char *cands[] = {
#ifdef __ANDROID__
            "/system/fonts/NotoSansCJK-Regular.ttc", "/system/fonts/NotoSansCJKjp-Regular.otf", "/system/fonts/NotoSansJP-Regular.otf",
            "/system/fonts/DroidSansFallbackFull.ttf", "/system/fonts/DroidSansFallback.ttf",
#else
            "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
            "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
#endif
        };
        for (const char *c : cands) {
            struct stat st;
            if (stat(c, &st) == 0 && S_ISREG(st.st_mode)) return std::string(c);
        }
        return std::string();
    }();
    return path;
}

static TTF_Font *FallbackFont(int size) {
    int key = 1000000 + size;
    auto it = gFonts.fonts.find(key);
    if (it != gFonts.fonts.end()) return it->second;
    std::string p = FallbackFontPath();
    TTF_Font *f = p.empty() ? nullptr : TTF_OpenFontIndex(p.c_str(), ToPx(size), 0);  // .ttc 의 0번 = 일본어 판(JP)
    gFonts.fonts[key] = f;
    return f;
}

// 글에 맞는 글꼴: 테마 글꼴(글자가 다 있으면) → 런처 글꼴 → 런처 글꼴에도 없는 글자(일본어 등)가 있으면 기기의 한중일 글꼴
static TTF_Font *FontFor(bool bold, int size, const std::string &s) {
    if (!(bold ? gFonts.bold : gFonts.reg).empty())
        if (TTF_Font *f = FontRaw(bold, size, true))
            if (FontCovers(f, gFonts.covers[bold ? 1 : 0], s)) return f;
    TTF_Font *app = FontRaw(bold, size, false);
    if (app && !FontCovers(app, gFonts.appCovers[bold ? 1 : 0], s))
        if (TTF_Font *c = FallbackFont(size)) return c;
    return app;
}
// 이번 프레임에 디스크에서 새로 읽을 수 있는 작은 그림 수 (격자를 처음 그릴 때 끊기지 않게 나눠 읽음)
static int gLoadBudget = 1;

static SDL_Texture *Thumb(App &a, const std::string &path, int w, int h, bool cover, bool now) {
    if (path.empty()) return nullptr;
    bool known = false;
    SDL_Texture *t = a.thumbs.Find(path, w, h, known);
    if (known) return t;
    if (!now && gLoadBudget <= 0) return nullptr;
    if (!now) gLoadBudget--;
    return a.thumbs.Load(path, w, h, cover);
}

// 칸에 맞춰 그리기. fit: 0 비율 유지(안에 맞춤) / 1 비율 유지(가득, 넘치면 자름) / 2 늘림
// 마지막으로 그린 맞춤 그림 자리 (외곽선용)
static SDL_Rect gLastFit = {0, 0, 0, 0};

static void DrawFitRaw(App &a, SDL_Texture *t, int x, int y, int w, int h, int fit, int align, int valign) {
    int bw, bh;
    SDL_QueryTexture(t, nullptr, nullptr, &bw, &bh);
    if (w <= 0 || h <= 0) {  // 크기를 안 정했으면 그림 크기 그대로
        SDL_Rect d = {x, y, bw, bh};
        SDL_RenderCopy(a.r, t, nullptr, &d);
        TrackBox(d);
        gLastFit = d;
        return;
    }
    TrackBox({x, y, w, h});
    gLastFit = {x, y, w, h};
    if (fit == 2) {
        SDL_Rect d = {x, y, w, h};
        SDL_RenderCopy(a.r, t, nullptr, &d);
    } else if (fit == 1) {
        float s = std::max(w / (float)bw, h / (float)bh);
        int sw = (int)(w / s), sh = (int)(h / s);
        SDL_Rect src = {(bw - sw) / 2, (bh - sh) / 2, sw, sh};
        SDL_Rect d = {x, y, w, h};
        SDL_RenderCopy(a.r, t, &src, &d);
    } else {
        float s = std::min(w / (float)bw, h / (float)bh);
        int dw = (int)(bw * s), dh = (int)(bh * s);
        SDL_Rect d = {x + (align == 0 ? 0 : align == 2 ? w - dw : (int)(w - bw * s) / 2),
                      y + (valign == 0 ? 0 : valign == 2 ? h - dh : (int)(h - bh * s) / 2), dw, dh};
        SDL_RenderCopy(a.r, t, nullptr, &d);
        gLastFit = d;
    }
}

// 박스아트·화면 그림 둘레 1px 선 (better-ui: 순검정/순흰 10%, 색 섞인 회색 금지). [theme] image_outline (v1.6.3)
static void ImageOutline(App &a, SDL_Rect d) {
    int m = gTheme.layout.imgOutline;
    if (!m || d.w < 3 || d.h < 3) return;
    Uint8 v = m == 1 ? 0 : 255;
    SDL_SetRenderDrawBlendMode(a.r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(a.r, v, v, v, (Uint8)(26 * gAlpha / 255));
    SDL_RenderDrawRect(a.r, &d);
}

// 칸 그림자 그림 (better-ui: 테두리 대신 겹친 투명 그림자). lifted = 선택 칸 (더 높이)
// 그림은 칸(w x h)보다 pad 만큼 사방으로 큼. 모양 안쪽은 비워 반투명 카드 뒤가 어두워지지 않게 함
struct ShadowLayer { float y, blur, a; };
static std::map<std::string, SDL_Texture *> gShadowTex;
static SDL_Texture *ShadowTex(App &a, int w, int h, int r, bool lifted, int &pad) {
    static const ShadowLayer kRest[2] = {{2, 4, 0.08f}, {8, 20, 0.12f}};
    static const ShadowLayer kLift[2] = {{4, 8, 0.10f}, {16, 32, 0.16f}};
    const ShadowLayer *L = lifted ? kLift : kRest;
    pad = (int)(L[1].blur + L[1].y) + 2;
    std::string key = std::to_string(w) + "x" + std::to_string(h) + "r" + std::to_string(r) + (lifted ? "L" : "R");
    auto it = gShadowTex.find(key);
    if (it != gShadowTex.end()) return it->second;
    int W2 = w + pad * 2, H2 = h + pad * 2;
    if (W2 > 2048 || H2 > 2048) return nullptr;
    r = std::min(r, std::min(w, h) / 2);
    auto inside = [&](float x, float y, float ox, float oy) {  // 둥근 네모(칸 자리 + ox,oy 옮김) 안인지
        float lx = x - pad - ox, ly = y - pad - oy;
        if (lx < 0 || ly < 0 || lx >= w || ly >= h) return 0.0f;
        float cx = std::min(std::max(lx, (float)r), (float)(w - r)), cy = std::min(std::max(ly, (float)r), (float)(h - r));
        float dx = lx - cx, dy = ly - cy;
        return dx * dx + dy * dy <= (float)r * r ? 1.0f : 0.0f;
    };
    std::vector<float> acc(W2 * H2, 0.0f), m(W2 * H2), tmp(W2 * H2);
    for (int li = 0; li < 2; li++) {
        for (int y = 0; y < H2; y++)
            for (int x = 0; x < W2; x++) m[y * W2 + x] = inside(x + 0.5f, y + 0.5f, 0, L[li].y);
        int br = std::max(1, (int)(L[li].blur / 3));  // 상자 흐림 3번 ≈ 가우스 (CSS blur 값 기준)
        for (int pass = 0; pass < 3; pass++) {
            for (int y = 0; y < H2; y++) {
                float sum = 0;
                for (int x = -br; x <= br; x++) sum += m[y * W2 + std::min(std::max(x, 0), W2 - 1)];
                for (int x = 0; x < W2; x++) {
                    tmp[y * W2 + x] = sum / (2 * br + 1);
                    sum += m[y * W2 + std::min(x + br + 1, W2 - 1)] - m[y * W2 + std::max(x - br, 0)];
                }
            }
            for (int x = 0; x < W2; x++) {
                float sum = 0;
                for (int y = -br; y <= br; y++) sum += tmp[std::min(std::max(y, 0), H2 - 1) * W2 + x];
                for (int y = 0; y < H2; y++) {
                    m[y * W2 + x] = sum / (2 * br + 1);
                    sum += tmp[std::min(y + br + 1, H2 - 1) * W2 + x] - tmp[std::max(y - br, 0) * W2 + x];
                }
            }
        }
        for (int i = 0; i < W2 * H2; i++) acc[i] = 1 - (1 - acc[i]) * (1 - m[i] * L[li].a);
    }
    std::vector<Uint32> px(W2 * H2);
    for (int y = 0; y < H2; y++)
        for (int x = 0; x < W2; x++) {
            float al = acc[y * W2 + x] * (1 - inside(x + 0.5f, y + 0.5f, 0, 0));
            px[y * W2 + x] = (Uint32)std::min(255.0f, al * 255 + 0.5f) << 24;  // ARGB 검정
        }
    SDL_Texture *t = SDL_CreateTexture(a.r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W2, H2);
    if (t) {
        SDL_UpdateTexture(t, nullptr, px.data(), W2 * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    gShadowTex[key] = t;
    return t;
}

static void DrawFit(App &a, SDL_Texture *t, int x, int y, int w, int h, int fit, int align = 1, int valign = 1) {
    AlphaMod(t, true);
    DrawFitRaw(a, t, x, y, w, h, fit, align, valign);
    AlphaMod(t, false);
}

// 화면에 보일 카테고리 이름: layout.txt 의 [names] (카테고리 이름 → shortname → 롬 폴더 순), 없으면 원래 이름
static std::string CatName(const Collection &c) {
    const auto &names = gTheme.layout.names;
    if (!names.empty()) {
        auto it = names.find(LowerAscii(c.name));
        if (it == names.end() && !c.shortName.empty()) it = names.find(LowerAscii(c.shortName));
        if (it == names.end() && c.folders.size() == 1) it = names.find(LowerAscii(c.folders[0]));
        // 앱 즐겨찾기: 스위치판 테마가 "홈브루 즐겨찾기" 에 붙여 둔 이름도 그대로 쓴다
        if (it == names.end() && c.virt && c.shortName == "hbfav") it = names.find("홈브루 즐겨찾기");
        if (it != names.end()) return it->second;
    }
    if (c.virt && c.shortName == "hbfav" && !StringOverride(c.name.c_str()))
        if (const char *ov = StringOverride("홈브루 즐겨찾기")) return ov;
    return T(c.name);
}

struct DrawCtx {
    bool games = false;
    const Collection *col = nullptr;  // 커서가 있는(또는 열린) 카테고리
    const Game *game = nullptr;       // 선택된 게임 (게임 화면)
    int index = 0, count = 0;         // 목록의 선택 위치(1부터) / 전체
    std::string hint;
    // 목록 칸 안 요소를 그릴 때: 그 칸의 항목 (col/game 은 그 항목으로 바뀜)
    bool item = false, itemSel = false;
    int itemIdx = 0, itemCount = 0;
    const Collection *screenCol = nullptr;  // 칸 그리기 전의 col (게임 화면의 열린 카테고리)
};

static std::string GameLongTitle(const Game &g) {
    // 롬 모음에 따라 developer 칸에 긴 제목을 적어 두기도 한다 (목록 제목으로 시작하면 긴 제목으로 보고 그것을 표시)
    bool devIsTitle = !g.developer.empty() && g.developer.rfind(g.title, 0) == 0;
    return devIsTitle ? g.developer : g.title;
}

static std::string GameMeta(const Game &g) {
    bool devIsTitle = !g.developer.empty() && g.developer.rfind(g.title, 0) == 0;
    std::string meta;
    if (!g.developer.empty() && !devIsTitle) meta += g.developer;
    if (!g.release.empty()) meta += (meta.empty() ? "" : " · ") + g.release.substr(0, 4);
    if (!g.players.empty()) meta += (meta.empty() ? "" : " · ") + Fmt(T("%s인"), g.players.c_str());
    return meta;
}

static std::string GameDescription(App &a, const Game &g) {
    if (g.description.empty() || SDL_GetTicks() - a.selChanged <= 120) return "";
    // 너무 긴 설명은 잘라 둔다 (UTF-8 글자 중간에서 자르지 않게)
    size_t cut = std::min<size_t>(g.description.size(), 3000);
    while (cut < g.description.size() && cut > 0 && ((unsigned char)g.description[cut] & 0xC0) == 0x80) cut--;
    return g.description.substr(0, cut);
}

// 자리표 하나의 값. 모르는 이름이면 false
static bool PlaceValue(App &a, const std::string &k, const DrawCtx &c, std::string &v) {
    const Game *g = c.game;
    v.clear();
    if (k == "app") v = "Joy Launcher";
    else if (k == "version") v = CurrentVersion();
    else if (k == "applet") v = "";  // 스위치판의 애플릿 모드 표시 자리 (안드로이드에는 없음: 늘 빈 값)
    else if (k == "hint") v = c.hint;
    else if (k == "clock") {
        time_t now = time(nullptr);
        char buf[16];
        strftime(buf, sizeof(buf), "%H:%M", localtime(&now));
        v = buf;
    }
    else if (k == "date") {
        time_t now = time(nullptr);
        char buf[16];
        strftime(buf, sizeof(buf), "%Y-%m-%d", localtime(&now));
        v = buf;
    }
    else if (k == "category") v = c.col ? CatName(*c.col) : "";
    else if (k == "games") v = c.col ? std::to_string(c.col->games.size()) : "";
    else if (k == "index") v = std::to_string(c.index);
    else if (k == "count") v = std::to_string(c.count);
    else if (k == "category_index") v = std::to_string((c.games ? a.col : a.catSel) + 1);
    else if (k == "category_count") v = std::to_string(a.cols.size());
    else if (k == "title") v = g ? g->title : "";
    else if (k == "longtitle") v = g ? GameLongTitle(*g) : "";
    else if (k == "developer") v = g ? g->developer : "";
    else if (k == "release") v = g ? g->release : "";
    else if (k == "year") v = g ? g->release.substr(0, std::min<size_t>(4, g->release.size())) : "";
    else if (k == "players") v = g ? g->players : "";
    else if (k == "genre") v = g ? g->genre : "";
    else if (k == "meta") v = g ? GameMeta(*g) : "";
    else if (k == "description") v = g ? GameDescription(a, *g) : "";
    else if (k == "file") {  // 롬 파일 이름 (확장자 뺌)
        if (g) {
            size_t sl = g->file.find_last_of('/'), dot = g->file.find_last_of('.');
            v = g->file.substr(sl == std::string::npos ? 0 : sl + 1);
            if (dot != std::string::npos && dot > sl + 1) v = g->file.substr(sl + 1, dot - sl - 1);
        }
    }
    // 칸 안 요소용 (칸이 아니면 선택된 항목 기준)
    else if (k == "name") v = c.item ? (c.games ? (g ? g->title : "") : (c.col ? CatName(*c.col) : "")) : (c.games ? (g ? g->title : "") : (c.col ? CatName(*c.col) : ""));
    else if (k == "short") v = c.col ? (!c.col->shortName.empty() ? c.col->shortName : c.col->folders.size() == 1 ? c.col->folders[0] : "") : "";
    else if (k == "system") {  // ES-DE 기종 이름 (모르면 shortname·폴더 이름)
        if (c.col) {
            for (const std::string &n : {c.col->name, c.col->shortName, c.col->folders.empty() ? std::string() : c.col->folders[0]}) {
                v = EsdeSystemName(LowerAscii(n));
                if (!v.empty()) break;
            }
            if (v.empty()) v = c.col->shortName.empty() && !c.col->folders.empty() ? c.col->folders[0] : c.col->shortName;
        }
    }
    else if (k == "maker" || k == "system_year" || k == "system_full") {  // 기종 정보 (v2.0.1, 모르면 빈 값)
        if (c.col) {
            const EsdeInfo *in = nullptr;
            for (const std::string &n : {c.col->name, c.col->shortName, c.col->folders.empty() ? std::string() : c.col->folders[0]})
                if (!in) in = EsdeSystemInfo(EsdeSystemName(LowerAscii(n)));
            if (in) v = k == "system_year" ? in->year : k == "system_full" ? in->full : CurrentLang() == Lang::En ? in->makerEn : in->makerKo;
        }
    }
    else if (k == "num") v = std::to_string(c.item ? c.itemIdx + 1 : c.index);
    else if (k == "num_desc") v = std::to_string(c.item ? c.itemCount - c.itemIdx : c.count - c.index + 1);
    else if (k == "selected") v = c.item ? (c.itemSel ? "1" : "") : "1";
    else if (k == "fav") v = g && (gFavSet.count(g->file) || (c.col && c.col->shortName == "hbfav")) ? "★" : "";
    else if (k == "playcount") {
        auto it = g ? gPlay.find(g->file) : gPlay.end();
        v = std::to_string(it == gPlay.end() ? 0 : it->second.count);
    }
    else if (k == "lastplayed") {
        auto it = g ? gPlay.find(g->file) : gPlay.end();
        if (it != gPlay.end() && it->second.last > 0) {
            time_t t = (time_t)it->second.last;
            char buf[16];
            strftime(buf, sizeof(buf), "%Y-%m-%d", localtime(&t));
            v = buf;
        }
    }
    else if (k == "screen") v = c.games ? "games" : "categories";
    else if (k == "view") v = a.view == 1 ? "fav" : a.view == 2 ? "recent" : "all";
    else if (k == "view_name") v = c.games ? ViewName(a.view) : "";
    else if (k == "view_label") v = c.games ? ViewLabel(a.view) : "";
    else if (k == "view_count") v = c.games && c.col ? std::to_string(c.col->games.size()) : "";
    else return false;
    return true;
}

// 조건 값: 비었거나 "0" 이면 거짓
static bool Truthy(const std::string &v) { return !v.empty() && v != "0"; }

// 글자 틀의 {자리표} 채우기. 모르는 자리표는 그대로 둔다.
//   {이름}                       값
//   {이름1,이름2,이름3| · }       비지 않은 값만 « · » 로 이어 붙임
//   {이름?참일 때:거짓일 때}       값이 있으면(0 아님) 앞, 없으면 뒤. {이름=값?…:…} 은 값이 같은지
static std::string Expand(App &a, const std::string &tpl, const DrawCtx &c) {
    if (tpl.find('{') == std::string::npos) return tpl;
    std::string out;
    for (size_t i = 0; i < tpl.size();) {
        size_t close = tpl[i] == '{' ? tpl.find('}', i) : std::string::npos;
        if (close == std::string::npos) { out += tpl[i++]; continue; }
        std::string k = tpl.substr(i + 1, close - i - 1), v;
        bool known = true;
        size_t q = k.find('?'), bar = k.find('|');
        if (q != std::string::npos) {
            std::string cond = k.substr(0, q), rest = k.substr(q + 1), want;
            size_t colon = rest.find(':');
            std::string yes = rest.substr(0, colon), no = colon == std::string::npos ? "" : rest.substr(colon + 1);
            size_t eq = cond.find('=');
            if (eq != std::string::npos) { want = cond.substr(eq + 1); cond = cond.substr(0, eq); }
            std::string cv;
            known = PlaceValue(a, cond, c, cv);
            if (known) v = (eq != std::string::npos ? cv == want : Truthy(cv)) ? yes : no;
        } else if (bar != std::string::npos) {
            std::string sep = k.substr(bar + 1), part;
            std::stringstream ks(k.substr(0, bar));
            while (known && std::getline(ks, part, ',')) {
                std::string pv;
                known = PlaceValue(a, part, c, pv);
                if (!pv.empty()) v += (v.empty() ? "" : sep) + pv;
            }
        } else {
            known = PlaceValue(a, k, c, v);
        }
        if (known) out += v;
        else out += tpl.substr(i, close - i + 1);
        i = close + 1;
    }
    // 자리표가 모두 비어 글자가 공백뿐이면 그리지 않는다
    if (out.find_first_not_of(" \t") == std::string::npos) return "";
    return out;
}

// visible_if / hidden_if
static bool ElemShown(App &a, const Elem &e, const DrawCtx &c) {
    if (!e.visible) return false;
    auto cond = [&](const std::string &t) { return Truthy(Expand(a, t.find('{') == std::string::npos ? "{" + t + "}" : t, c)); };
    if (!e.visibleIf.empty() && !cond(e.visibleIf)) return false;
    if (!e.hiddenIf.empty() && cond(e.hiddenIf)) return false;
    if (c.item && ((e.state == 1 && !c.itemSel) || (e.state == 2 && c.itemSel))) return false;
    return true;
}

// 그림이 바뀔 때 화면 밖으로 숨었다 나오는 움직임 (motion, v2.0.1). 두 화면에 같은 이름의 요소가 있으면 상태를 같이 씀.
// path 를 지금 보일 그림으로 바꾸고, 숨은 정도(0 제자리 ~ 1 화면 밖)를 돌려줌
static float MotionStep(App &a, const Elem &e, std::string &path) {
    ImgMotion &m = gImgMotion[e.name];
    Uint32 now = SDL_GetTicks();
    float dt = std::min((float)(now - m.last), 50.0f);
    m.last = now;
    if (!AnimOn() || e.motionMs <= 0) {
        m.cur = path;
        m.p = 0;
        m.init = true;
        return 0;
    }
    if (!m.init) { m.cur = path; m.init = true; }
    if (m.cur.empty() && !path.empty()) { m.cur = path; m.p = 1; }  // 그림 없던 자리: 나갈 것이 없으니 바로 들어옴
    float d = dt / e.motionMs;
    if (m.cur != path) {
        m.p = std::min(1.0f, m.p + d);
        if (m.p >= 1 && now - a.selChanged >= 120) m.cur = path;  // 빠르게 넘기는 동안은 숨어 있다가 멈춘 기종만 나옴
    } else {
        m.p = std::max(0.0f, m.p - d);
    }
    path = m.cur;
    return m.p * m.p;  // 나갈 때 점점 빠르게, 나올 때 점점 느리게
}

static void DrawElemImage(App &a, const Elem &e, const DrawCtx &c) {
    if (e.source == "background") {
        // 카테고리(플랫폼)별 배경. 그 카테고리 배경이 없으면 fallback 그림, 그것도 없으면 배경 없이
        std::string bg = ThemeFind(gTheme.bg, c.col, "backgrounds");
        if (bg.empty()) bg = ThemeFile(e.fallback);
        SDL_Texture *t = nullptr;
        if (!bg.empty()) {
            t = a.backs.Find(bg);
            // 빠르게 넘길 때는 디스크에서 읽지 않고 직전 배경 유지
            if (!t && SDL_GetTicks() - a.selChanged > 150) t = a.backs.Load(bg);
            if (t) a.lastBack = bg;
            else if (!a.lastBack.empty()) t = a.backs.Find(a.lastBack);
        } else {
            a.lastBack.clear();
        }
        // 배경이 바뀌면 직전 배경 위로 천천히 (bg_fade_ms)
        static std::string shown, prev;
        static Uint32 at = 0;
        int fms = AnimOn() ? gTheme.layout.bgFadeMs : 0;
        std::string now = t ? a.lastBack : "";
        if (fms > 0 && now != shown) { prev = shown; shown = now; at = SDL_GetTicks(); }
        SDL_Texture *pt = fms > 0 && !prev.empty() && SDL_GetTicks() - at < (Uint32)fms ? a.backs.Find(prev) : nullptr;
        if (pt && t) {
            DrawFit(a, pt, e.x, e.y, e.w, e.h, e.fit);
            Uint8 k = (Uint8)(255 * Ease((SDL_GetTicks() - at) / (float)fms));
            SDL_SetTextureAlphaMod(t, k);
            DrawFit(a, t, e.x, e.y, e.w, e.h, e.fit);
            SDL_SetTextureAlphaMod(t, 255);
        } else if (t) {
            DrawFit(a, t, e.x, e.y, e.w, e.h, e.fit);
        }
        if (t) {
            int dim = e.dim >= 0 ? e.dim : gTheme.dim;
            if (dim > 0) Fill(a, e.x, e.y, e.w, e.h, {0, 0, 0, (Uint8)dim});
        }
        gBackDrawn = t != nullptr;
        return;
    }
    std::string path;
    bool gameImg = false;
    if (e.source == "logo") path = c.col ? ThemeFind(gTheme.logo, c.col, "logos") : "";
    else if (e.source == "icon") path = c.col ? ThemeFind(ThemeFolder(e.folder.empty() ? "icons" : e.folder), c.col, e.folder.empty() ? "icons" : e.folder.c_str()) : "";
    else if (e.source == "boxart") { path = c.game ? c.game->boxart : ""; gameImg = true; }
    else if (e.source == "screenshot") { path = c.game ? c.game->screenshot : ""; gameImg = true; }
    else path = ThemeFile(e.file);
    // 화면 사진 자리: 고른 게임의 미리보기 영상이 재생 중이면 영상을 (vk = 나타나는 정도)
    float vk = 1.0f;
    bool videoFirst = false;
    SDL_Texture *vid = e.source == "screenshot" ? GameVideo(a, c.game, vk, videoFirst) : nullptr;
    (void)videoFirst;  // 영상을 읽는 동안은 사진(없으면 fallback 그림), 영상이 나오면 겹치며 바뀜
    if (path.empty()) { path = ThemeFile(e.fallback); gameImg = false; }
    // motion: 그림이 바뀔 때 화면 밖으로 숨었다 나옴 (게임 그림·영상은 대상 아님)
    int ox = 0, oy = 0;
    if (e.motion && !c.item && !gameImg && !vid && e.w > 0 && e.h > 0) {
        float k = MotionStep(a, e, path);
        if (e.motion == 1) ox = -(int)lroundf(k * (e.x + e.w));
        else if (e.motion == 2) ox = (int)lroundf(k * (W - e.x));
        else if (e.motion == 3) oy = -(int)lroundf(k * (e.y + e.h));
        else oy = (int)lroundf(k * (H - e.y));
        if (k >= 1) return;
    }
    if (path.empty() && !vid) return;
    SDL_Texture *t = nullptr;
    if (vid && vk >= 1.0f) {
        // 영상이 다 나타났으면 사진은 그리지 않음
    } else if (path.empty()) {
    } else if (gameImg) {
        // 이동이 잠시 멈춘 뒤에만 디스크에서 읽고, 캐시에 있으면 바로 표시
        t = a.images.Find(path);
        if (!t && SDL_GetTicks() - a.selChanged > 120) t = a.images.Load(path);
    } else {
        t = Thumb(a, path, e.w, e.h, e.fit != 0, true);
    }
    if (!t && !vid) return;
    auto put = [&](SDL_Texture *x, float k) {
        int al = (int)(e.alpha * k);
        if (al < 255) {
            if (k < 1.0f) SDL_SetTextureBlendMode(x, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(x, (Uint8)std::max(0, al));
        }
        if (e.hasTint) {
            SDL_Color tc = LC(e.tint);
            SDL_SetTextureColorMod(x, tc.r, tc.g, tc.b);
        }
        DrawFit(a, x, e.x + ox, e.y + oy, e.w, e.h, e.fit, e.align, e.valign);
        if (al < 255) SDL_SetTextureAlphaMod(x, 255);
        if (e.hasTint) SDL_SetTextureColorMod(x, 255, 255, 255);
    };
    // 겹쳐 바뀔 때 아래 사진은 불투명 그대로 (둘 다 반투명이면 테마 배경색이 비쳐 영상이 뿌옇게 보임)
    if (t) put(t, 1.0f);
    if (vid) put(vid, vk);
    if (e.dim > 0) Fill(a, e.x + ox, e.y + oy, e.w, e.h, {0, 0, 0, (Uint8)e.dim});
}

// 테마의 글이 누를 수 있는 도움말인지: {hint}, 또는 버튼 이름이 적혀 있고 게임·카테고리 이름이 끼어들지 않는 글
static bool ThemeHint(const std::string &t) {
    if (t.find("{hint}") != std::string::npos) return true;
    if (t.find('[') == std::string::npos) return false;
    for (const char *k : {"title", "{name", "{desc", "{category", "{developer", "{file", "{short", "{system", "{genre"})
        if (t.find(k) != std::string::npos) return false;
    return true;
}

static void DrawElemText(App &a, const Elem &e, const DrawCtx &c) {
    if (e.logo && c.col) {
        std::string logo = ThemeFind(gTheme.logo, c.col, "logos");
        SDL_Texture *lt = logo.empty() ? nullptr : a.images.Load(logo);
        if (lt) { DrawImage(a, lt, e.lx, e.ly, e.lw, e.lh); return; }
    }
    // [strings] 에 글 전체가 있으면 바꾼 말로 (영어 화면용 [strings.en] 으로 테마 글자 번역)
    const char *ov = StringOverride(e.text.c_str());
    std::string s = Expand(a, PadHint(FixX(ov ? std::string(ov) : e.text)), c);  // X 이름은 테마 글에서만 (게임 이름 등 자리표 값은 그대로)
    if (s.empty()) return;
    // 터치: 테마 글에 적힌 버튼("[A]")과 {hint} 는 누를 수 있게. 자리표로 들어온 게임 이름 등은 아님
    HintScope touch(!c.item && ThemeHint(e.text));
    TTF_Font *f = FontFor(e.bold, e.size, s);
    if (!f) return;
    SDL_Color col = c.item && c.itemSel && e.hasSelColor ? LC(e.selColor) : LC(e.color);
    if (e.wrap && e.w > 0) {
        DrawText(a, f, s, e.x, e.y, col, e.w, 0, e.w, e.h, e.scroll ? kScrollDesc : 0);
        return;
    }
    int ax = e.x + (e.align == 1 ? e.w / 2 : e.align == 2 ? e.w : 0), y = e.y;
    if (e.h > 0 && e.valign) {
        int th = FontH(f);
        y += e.valign == 1 ? (e.h - th) / 2 : e.h - th;
    }
    // 폭을 정하지 않은 한 줄 글자(도움말 등)가 화면 밖으로 넘치면 글자를 줄여 맞춤 (좁은 화면비: 4:3·1:1)
    if (e.w == 0) {
        int avail = e.align == 1 ? 2 * (std::min(ax, W - ax) - 80) : e.align == 2 ? ax - 8 : W - ax - 8;  // 가운데: 양옆 80 은 번호 등 자리
        bool btn = s.find('[') != std::string::npos && ButtonIconsOn();
        int fh0 = FontH(f);
        for (int sz = e.size; avail > 40 && sz >= std::max(10, e.size * 3 / 5); sz--) {
            TTF_Font *ff = sz == e.size ? f : FontFor(e.bold, sz, s);
            if (!ff) break;
            int yy = y + (fh0 - FontH(ff)) / 2;
            if (btn) {
                if (DrawTextButtons(a, ff, s, ax, yy, col, avail, e.align)) return;
                continue;
            }
            int tw = 0;
            TTF_SizeUTF8(ff, s.c_str(), &tw, nullptr);
            if (FromPx(tw) <= avail) {
                DrawText(a, ff, s, ax, yy, col, 0, e.align, 0, 0, e.scroll ? kScroll : 0);
                return;
            }
        }
    }
    DrawText(a, f, s, ax, y, col, e.w, e.align, 0, 0, e.scroll ? kScroll : 0);
}

// 목록의 열·줄 수
static void ListGeom(const Elem &e, int &cols, int &rows) {
    if (e.style == 2) {  // 캐러셀: 선택이 늘 가운데 (맨 위 항목 = 선택)
        cols = rows = 1;
        return;
    }
    if (e.style == 1) {
        cols = std::max(1, e.columns);
        int cw = std::max(1, (e.w - e.gapX * (cols - 1)) / cols);
        rows = e.rows > 0 ? e.rows : std::max(1, (e.h + e.gapY) / (cw + e.gapY));  // 줄 수를 안 정했으면 정사각형 칸으로
    } else {
        cols = 1;
        rows = e.rows > 0 ? e.rows : std::max(1, (int)(e.h / std::max(1.0f, e.rowH) + 0.01f));
    }
}

// 카테고리·게임 화면의 목록 모양 (목록 요소가 없으면 기본 13줄)
static void ScreenGeom(bool games, int &cols, int &rows) {
    const Elem *l = (games ? gTheme.layout.games : gTheme.layout.categories).List();
    if (!l) { cols = 1; rows = kRows; return; }
    ListGeom(*l, cols, rows);
}

static void DrawElem(App &a, const Elem &e, const DrawCtx &c);
static std::map<std::string, SDL_Rect> gBounds;  // 테마 빌더: "화면.요소" -> 그린 자리

// 목록 칸(줄) 안 요소: rc = 칸 자리, sc = 선택 확대 배율, before = z 가 음수인 것(칸 내용 아래)만
static void DrawCellChildren(App &a, const Elem &e, const DrawCtx &c, int idx, int n, bool s, SDL_Rect rc, float sc, bool before) {
    for (const Elem &ch : e.children) {
        if ((ch.z < 0) != before || ch.type == ElemType::List || ch.type == ElemType::Preview) continue;
        DrawCtx ic = c;
        ic.item = true;
        ic.itemSel = s;
        ic.itemIdx = idx;
        ic.itemCount = n;
        ic.screenCol = c.col;
        if (c.games) ic.game = &c.col->games[idx];
        else { ic.col = &a.cols[idx]; ic.game = nullptr; }
        if (!ElemShown(a, ch, ic)) continue;
        Elem ce = ch;
        auto px = [&](int v) { return (int)(v * sc); };
        // 칸 기준 자리. 폭이 0 이하면 칸 오른쪽 끝까지(음수는 그만큼 덜), 높이도 같음 (글자는 높이 0 = 한 줄)
        ce.x = rc.x + px(ch.x);
        ce.y = rc.y + px(ch.y);
        ce.w = ch.w > 0 ? px(ch.w) : rc.w - px(ch.x) + px(ch.w);
        ce.h = ch.h > 0 ? px(ch.h) : (ch.type == ElemType::Text && ch.h == 0) ? 0 : rc.h - px(ch.y) + px(ch.h);
        ce.lx = rc.x + px(ch.lx); ce.ly = rc.y + px(ch.ly); ce.lw = px(ch.lw); ce.lh = px(ch.lh);
        if (sc != 1.0f) ce.size = std::max(6, px(ch.size));
        ce.hasRect = true;
        SDL_Rect outer = gDrawBox;
        if (gTrackBox && s) gDrawBox = {0, 0, 0, 0};
        DrawElem(a, ce, ic);
        if (gTrackBox && s) {
            SDL_Rect b = gDrawBox, u;
            if (ce.w > 0 && ce.h > 0) { SDL_Rect r = {ce.x, ce.y, ce.w, ce.h}; if (b.w > 0) { SDL_UnionRect(&b, &r, &u); b = u; } else b = r; }
            gBounds[(c.games ? "games." : "categories.") + e.name + "." + ch.name] = b;
            gDrawBox = outer;
            TrackBox(b);
        }
    }
}

// 목록 움직임 상태 (화면.요소 마다): 스크롤 위치·선택 위치를 시간에 따라 부드럽게
struct ListAnim {
    int sel = -1, prev = -1;
    float vPos = 0, vSel = 0;  // spring 속도
    Uint32 at = 0, last = 0;
    float pos = 0, selPos = 0;
    bool init = false;
    int id = -2;
};
static std::map<std::string, ListAnim> gListAnim;
// 움직임 곡선: 0 smooth / 1 spring (v1.6.3)
static int EaseOf(const Elem &e) { return e.ease >= 0 ? e.ease : gTheme.layout.ease; }
// spring: 감쇠 진동 (감쇠비 0.55 → 목표를 약 10% 지나쳤다 돌아옴), ms 안에 거의 멈춤
static float SpringStep(float cur, float &vel, float target, float dt, int ms) {
    if (ms <= 0) { vel = 0; return target; }
    const float zeta = 0.55f;
    float w = 4.0f / (zeta * (ms / 1000.0f));  // 고유 진동수 (정착 시간 ≈ ms)
    float left = std::min(dt, 100.0f) / 1000.0f;
    while (left > 0) {  // 큰 프레임 간격에서도 안정되게 4 ms 씩
        float h = std::min(left, 0.004f);
        float acc = -2 * zeta * w * vel - w * w * (cur - target);
        vel += acc * h;
        cur += vel * h;
        left -= h;
    }
    if (fabsf(target - cur) < 0.002f && fabsf(vel) < 0.01f) { vel = 0; return target; }
    return cur;
}
static int AnimMs(const Elem &e) {
    if (!AnimOn()) return 0;
    return e.animMs >= 0 ? e.animMs : gTheme.layout.animMs;
}
// id: 목록이 바뀌면(다른 카테고리·보기) 움직임 없이 새로 시작
// hard: 손가락으로 넘기는 중 — 부드럽게 따라가지 않고 그 자리에 바로
static ListAnim &AnimFor(const std::string &key, int id, int sel, float target, int ms, int ease = 0, bool hard = false) {
    ListAnim &st = gListAnim[key];
    Uint32 now = SDL_GetTicks();
    if (!st.init || st.id != id) {
        st = ListAnim();
        st.init = true;
        st.id = id;
        st.sel = sel;
        st.pos = target;
        st.selPos = (float)sel;
        st.last = now;
        st.at = now - 100000;
        return st;
    }
    if (sel != st.sel) {
        st.prev = st.sel;
        st.sel = sel;
        st.at = now;
    }
    float dt = (float)(now - st.last);
    st.last = now;
    if (hard) {
        st.pos = target;
        st.vPos = 0;
        st.selPos = Approach(st.selPos, (float)sel, dt, ms);
    } else if (ease == 1) {
        st.pos = SpringStep(st.pos, st.vPos, target, dt, ms);
        st.selPos = SpringStep(st.selPos, st.vSel, (float)sel, dt, ms);
    } else {
        st.pos = Approach(st.pos, target, dt, ms);
        st.selPos = Approach(st.selPos, (float)sel, dt, ms);
    }
    return st;
}

static void DrawElemList(App &a, const Elem &e, const DrawCtx &c) {
    int cols, rows;
    ListGeom(e, cols, rows);
    int n = c.games ? (c.col ? (int)c.col->games.size() : 0) : (int)a.cols.size();
    int top = c.games ? a.top : a.catTop, sel = c.games ? a.sel : a.catSel;
    SDL_Color colN = LC(e.color), colS = LC(e.selColor);
    if (gTheme.layout.contrast) {  // 글자가 아는 바탕색(선택 막대·칸 바탕색) 위에서 읽히게 (v1.6.3, [theme] contrast = off 로 끔)
        if (e.style == 0) {
            SDL_Color sb = LC(e.selection);
            if (e.selector.empty() && sb.a >= 160) colS = ReadableOn(colS, sb);
        } else if (e.hasCardColor) {
            SDL_Color cb = LC(e.cardColor);
            if (cb.a >= 160) { colN = ReadableOn(colN, cb); colS = ReadableOn(colS, cb); }
        }
    }
    int ms = AnimMs(e);
    std::string akey = (c.games ? "g." : "c.") + e.name;
    int listId = c.games ? a.col * 4 + a.view : -1;
    auto starred = [&](int idx) {
        return c.games && (((!c.col->virt || c.col->shortName == kSearchCat) && gFavSet.count(c.col->games[idx].file)) || c.col->shortName == "hbfav");
    };
    // 터치: 손가락으로 넘기는 중이면 tpos = 화면 가운데에 올 줄 (소수). 목록 하나(첫 목록)만 넘길 수 있음
    HintScope noHint(false);
    std::string tkey = akey + "#" + std::to_string(listId) + "#" + std::to_string(n);
    float tpos = 0;
    bool touching = TouchScrolling(tkey, tpos);
    // 손을 뗀 뒤: 고른 줄이 보이는 동안 넘긴 자리 그대로. want = 원래 맨 윗줄, lines·vis = 전체·보이는 줄 수
    auto heldTop = [&](int want, int selLine, int lines, int vis) {
        float h = 0;
        if (!TouchHeld(tkey, h)) return (float)want;
        int t = std::max(0, std::min((int)lroundf(h) - vis / 2, lines - vis));
        return selLine >= t && selLine < t + vis ? (float)t : (float)want;
    };
    auto touchList = [&](bool horizontal, float linePx, int perLine, float center, int cursorRows = 0) {
        TouchList l;
        l.key = tkey;
        l.horizontal = horizontal;
        l.linePx = linePx;
        l.perLine = perLine;
        l.n = n;
        l.center = center;
        l.sel = c.games ? &a.sel : &a.catSel;
        l.cursorRows = cursorRows;
        l.main = true;
        TouchSetList(l);
    };
    SDL_Rect touchClip = {0, 0, W, H};  // 누를 수 있는 범위 (목록 자리 밖으로 잘린 칸은 빼려고)
    auto touchItem = [&](int idx, SDL_Rect rc) {
        SDL_Rect k;
        if (SDL_IntersectRect(&rc, &touchClip, &k)) TouchAddItem(idx, k);
    };
    if (e.style == 0) {
        float ltop = touching ? std::max(0.0f, std::min(tpos - rows / 2, (float)std::max(0, n - rows))) : heldTop(top, sel, n, rows);
        ListAnim &st = AnimFor(akey, listId, sel, ltop, ms, EaseOf(e), touching);
        touchList(false, e.rowH, 1, st.pos + rows / 2, c.games ? rows : 0);  // 게임 목록: 선택 막대가 움직임
        float view = st.pos;
        bool frac = fabsf(view - roundf(view)) > 0.001f;
        if (frac) {
            SDL_Rect clip = {e.x, e.y, e.w, (int)(rows * e.rowH + 0.5f)};
            SDL_RenderSetClipRect(a.r, &clip);
        }
        // 움직이는 선택 막대 (선택 위치를 따라 미끄러짐)
        bool slideBar = ms > 0 && fabsf(st.selPos - sel) > 0.002f;
        if (slideBar) {
            int ry = e.y + (int)lroundf((st.selPos - view) * e.rowH), rh = (int)(e.rowH + 0.5f);
            SDL_Texture *stx = e.selector.empty() ? nullptr : Thumb(a, ThemeFile(e.selector), e.w, (int)e.rowH, true, true);
            int g = e.selectorGrow;
            if (stx) DrawFit(a, stx, e.x - g, ry - g, e.w + g * 2, rh + g * 2, 2);
            else Fill(a, e.x, ry, e.w, rh, LC(e.selection));
        }
        bool showCount = e.count && !c.games;
        bool themeFont = !(e.bold ? gFonts.bold : gFonts.reg).empty();
        int first = (int)floorf(view + 0.0005f);
        for (int i = 0; i < rows + (frac ? 1 : 0); i++) {
            int idx = first + i;
            if (idx < 0 || idx >= n) continue;
            float rel = idx - view;
            int ry = e.y + (int)floorf(rel * e.rowH + 0.5f), rh = e.y + (int)floorf((rel + 1) * e.rowH + 0.5f) - ry;
            bool s = idx == sel;
            if (s && !slideBar) {
                SDL_Texture *stx = e.selector.empty() ? nullptr : Thumb(a, ThemeFile(e.selector), e.w, (int)e.rowH, true, true);
                int g = e.selectorGrow;
                if (stx) DrawFit(a, stx, e.x - g, ry - g, e.w + g * 2, rh + g * 2, 2);
                else Fill(a, e.x, ry, e.w, rh, LC(e.selection));
            }
            SDL_Rect rowRc = {e.x, ry, e.w, rh};
            touchItem(idx, rowRc);
            if (!e.children.empty()) DrawCellChildren(a, e, c, idx, n, s, rowRc, 1.0f, true);
            if (e.label == 2) {  // label = off: 제목을 그리지 않음 (칸 안 요소로 직접 배치)
                if (!e.children.empty()) DrawCellChildren(a, e, c, idx, n, s, rowRc, 1.0f, false);
                continue;
            }
            std::string label = c.games ? c.col->games[idx].title : CatName(a.cols[idx]);
            int maxW = e.w - e.textX - (showCount ? 148 : 18), dx = 0;
            if (starred(idx)) {
                if (!themeFont) {
                    label = "★ " + label;
                } else {  // 테마 글꼴에 ★ 이 없어도 제목은 테마 글꼴로: 별만 따로 그린다
                    TTF_Font *sf = FontFor(e.bold, e.size, "★ ");
                    int sw = 0;
                    if (sf && e.align == 0) {
                        TTF_SizeUTF8(sf, "★ ", &sw, nullptr);
                        sw = FromPx(sw);
                        int sy = e.textY >= 0 ? e.textY : (rh - FontH(sf)) / 2;
                        DrawText(a, sf, "★ ", e.x + e.textX, ry + sy, s ? colS : colN);
                        dx = sw;
                    } else {
                        label = "★ " + label;
                    }
                }
            }
            TTF_Font *f = FontFor(e.bold, e.size, label);
            if (!f) continue;
            int ty = e.textY >= 0 ? e.textY : (rh - FontH(f)) / 2;
            int tx = e.align == 1 ? e.x + e.w / 2 : e.align == 2 ? e.x + e.w - e.textX : e.x + e.textX + dx;
            DrawText(a, f, label, tx, ry + ty, s ? colS : colN, maxW - dx, e.align, 0, 0, s ? kScroll : 0);
            if (showCount) {
                char num[32];
                snprintf(num, sizeof(num), "%d", (int)a.cols[idx].games.size());
                if (TTF_Font *fc = FontFor(false, e.countSize, num)) {
                    int cy = e.countY >= 0 ? e.countY : (rh - FontH(fc)) / 2;
                    DrawText(a, fc, num, e.x + e.w - e.countX, ry + cy, LC(e.countColor), 0, 2);
                }
            }
            if (!e.children.empty()) DrawCellChildren(a, e, c, idx, n, s, rowRc, 1.0f, false);
        }
        if (frac) SDL_RenderSetClipRect(a.r, nullptr);
        int len = std::min(e.h, (int)(rows * e.rowH + 0.5f));
        if (len <= 0) len = (int)(rows * e.rowH + 0.5f);
        ElemScrollbar(a, e, n > rows, true, len, view, (float)rows, n);
        return;
    }
    // 격자·캐러셀 칸
    bool carousel = e.style == 2;
    int cw, ch;
    if (carousel) {
        bool hz = e.direction == 0;
        cw = e.itemW > 0 ? e.itemW : hz ? (int)(e.h / std::max(1.0f, e.centerScale)) : (int)(e.w / std::max(1.0f, e.centerScale));
        ch = e.itemH > 0 ? e.itemH : hz ? (int)(e.h / std::max(1.0f, e.centerScale)) : std::max(8, cw / 3);
    } else {
        bool fc = e.flow == 1;  // 옆으로 넘기는 격자: peek 은 오른쪽
        cw = std::max(1, fc ? (int)((e.w - e.gapX * (cols - 1 + e.peek)) / (cols + e.peek)) : (e.w - e.gapX * (cols - 1)) / cols);
        ch = std::max(1, fc ? (e.h - e.gapY * (rows - 1)) / rows : (int)((e.h - e.gapY * (rows - 1 + e.peek)) / (rows + e.peek)));
    }
    std::string kind = e.image.empty() ? (c.games ? "boxart" : "icon") : e.image;
    float maxSc = carousel ? std::max(1.0f, std::max(e.centerScale, e.sideScale)) : 1.0f;
    int iw = std::max(1, cw - e.pad[0] - e.pad[2]), ih = std::max(1, ch - e.pad[1] - e.pad[3] - (e.label == 1 ? e.labelH : 0));
    int tw = (int)(iw * maxSc), th = (int)(ih * maxSc);  // 읽어 둘 그림 크기 (캐러셀은 가장 크게 보일 때 기준)
    auto cellPath = [&](int idx) -> std::string {
        if (c.games) return kind == "boxart" ? c.col->games[idx].boxart : kind == "screenshot" ? (c.col->games[idx].screenshot.empty() ? c.col->games[idx].boxart : c.col->games[idx].screenshot) : "";
        const Collection &cc = a.cols[idx];
        if (kind == "icon") return ThemeFind(ThemeFolder(e.folder.empty() ? "icons" : e.folder), &cc, e.folder.empty() ? "icons" : e.folder.c_str());
        if (kind == "logo") return ThemeFind(gTheme.logo, &cc, "logos");
        if (kind == "background") return ThemeFind(gTheme.bg, &cc, "backgrounds");
        if (kind == "boxart")
            for (const auto &g : cc.games)
                if (!g.boxart.empty()) return g.boxart;
        return "";
    };
    // base: 확대 전 칸 자리, sc: 확대 배율(가운데 기준), alpha: 흐리게
    auto cell = [&](int idx, bool s, SDL_Rect base, float sc, int alpha) {
        SDL_Rect rc = base;
        if (sc != 1.0f) {
            int nw = (int)(base.w * sc), nh = (int)(base.h * sc);
            rc = {base.x - (nw - base.w) / 2, base.y - (nh - base.h) / 2, nw, nh};
        }
        touchItem(idx, rc);
        int oldAlpha = gAlpha;
        gAlpha = gAlpha * alpha / 255;
        auto px = [&](int v) { return (int)(v * sc); };
        if (e.shadow) {
            int bw = std::max(1, cw - e.shadowInX * 2), bh = std::max(1, ch - e.shadowInY * 2), pad = 0;
            if (SDL_Texture *st = ShadowTex(a, bw, bh, e.shadowRadius, s, pad)) {
                float f = rc.w / (float)cw;
                SDL_Rect d = {rc.x + (int)((e.shadowInX - pad) * f), rc.y + (int)((e.shadowInY - pad) * f), (int)((bw + pad * 2) * f), (int)((bh + pad * 2) * f)};
                SDL_SetTextureAlphaMod(st, (Uint8)gAlpha);
                SDL_RenderCopy(a.r, st, nullptr, &d);
            }
        }
        if (s && e.selector.empty()) Fill(a, rc.x - 4, rc.y - 4, rc.w + 8, rc.h + 8, LC(e.selection));
        if (e.hasCardColor) Fill(a, rc.x, rc.y, rc.w, rc.h, LC(e.cardColor));
        if (!e.card.empty())
            if (SDL_Texture *ct = Thumb(a, ThemeFile(e.card), cw + e.cardGrow * 2, ch + e.cardGrow * 2, true, true)) {
                int g = px(e.cardGrow);
                DrawFit(a, ct, rc.x - g, rc.y - g, rc.w + g * 2, rc.h + g * 2, 2);
            }
        if (!e.children.empty()) DrawCellChildren(a, e, c, idx, n, s, rc, sc, true);
        std::string path = cellPath(idx), name;
        if (c.games) name = starred(idx) ? "★ " + c.col->games[idx].title : c.col->games[idx].title;
        else name = CatName(a.cols[idx]);
        SDL_Rect in = {rc.x + px(e.pad[0]), rc.y + px(e.pad[1]), rc.w - px(e.pad[0] + e.pad[2]), rc.h - px(e.pad[1] + e.pad[3])};
        int lh = e.label == 1 ? px(e.labelH) : 0;
        SDL_Texture *t = path.empty() ? nullptr : Thumb(a, path, carousel ? tw : iw, carousel ? th : ih, e.imageFit == 1, false);
        if (t && in.w > 0 && in.h - lh > 0) {
            DrawFit(a, t, in.x, in.y, in.w, in.h - lh, e.imageFit);
            if (kind == "boxart" || kind == "screenshot") ImageOutline(a, gLastFit);
        }
        if (e.label == 1 || (e.label == 0 && path.empty())) {
            int fs = carousel ? std::max(6, (int)(e.size * sc)) : e.size;
            if (TTF_Font *f = FontFor(e.bold, fs, name)) {
                int fh = FontH(f);
                int ty = e.label == 1 ? in.y + in.h - lh + (lh - fh) / 2 : in.y + (in.h - fh) / 2;
                DrawText(a, f, name, in.x + in.w / 2, ty, s ? colS : colN, in.w, 1, 0, 0, s ? kScroll : 0);
            }
        }
        if (s && !e.selector.empty())
            if (SDL_Texture *stx = Thumb(a, ThemeFile(e.selector), cw + e.selectorGrow * 2, ch + e.selectorGrow * 2, true, true)) {
                int g = px(e.selectorGrow);
                DrawFit(a, stx, rc.x - g, rc.y - g, rc.w + g * 2, rc.h + g * 2, 2);
            }
        if (!e.children.empty()) DrawCellChildren(a, e, c, idx, n, s, rc, sc, false);
        gAlpha = oldAlpha;
    };
    if (carousel) {
        // edge: 커서는 보이는 범위 안에서 움직이고 끝에 닿을 때만 목록이 밀림. 크기·흐림은 커서 기준
        //   align(기본): 칸 간격 그대로, 선택 칸을 이동 방향 끝(여백 edge_margin)에 붙임, 반대쪽은 잘리며 흐려짐
        //   shrink: 보이는 칸(visible_items)이 다 들어오게 칸 사이를 줄임
        bool edgeMode = e.scrollMode == 1;
        bool align = edgeMode && e.edgeFit == 0;
        int V = std::max(1, e.visibleItems);
        bool hz = e.direction == 0;
        int spacing = e.spacing > 0 ? e.spacing : (hz ? cw + e.gapX : ch + e.gapY);
        int bigW = (int)((hz ? cw : ch) * maxSc) + 2 * std::max(e.cardGrow, e.selectorGrow);  // 가장 크게 보이는 칸 폭
        if (edgeMode && !align && V > 1) {
            int room = (hz ? e.w : e.h) - 2 * e.edgeMargin - bigW;
            spacing = std::max(1, std::min(spacing, room / (V - 1)));
        }
        spacing = std::max(1, spacing);
        int cx = e.x + e.w / 2, cy = e.y + e.h / 2;
        int c0 = hz ? cx : cy, L = hz ? e.x : e.y, R = L + (hz ? e.w : e.h);
        float target = (float)sel;
        if (align) {
            static std::map<std::string, std::pair<int, float>> posOf;  // akey -> (listId, 가운데에 오는 칸 위치)
            auto it = posOf.find(akey);
            float sp = (float)spacing, hb = bigW / 2.0f, m = (float)e.edgeMargin;
            float p = (it == posOf.end() || it->second.first != listId || touching) ? (float)sel : it->second.second;
            float pMin = sel - (R - m - hb - c0) / sp, pMax = sel - (L + m + hb - c0) / sp;  // 선택 칸이 여백 안에 드는 범위
            p = std::max(pMin, std::min(p, pMax));
            float p0 = (c0 - L - m - hb) / sp, pn = (n - 1) - (R - m - hb - c0) / sp;  // 첫 칸 왼쪽 붙임 · 끝 칸 오른쪽 붙임
            p = pn < p0 ? p0 : std::max(p0, std::min(p, pn));
            posOf[akey] = {listId, p};
            target = touching ? (pn < p0 ? p0 : std::max(p0, std::min(tpos, pn))) : p;
        } else if (edgeMode) {
            static std::map<std::string, std::pair<int, int>> firstOf;  // akey -> (listId, first)
            auto it = firstOf.find(akey);
            int first = (it == firstOf.end() || it->second.first != listId) ? sel - V / 2 : it->second.second;
            if (touching) first = sel - V / 2;
            if (sel < first) first = sel;
            if (sel > first + V - 1) first = sel - V + 1;
            first = std::max(0, std::min(first, n - V));
            firstOf[akey] = {listId, first};
            target = first + (V - 1) / 2.0f;
            if (n < V) target = (n - 1) / 2.0f;  // 칸이 모자라면 가운데 정렬
            else if (touching) target = std::max((V - 1) / 2.0f, std::min(tpos, n - 1 - (V - 1) / 2.0f));
        } else if (touching) {
            target = tpos;
        }
        ListAnim &st = AnimFor(akey, listId, sel, target, ms, EaseOf(e), touching);
        touchList(hz, (float)spacing, 1, st.pos);
        if (!(edgeMode && !align)) touchClip = hz ? SDL_Rect{L, 0, R - L, H} : SDL_Rect{0, L, W, R - L};
        float pos = st.pos, half = e.visibleItems / 2.0f;
        if (align) half = ((R - L) / 2.0f + bigW) / spacing;
        float focus = edgeMode ? st.selPos : pos;  // 확대·흐림 기준
        bool edgeFadeOn = !(edgeMode && !align);  // 가장자리 흐림: center·edge(align) 캐러셀 (shrink 는 따로 흐림)
        int fadeW = !edgeFadeOn || e.noEdgeFade ? 0 : EdgeFadePx(std::min(spacing, (R - L) / 5));
        std::vector<std::pair<float, int>> order;  // 멀리 있는 것부터 그림
        for (int idx = std::max(0, (int)floorf(pos - half - 1)); idx <= std::min(n - 1, (int)ceilf(pos + half + 1)); idx++) {
            float d = idx - pos;
            if (fabsf(d) > half + 0.5f) continue;
            order.push_back({fabsf(idx - focus), idx});
        }
        std::sort(order.begin(), order.end(), [](const std::pair<float, int> &x, const std::pair<float, int> &y) { return x.first > y.first; });
        int scrH = 4000;
        for (const auto &o : order) {
            float d = o.second - pos, f = std::min(1.0f, fabsf(o.second - focus));
            float sc = e.centerScale + (e.sideScale - e.centerScale) * f;
            int alpha = (int)(255 + (e.sideAlpha - 255) * f);
            if (edgeMode && !align) {  // 보이는 칸 밖으로 나가는 칸은 넘친 만큼 흐려짐 (한 칸 넘으면 안 보임)
                float over = fabsf(d) - (V - 1) / 2.0f;
                if (over > 0) alpha = (int)(alpha * std::max(0.0f, 1.0f - over));
                if (alpha <= 0) continue;
            }
            int ox = hz ? (int)lroundf(d * spacing) : 0, oy = hz ? 0 : (int)lroundf(d * spacing);
            SDL_Rect base = {cx + ox - cw / 2, cy + oy - ch / 2, cw, ch};
            if (edgeFadeOn) {  // 자리 끝을 넘는 칸: 끝 쪽으로 갈수록 흐려지는 띠로 나눠 그림 (선택 칸 제외)
                int len = hz ? cw : ch, mid = c0 + (hz ? ox : oy);
                int g = std::max(e.cardGrow, e.selectorGrow);
                int a0 = mid - (int)(len * sc / 2) - g, a1 = mid + (int)(len * sc / 2) + g;
                if (a1 <= L || a0 >= R) continue;
                if (o.second != sel && fadeW > 0 && (a0 < L + fadeW || a1 > R - fadeW)) {
                    const int step = 6;
                    for (int x = std::max(a0, L); x < std::min(a1, R);) {
                        int x1;
                        float t;
                        if (x >= L + fadeW && x < R - fadeW) {  // 가운데 흐림 없는 부분은 한 번에
                            x1 = std::min(std::min(a1, R), R - fadeW);
                            t = 1.0f;
                        } else {
                            x1 = std::min(std::min(a1, R), x + step);
                            float xm = (x + x1) / 2.0f;
                            t = std::min(1.0f, std::min((xm - L) / fadeW, (R - xm) / fadeW));
                        }
                        if (t > 0.01f) {
                            SDL_Rect clip = hz ? SDL_Rect{x, e.y - scrH, x1 - x, e.h + scrH * 2} : SDL_Rect{e.x - scrH, x, e.w + scrH * 2, x1 - x};
                            if (ClipOnScreen(a.r, clip)) cell(o.second, false, base, sc, (int)(alpha * t));
                        }
                        x = x1;
                    }
                    SDL_RenderSetClipRect(a.r, nullptr);
                    continue;
                }
            }
            cell(o.second, o.second == sel, base, sc, alpha);
        }
        // 다음·이전 그림 미리 읽기
        for (int k = 1; k <= (int)half + 2 && gLoadBudget > 0; k++)
            for (int idx : {sel + (int)half + k, sel - (int)half - k})
                if (idx >= 0 && idx < n) Thumb(a, cellPath(idx), tw, th, e.imageFit == 1, false);
        int big = (int)((hz ? ch : cw) * maxSc / 2) + std::max(e.cardGrow, e.selectorGrow);  // 가장 크게 보이는 칸의 반
        int edge = hz ? std::max(e.y + e.h, cy + big) : std::max(e.x + e.w, cx + big);
        ElemScrollbar(a, e, n > 1, !hz, std::min(hz ? e.w : e.h, 320), focus, 1.0f, n, edge);
        return;
    }
    if (e.flow == 1) {  // 세로로 채우고 옆으로 넘기는 격자 (v2.0.1): 양옆에 다음·이전 열이 peek 만큼 보임, 끝에서는 오른쪽 여백 edge_margin
        float colW = (float)std::max(1, cw + e.gapX);
        int selCol = sel / rows, lastCol = (std::max(n, 1) - 1) / rows;
        static std::map<std::string, std::pair<int, float>> posOf;  // akey -> (listId, 맨 왼쪽 열)
        auto it = posOf.find(akey);
        float p = (it == posOf.end() || it->second.first != listId) ? selCol - (cols - 1) / 2 : it->second.second;
        if (touching) p = selCol - (cols - 1) / 2;
        p = std::max((float)(selCol - cols + 1), std::min(p, (float)selCol));
        float pn = ((lastCol + 1) * colW - e.gapX + e.edgeMargin - e.w) / colW;
        if (lastCol < cols) pn = 0;  // 한 화면에 다 들어감
        p = std::max(0.0f, std::min(p, pn));
        posOf[akey] = {listId, p};
        if (touching) p = std::max(0.0f, std::min(tpos - (cols - 1) / 2, pn));
        ListAnim &st = AnimFor(akey, listId, sel, p, ms, EaseOf(e), touching);
        touchList(true, colW, rows, st.pos + (cols - 1) / 2);
        float vc = st.pos, tsel = ms > 0 ? Ease((SDL_GetTicks() - st.at) / (float)ms) : 1.0f;
        int m = std::max(e.selectorGrow, e.cardGrow) + (int)((e.selScale - 1.0f) * std::max(cw, ch) / 2) + 6;
        m = std::max(0, m);
        // peek: 왼쪽에 이전 열이 있으면 자리 왼쪽 밖으로 오른쪽과 같은 폭만큼 보임 (화면 끝까지만)
        int left = m;
        if (e.peek > 0.001f) left = std::max(m, std::min(e.x, std::max(0, e.w - (int)(cols * colW)) + e.gapX));
        SDL_Rect clip = {e.x - left, e.y - m, e.w + left + (e.peek > 0 ? 0 : m), e.h + m * 2};  // peek 가 없으면 오른쪽 끝 칸 확대분도 보이게
        int c0 = std::max(0, (int)floorf(vc) - 1), c1 = std::min(lastCol, (int)ceilf(vc + e.w / colW));
        auto draw = [&](int idx, float sc) {
            SDL_Rect b = {e.x + (int)lroundf((idx / rows - vc) * colW), e.y + (idx % rows) * (ch + e.gapY), cw, ch};
            if (b.x + b.w + m <= clip.x || b.x - m >= clip.x + clip.w) return;
            // peek 가 없으면 왼쪽으로 밀려 나가는 열은 잘리기 전에 흐려짐
            int al = b.x >= e.x || e.peek > 0.001f ? 255 : std::max(0, (int)(255 * (1.0f - (e.x - b.x) / (float)std::max(1, cw))));
            if (al > 0) cell(idx, idx == sel, b, sc, idx == sel ? 255 : al);
        };
        SDL_RenderSetClipRect(a.r, &clip);
        touchClip = clip;
        int start = c0 * rows, end = std::min(n, (c1 + 1) * rows);
        for (int idx = start; idx < end; idx++)
            if (idx != sel) draw(idx, idx == st.prev && tsel < 1.0f ? e.selScale - (e.selScale - 1.0f) * tsel : 1.0f);
        if (sel >= start && sel < end) draw(sel, 1.0f + (e.selScale - 1.0f) * tsel);
        SDL_RenderSetClipRect(a.r, nullptr);
        ElemScrollbar(a, e, lastCol >= cols, false, std::min(e.w, 320), vc, (float)cols, lastCol + 1);
        for (int idx = end; idx < std::min(n, end + cols * rows) && gLoadBudget > 0; idx++) Thumb(a, cellPath(idx), iw, ih, e.imageFit == 1, false);
        for (int idx = start - 1; idx >= std::max(0, start - cols * rows) && gLoadBudget > 0; idx--) Thumb(a, cellPath(idx), iw, ih, e.imageFit == 1, false);
        return;
    }
    if (e.scrollMode >= 0) {  // 격자 center / edge (v1.5.2): 줄 단위로 부드럽게 밀고, 자리 위아래 끝은 그라데이션으로 흐림
        float rowH = (float)(ch + e.gapY);
        int selRow = sel / std::max(1, cols), lastRow = (n - 1) / std::max(1, cols);
        int g = std::max(e.cardGrow, e.selectorGrow);
        float hb = (ch * std::max(1.0f, e.selScale)) / 2.0f + g;  // 선택 칸(확대)의 반 높이
        float m = (float)e.edgeMargin;
        float target;  // 맨 위에 오는 줄 위치 (소수)
        if (e.scrollMode == 0) {
            target = selRow + (ch / 2.0f - e.h / 2.0f) / rowH;  // 선택 줄 가운데
        } else {
            static std::map<std::string, std::pair<int, float>> posOf;
            auto it = posOf.find(akey);
            float p = (it == posOf.end() || it->second.first != listId || touching) ? selRow + (ch / 2.0f - e.h / 2.0f) / rowH : it->second.second;
            float pMin = selRow - (e.h - m - hb - ch / 2.0f) / rowH, pMax = selRow - (m + hb - ch / 2.0f) / rowH;
            p = std::max(pMin, std::min(p, pMax));
            float p0 = (ch / 2.0f - hb - m) / rowH, pn = lastRow - (e.h - m - hb - ch / 2.0f) / rowH;
            p = pn < p0 ? p0 : std::max(p0, std::min(p, pn));
            posOf[akey] = {listId, p};
            target = touching ? (pn < p0 ? p0 : std::max(p0, std::min(tpos + (ch / 2.0f - e.h / 2.0f) / rowH, pn))) : p;
        }
        float held = 0;
        if (e.scrollMode == 0 && (touching || (TouchHeld(tkey, held) && fabsf(selRow - held) * rowH < e.h / 2.0f)))
            target = (touching ? tpos : held) + (ch / 2.0f - e.h / 2.0f) / rowH;
        ListAnim &st = AnimFor(akey, listId, sel, target, ms, EaseOf(e), touching);
        touchList(false, rowH, std::max(1, cols), st.pos - (ch / 2.0f - e.h / 2.0f) / rowH);
        touchClip = {0, e.y, W, e.h};
        float vr = st.pos;
        float tsel = ms > 0 ? Ease((SDL_GetTicks() - st.at) / (float)ms) : 1.0f;
        auto scaleOf = [&](int idx) {
            if (idx == sel) return 1.0f + (e.selScale - 1.0f) * tsel;
            if (idx == st.prev && tsel < 1.0f) return e.selScale - (e.selScale - 1.0f) * tsel;
            return 1.0f;
        };
        auto baseOf = [&](int idx) {
            float rowf = idx / cols - vr;
            return SDL_Rect{e.x + (idx % cols) * (cw + e.gapX), e.y + (int)floorf(rowf * rowH + 0.5f), cw, ch};
        };
        int fadeW = e.noEdgeFade ? 0 : EdgeFadePx(std::min((int)rowH, e.h / 5));
        int T = e.y, B = e.y + e.h;
        auto draw = [&](int idx, bool s) {
            SDL_Rect b = baseOf(idx);
            float sc = scaleOf(idx);
            int a0 = b.y + b.h / 2 - (int)(b.h * sc / 2) - g, a1 = b.y + b.h / 2 + (int)(b.h * sc / 2) + g;
            if (a1 <= T || a0 >= B) return;
            if (s || fadeW <= 0 || (a0 >= T + fadeW && a1 <= B - fadeW)) {
                if (!s && (a0 < T || a1 > B)) {  // 흐림 없음: 자리 끝에서 자름
                    SDL_Rect clip = {e.x - 4000, T, e.w + 8000, e.h};
                    if (ClipOnScreen(a.r, clip)) cell(idx, s, b, sc, 255);
                    SDL_RenderSetClipRect(a.r, nullptr);
                } else cell(idx, s, b, sc, 255);
                return;
            }
            const int step = 6;
            for (int y = std::max(a0, T); y < std::min(a1, B);) {
                int y1;
                float t;
                if (y >= T + fadeW && y < B - fadeW) {
                    y1 = std::min(std::min(a1, B), B - fadeW);
                    t = 1.0f;
                } else {
                    y1 = std::min(std::min(a1, B), y + step);
                    float ym = (y + y1) / 2.0f;
                    t = std::min(1.0f, std::min((ym - T) / fadeW, (B - ym) / fadeW));
                }
                if (t > 0.01f) {
                    SDL_Rect clip = {e.x - 4000, y, e.w + 8000, y1 - y};
                    if (ClipOnScreen(a.r, clip)) cell(idx, false, b, sc, (int)(255 * t));
                }
                y = y1;
            }
            SDL_RenderSetClipRect(a.r, nullptr);
        };
        int r0 = std::max(0, (int)floorf(vr) - 1), r1 = std::min(lastRow, (int)ceilf(vr + e.h / rowH) + 1);
        int start = r0 * cols, end = std::min(n, (r1 + 1) * cols);
        for (int idx = start; idx < end; idx++)
            if (idx != sel) draw(idx, false);
        if (sel >= start && sel < end) draw(sel, true);  // 선택 칸은 맨 위에
        int totalRows = lastRow + 1;
        float vis = e.h / rowH;
        ElemScrollbar(a, e, totalRows > (int)vis, true, e.h, std::max(0.0f, vr), vis, totalRows);
        for (int idx = end; idx < std::min(n, end + cols * 2) && gLoadBudget > 0; idx++) Thumb(a, cellPath(idx), iw, ih, e.imageFit == 1, false);
        for (int idx = start - 1; idx >= std::max(0, start - cols * 2) && gLoadBudget > 0; idx--) Thumb(a, cellPath(idx), iw, ih, e.imageFit == 1, false);
        return;
    }
    int gridRows = (n + cols - 1) / std::max(1, cols);
    float gtop = touching ? std::max(0.0f, std::min(tpos - rows / 2, (float)std::max(0, gridRows - rows))) : heldTop(top / std::max(1, cols), sel / std::max(1, cols), gridRows, rows);
    ListAnim &st = AnimFor(akey, listId, sel, gtop, ms, EaseOf(e), touching);
    touchList(false, (float)(ch + e.gapY), std::max(1, cols), st.pos + rows / 2);
    touchClip = {0, e.y, W, e.h};
    float vrow = st.pos;
    bool frac = fabsf(vrow - roundf(vrow)) > 0.001f;
    float tsel = ms > 0 ? Ease((SDL_GetTicks() - st.at) / (float)ms) : 1.0f;
    auto scaleOf = [&](int idx) {
        if (idx == sel) return 1.0f + (e.selScale - 1.0f) * tsel;
        if (idx == st.prev && tsel < 1.0f) return e.selScale - (e.selScale - 1.0f) * tsel;
        return 1.0f;
    };
    bool peek = e.peek > 0.001f;  // 반쯤 보이는 아랫줄: 영역 아래 끝에서 자름
    if (frac || peek) {
        int m = std::max(e.selectorGrow, e.cardGrow) + (int)((e.selScale - 1.0f) * std::max(cw, ch) / 2) + 6;
        SDL_Rect clip = {e.x - m, e.y - m, e.w + m * 2, e.h + m * 2};
        if (peek) clip.h = e.h + m;
        SDL_RenderSetClipRect(a.r, &clip);
    }
    int firstRow = (int)floorf(vrow + 0.0005f);
    int start = std::max(0, firstRow * cols), end = std::min(n, (firstRow + rows + (frac ? 1 : 0) + (peek ? 1 : 0)) * cols);
    auto baseOf = [&](int idx) {
        float rowf = idx / cols - vrow;
        return SDL_Rect{e.x + (idx % cols) * (cw + e.gapX), e.y + (int)floorf(rowf * (ch + e.gapY) + 0.5f), cw, ch};
    };
    bool prevAnim = st.prev >= start && st.prev < end && st.prev != sel && tsel < 1.0f;
    // peek 격자: 위로 밀려 나가는 줄은 잘리기 전에 흐려짐 (넘친 높이만큼)
    auto alphaOf = [&](int idx) {
        if (!peek) return 255;
        SDL_Rect b = baseOf(idx);
        if (b.y >= e.y) return 255;
        return std::max(0, (int)(255 * (1.0f - (e.y - b.y) / (float)std::max(1, ch / 2))));
    };
    for (int idx = start; idx < end; idx++)
        if (idx != sel && !(prevAnim && idx == st.prev)) cell(idx, false, baseOf(idx), 1.0f, alphaOf(idx));
    if (prevAnim) cell(st.prev, false, baseOf(st.prev), scaleOf(st.prev), alphaOf(st.prev));
    if (sel >= start && sel < end) cell(sel, true, baseOf(sel), scaleOf(sel), alphaOf(sel));  // 선택된 칸은 맨 위에 (확대했을 때 옆 칸을 덮음)
    if (frac || peek) SDL_RenderSetClipRect(a.r, nullptr);
    int totalRows = (n + cols - 1) / std::max(1, cols);
    ElemScrollbar(a, e, totalRows > rows, true, e.h, vrow, (float)rows, totalRows);
    // 보이는 칸을 다 읽었으면 다음·이전 쪽 그림을 미리 읽어 둔다 (넘길 때 바로 보이게)
    for (int idx = end; idx < std::min(n, end + cols * rows) && gLoadBudget > 0; idx++) Thumb(a, cellPath(idx), iw, ih, e.imageFit == 1, false);
    for (int idx = start - 1; idx >= std::max(0, start - cols * rows) && gLoadBudget > 0; idx--) Thumb(a, cellPath(idx), iw, ih, e.imageFit == 1, false);
}

// 카테고리 화면: 커서가 있는 카테고리의 게임 박스 사진 미리보기
static void DrawElemPreview(App &a, const Elem &e, const DrawCtx &c) {
    if (!c.col) return;
    int cols = std::max(1, e.columns), rows = std::max(1, e.rows);
    int cw = (e.w - e.gapX * (cols - 1)) / cols, ch = (e.h - e.gapY * (rows - 1)) / rows, k = 0;
    for (size_t g = 0; g < c.col->games.size() && k < cols * rows; g++) {
        const std::string &box = c.col->games[g].boxart;
        if (box.empty()) continue;
        SDL_Texture *t = (SDL_GetTicks() - a.selChanged > 120) ? a.images.Load(box) : a.images.Find(box);
        if (!t) continue;
        DrawImage(a, t, e.x + (k % cols) * (cw + e.gapX), e.y + (k / cols) * (ch + e.gapY), cw, ch);
        k++;
    }
}

// 게임 화면: 화면 사진(또는 재생 중인 미리보기 영상)을 크게, 박스 사진은 오른쪽 아래에 작게 겹쳐서. 둘 다 없으면 박스 사진만
// 그림을 읽는 동안 칸 자리 표시 (어두운 네모): 배경 그림도 배경 색도 없는 기본 화면에서만.
// 배경 색을 정한 테마(흰 바탕 갤러리테마 등)에서는 빠르게 넘길 때 검은 네모가 깜빡여 보이므로 그리지 않는다
static bool MediaPlaceholder() { return !Themed() && !gTheme.layout.hasClear; }

static void DrawElemMedia(App &a, const Elem &e, const DrawCtx &c) {
    if (!c.game) return;
    const Game &g = *c.game;
    bool settled = SDL_GetTicks() - a.selChanged > 120;
    auto img = [&](const std::string &p) -> SDL_Texture * {
        if (p.empty()) return nullptr;
        SDL_Texture *t = a.images.Find(p);
        if (!t && settled) t = a.images.Load(p);
        return t;
    };
    const std::string &shotPath = g.screenshot;
    // 영상이 있으면 영상(vk = 나타나는 정도), 없으면 사진. 영상을 읽는 동안은 사진(없으면 박스 사진)을 보이다가 겹치며 바뀐다
    float vk = 1.0f;
    bool videoFirst = false;
    SDL_Texture *vid = GameVideo(a, &g, vk, videoFirst);
    float under = 1.0f;  // 아래 사진은 불투명 그대로 두고 영상만 겹쳐 나타나게 (반투명끼리 겹치면 배경색이 비침)
    if (!shotPath.empty() || vid || videoFirst) {
        SDL_Rect area = {e.x, e.y, e.w, e.h};
        if (under > 0.0f) {
            if (!shotPath.empty()) {
                SDL_Texture *shot = img(shotPath);
                if (shot) { area = DrawImage(a, shot, e.x, e.y, e.w, e.h, under); ImageOutline(a, area); }
                else if (!vid && MediaPlaceholder()) Fill(a, e.x, e.y, e.w, e.h, {44, 44, 56, 255});
            } else if (SDL_Texture *box = img(g.boxart)) {
                DrawImage(a, box, e.x, e.y, e.w, e.h, under);  // 화면 사진이 없는 게임: 영상이 나오기 전에는 박스 사진이 크게
            }
        }
        if (vid) { area = DrawImage(a, vid, e.x, e.y, e.w, e.h, vk); ImageOutline(a, area); }
        SDL_Texture *box = e.overlay && g.boxart != shotPath ? img(g.boxart) : nullptr;
        if (box) {
            int bw, bh;
            SDL_QueryTexture(box, nullptr, nullptr, &bw, &bh);
            float sc = std::min(e.w * 130.0f / 440 / bw, e.h * 150.0f / 300 / bh);
            int dw = (int)(bw * sc), dh = (int)(bh * sc);
            SDL_Rect d = {area.x + area.w - dw - 8, area.y + area.h - dh - 8, dw, dh};
            // 화면 사진이 없는 게임: 영상이 나오기 전에는 박스 사진이 크게, 작은 박스 사진은 영상과 함께 나타남
            Uint8 ba = shotPath.empty() ? (vid ? (Uint8)(255 * vk) : 0) : 255;
            Fill(a, d.x - 3, d.y - 3, dw + 6, dh + 6, {0, 0, 0, (Uint8)(160 * ba / 255)});
            if (ba < 255) {
                SDL_SetTextureBlendMode(box, SDL_BLENDMODE_BLEND);
                SDL_SetTextureAlphaMod(box, ba);
            }
            SDL_RenderCopy(a.r, box, nullptr, &d);
            if (ba == 255) ImageOutline(a, d);
            if (ba < 255) SDL_SetTextureAlphaMod(box, 255);
        }
    } else {
        SDL_Texture *box = img(g.boxart);
        if (box) ImageOutline(a, DrawImage(a, box, e.x, e.y, e.w, e.h));
        else if (MediaPlaceholder()) Fill(a, e.x, e.y, e.w, e.h, {44, 44, 56, 255});
    }
}

// 게임 화면: 제목·제작사·장르·설명을 위에서부터 차례로
static void DrawElemInfo(App &a, const Elem &e, const DrawCtx &c) {
    if (!c.game) return;
    const Game &g = *c.game;
    SDL_Color body = LC(e.color);
    int y = e.y;
    std::string title = GameLongTitle(g);
    if (TTF_Font *f = FontFor(false, e.titleSize, title)) DrawText(a, f, title, e.x, y, LC(e.titleColor), e.w, 0, 0, 0, kScroll);
    y += e.titleSize + 11;
    std::string meta = GameMeta(g);
    if (!meta.empty()) {
        if (TTF_Font *f = FontFor(false, e.size, meta)) DrawText(a, f, meta, e.x, y, body, e.w);
        y += e.size + 10;
    }
    if (!g.genre.empty()) {
        if (TTF_Font *f = FontFor(false, e.size, g.genre)) DrawText(a, f, g.genre, e.x, y, body, e.w);
        y += e.size + 10;
    }
    std::string desc = GameDescription(a, g);
    if (!desc.empty() && e.y + e.h - (y + 4) > 0)
        if (TTF_Font *f = FontFor(false, e.descSize, desc))
            DrawText(a, f, desc, e.x, y + 4, body, e.w, 0, e.w, e.y + e.h - (y + 4), kScrollDesc);
}

// 게임 화면: «n / 13   R ▶» (자리를 안 정하면 배터리 표시 왼쪽)
static void DrawElemPager(App &a, const Elem &e, const DrawCtx &c) {
    char idx[64];
    snprintf(idx, sizeof(idx), "%d / %d", (c.games ? a.col : a.catSel) + 1, (int)a.cols.size());
    int rx = e.hasRect ? e.x + e.w : gBatteryLeft - 28, y = e.hasRect ? e.y : 26;
    SDL_Color col = LC(e.color);
    if (TTF_Font *f = FontFor(e.bold, e.size, "R ▶")) DrawText(a, f, "R ▶", rx, y, col, 0, 2);
    if (TTF_Font *f = FontFor(e.bold, e.size, idx)) DrawText(a, f, idx, rx - 80 * e.size / 22, y, col, 0, 2);
}

static void RenderScreen(App &a, const Screen &sc, const DrawCtx &c) {
    FontsSync(a);
    const Layout &l = gTheme.layout;
    if (l.hasClear) SDL_SetRenderDrawColor(a.r, l.clear.r, l.clear.g, l.clear.b, 255);
    else SDL_SetRenderDrawColor(a.r, 30, 30, 38, 255);
    SDL_RenderClear(a.r);
    gBackDrawn = false;
    gLoadBudget = gShotMode || gAsyncImg ? 100000 : 1;
    a.thumbs.tick++;
    for (const Elem &e : sc.elems) {
        if (!ElemShown(a, e, c)) continue;
        gDrawBox = {0, 0, 0, 0};
        DrawElem(a, e, c);
        if (gTrackBox) {
            SDL_Rect b = gDrawBox, u;
            if (e.w > 0 && e.h > 0 && e.type != ElemType::Battery) {
                SDL_Rect r = {e.x, e.y, e.w, e.h};
                if (b.w > 0) { SDL_UnionRect(&b, &r, &u); b = u; } else b = r;
            }
            gBounds[(c.games ? "games." : "categories.") + e.name] = b;
        }
    }
}

// 바닥 반사 (type = reflect, v2.0.1): 거울선(rect 윗변) 위쪽에 이미 그린 화면을 작게 줄여 흐린 뒤, 뒤집어서 아래로 갈수록 옅게 그림.
// 지금 그리는 화면을 다시 읽어야 하므로 화면은 그림(렌더 대상)에 그려지는 중이어야 함 (Render 가 준비). 안 되면 반사 없이 넘어감.
// 화면 그림은 기기의 실제 해상도(ToPx)라 읽을 자리도 실제 점으로
static SDL_Texture *gRef[4] = {};
static int gRefW[4] = {}, gRefH[4] = {};
static SDL_Texture *gScene = nullptr;  // 전환 효과가 없을 때 화면을 그려 두는 그림 (Render)
static int gSceneW = 0, gSceneH = 0;
static bool gSceneFailed = false;
// 렌더 대상 그림의 형식: GLES2 에서 ARGB8888 대상에 YUV 영상을 그리면 빨강·파랑이 뒤바뀜 (SDL 2 의 YUV 셰이더는 대상 형식 바꿈을 모름)
// → GLES 는 기본 형식(ABGR8888 = 메모리 RGBA)으로
static Uint32 TargetFormat(SDL_Renderer *r) {
    SDL_RendererInfo ri;
    return SDL_GetRendererInfo(r, &ri) == 0 && ri.name && strcmp(ri.name, "opengles2") == 0 ? SDL_PIXELFORMAT_ABGR8888 : SDL_PIXELFORMAT_ARGB8888;
}
static void FreeReflect() {
    for (auto &t : gRef)
        if (t) { SDL_DestroyTexture(t); t = nullptr; }
    if (gScene) SDL_DestroyTexture(gScene);
    gScene = nullptr;
    gSceneFailed = false;
}
static void DrawElemReflect(App &a, const Elem &e) {
    SDL_Texture *scene = SDL_GetRenderTarget(a.r);
    int x0 = std::max(0, e.x), x1 = std::min(W, e.x + e.w), h = std::min(e.h, e.y);
    int w = x1 - x0;
    if (!scene || w < 8 || h < 8 || e.y >= H || e.alpha <= 0) return;
    SDL_Rect src = {ToPx(x0), ToPx(e.y - h), ToPx(w), ToPx(h)};
    SDL_BlendMode sceneBm = SDL_BLENDMODE_BLEND;
    SDL_ScaleMode sceneSm = SDL_ScaleModeLinear;
    SDL_GetTextureBlendMode(scene, &sceneBm);
    SDL_GetTextureScaleMode(scene, &sceneSm);
    SDL_SetTextureBlendMode(scene, SDL_BLENDMODE_NONE);
    SDL_SetTextureScaleMode(scene, SDL_ScaleModeLinear);
    SDL_Texture *from = scene, *last = nullptr;
    for (int i = e.blur == 0 ? 0 : 1; i <= e.blur && i < 4; i++) {  // 반씩 줄여 가며 흐림
        int tw = std::max(1, w >> i), th = std::max(1, h >> i);
        if (gRef[i] && (gRefW[i] != tw || gRefH[i] != th)) { SDL_DestroyTexture(gRef[i]); gRef[i] = nullptr; }
        if (!gRef[i]) {
            gRef[i] = SDL_CreateTexture(a.r, TargetFormat(a.r), SDL_TEXTUREACCESS_TARGET, tw, th);
            if (!gRef[i]) { last = nullptr; break; }
            gRefW[i] = tw;
            gRefH[i] = th;
            SDL_SetTextureScaleMode(gRef[i], SDL_ScaleModeLinear);
        }
        SDL_SetTextureBlendMode(gRef[i], SDL_BLENDMODE_NONE);
        if (SDL_SetRenderTarget(a.r, gRef[i]) != 0) { last = nullptr; break; }
        SDL_RenderCopy(a.r, from, from == scene ? &src : nullptr, nullptr);
        from = last = gRef[i];
    }
    SDL_SetRenderTarget(a.r, scene);
    if (gScale != 1.0f) SDL_RenderSetLogicalSize(a.r, W, H);  // 대상을 바꾸면 그림 안의 좌표 배율이 풀림
    SDL_SetTextureBlendMode(scene, sceneBm);
    SDL_SetTextureScaleMode(scene, sceneSm);
    if (!last) return;
    SDL_SetTextureBlendMode(last, SDL_BLENDMODE_BLEND);
    // 위쪽(거울선) = 그림의 아래 끝. 세로로 나눠 옅어지는 정도를 곡선으로
    const int N = 6;
    SDL_Vertex v[(N + 1) * 2];
    int id[N * 6];
    for (int i = 0; i <= N; i++) {
        float t = i / (float)N;
        Uint8 al = (Uint8)lroundf(e.alpha * (1 - t) * (1 - t * 0.5f));
        for (int k = 0; k < 2; k++) v[i * 2 + k] = {{(float)(k ? x1 : x0), e.y + h * t}, {255, 255, 255, al}, {(float)k, 1 - t}};
        if (i < N) {
            int q = i * 2, o[6] = {q, q + 1, q + 2, q + 1, q + 3, q + 2};
            for (int k = 0; k < 6; k++) id[i * 6 + k] = o[k];
        }
    }
    SDL_RenderGeometry(a.r, last, v, (N + 1) * 2, id, N * 6);
    TrackBox({e.x, e.y, e.w, e.h});
}

static void DrawElem(App &a, const Elem &e, const DrawCtx &c) {
    switch (e.type) {
    case ElemType::Rect: Fill(a, e.x, e.y, e.w, e.h, c.item && c.itemSel && e.hasSelColor ? LC(e.selColor) : LC(e.color)); break;
    case ElemType::Image: DrawElemImage(a, e, c); break;
    case ElemType::Text: DrawElemText(a, e, c); break;
    case ElemType::List: DrawElemList(a, e, c); break;
    case ElemType::Preview: DrawElemPreview(a, e, c); break;
    case ElemType::Media: DrawElemMedia(a, e, c); break;
    case ElemType::Info: DrawElemInfo(a, e, c); break;
    case ElemType::Battery: gBatteryLeft = DrawBattery(a, e.x + e.w, e.y, LC(e.color)); break;
    case ElemType::Pager: DrawElemPager(a, e, c); break;
    case ElemType::Reflect: if (!c.item) DrawElemReflect(a, e); break;
    }
}

// 화면 아래 도움말. 테마가 [strings] 로 바꾼 글이 있으면 그것 (이름 hint.* → 스위치판의 원래 글 순으로 찾음).
// 스위치판 테마의 글에 남은 "[X] 홈브루 메뉴" 등은 이 런처의 X 버튼 기능인 "BGM" (BGM · 소리 설정) 으로 바꿔 보여 준다 (FixX: "[X]" 바로 뒤 이름만)
static std::string ScreenHint(bool games, bool grid) {
    static const char *kSwitchText[6] = {  // 스위치판 1.2 까지의 기본 문구
        "[A] 열기     [B] 종료     [X] 홈브루 메뉴     [Y] 옵션     ▲▼ 선택",
        "[A] 열기     [B] 종료     [X] 홈브루 메뉴     [Y] 옵션     ▲▼◀▶ 선택",
        "[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  ◀ ▶ 페이지  [-] 즐겨찾기  [X] 홈브루  [Y] 옵션",
        "[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  ▲▼◀▶ 선택  [-] 즐겨찾기  [X] 홈브루  [Y] 옵션",
        "[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  [ZL][ZR] 보기  ◀ ▶ 페이지  [-] 즐겨찾기  [X] 홈브루  [Y] 옵션",  // 2.0 부터
        "[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  [ZL][ZR] 보기  ▲▼◀▶ 선택  [-] 즐겨찾기  [X] 홈브루  [Y] 옵션",
    };
    const char *ov = StringOverride(games ? (grid ? "hint.games_grid" : "hint.games") : (grid ? "hint.categories_grid" : "hint.categories"));
    if (!ov && grid) ov = StringOverride(games ? "hint.games" : "hint.categories");
    if (!ov) ov = StringOverride(kSwitchText[(games ? 2 : 0) + (grid ? 1 : 0)]);
    if (!ov && games) ov = StringOverride(kSwitchText[4 + (grid ? 1 : 0)]);
    if (!ov && !games)  // 스위치판 1.3 부터의 기본 문구 ("[X] 홈브루" 로 통일)
        ov = StringOverride(grid ? "[A] 열기     [B] 종료     [X] 홈브루     [Y] 옵션     ▲▼◀▶ 선택" : "[A] 열기     [B] 종료     [X] 홈브루     [Y] 옵션     ▲▼ 선택");
    if (ov) return PadHint(FixX(ov));
    if (!games)
        return PadHint(grid ? T("[A] 열기     [B] 종료     [X] BGM     [Y] 옵션     ▲▼◀▶ 선택") : T("[A] 열기     [B] 종료     [X] BGM     [Y] 옵션     ▲▼ 선택"));
    return PadHint(grid ? T("[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  [ZL][ZR] 보기  ▲▼◀▶ 선택  [-] 즐겨찾기  [X] BGM  [Y] 옵션")
                        : T("[A] 실행  [B] 카테고리  [L][R] 카테고리 이동  [ZL][ZR] 보기  ◀ ▶ 페이지  [-] 즐겨찾기  [X] BGM  [Y] 옵션"));
}

static void RenderCategories(App &a) {
    DrawCtx c;
    c.col = a.catSel < (int)a.cols.size() ? &a.cols[a.catSel] : nullptr;
    c.index = a.catSel + 1;
    c.count = (int)a.cols.size();
    int cols, rows;
    ScreenGeom(false, cols, rows);
    if (const Elem *l = gTheme.layout.categories.List()) if (l->style == 2) cols = 2;  // 캐러셀: ▲▼◀▶ 모두 씀
    c.hint = ScreenHint(false, cols > 1);
    gVideoGame = nullptr;
    RenderScreen(a, gTheme.layout.categories, c);
}

// ZL/ZR 를 누르면 잠깐 뜨는 안내: 보기 세 가지와 지금 보기, 무엇이 나오는지 (테마와 관계없이 모든 화면에서)
static void RenderViewTip(App &a) {
    if (SDL_GetTicks() >= a.viewTipUntil) return;
    MenuStyle m = Menu();
    int bw = std::min(W - 40, 720), bh = 112, bx = (W - bw) / 2, by = H - 60 - bh - 16;
    DrawRound(a, bx, by, bw, bh, m.radius, m.borderW, m.panel, m.border);
    int side = 74, sw = (bw - 2 * side) / 3, ty = by + 14, th = 42;
    int ly = ty + (th - FontH(a.fInfo)) / 2;
    DrawText(a, a.fInfo, "[ZL]", bx + side / 2, ly, m.dim, 0, 1);
    DrawText(a, a.fInfo, "[ZR]", bx + bw - side / 2, ly, m.dim, 0, 1);
    for (int i = 0; i < 3; i++) {
        int x = bx + side + i * sw;
        if (i == a.view) MenuSel(a, m, x + 4, ty, sw - 8, th);
        DrawText(a, a.fInfo, ViewLabel(i), x + sw / 2, ly, i == a.view ? m.selText : m.dim, sw - 16, 1);
    }
    const char *d = a.view == 1 ? T("이 카테고리에서 [-] 버튼으로 즐겨찾기한 게임") : a.view == 2 ? T("이 카테고리에서 최근에 실행한 순서") : T("이 카테고리의 모든 게임");
    DrawText(a, a.fInfo, PadHint(d), W / 2, by + 68, m.text, bw - 40, 1);
}

static void RenderGames(App &a) {
    const Collection &col = CurCol(a);
    DrawCtx c;
    c.games = true;
    c.col = &col;
    c.game = col.games.empty() ? nullptr : &col.games[a.sel];
    c.index = a.sel + 1;
    c.count = (int)col.games.size();
    int cols, rows;
    ScreenGeom(true, cols, rows);
    if (const Elem *l = gTheme.layout.games.List()) if (l->style == 2) cols = 2;
    c.hint = ScreenHint(true, cols > 1);
    gVideoGame = c.game;
    RenderScreen(a, gTheme.layout.games, c);
    if (a.view != 0 && col.games.empty()) {
        // 테마가 [strings] 로 비운 글이면 그리지 않음 (테마가 따로 안내). 판을 깔아 밝은 테마에서도 보이게
        std::string msg = a.view == 1 ? T("즐겨찾기한 게임이 없습니다") : T("실행한 게임이 없습니다");
        if (!msg.empty()) {
            MenuStyle m = Menu();
            int bw = std::min(W - 40, 620);
            DrawRound(a, (W - bw) / 2, 300, bw, 100, m.radius, m.borderW, m.panel, m.border);
            DrawText(a, a.fList, msg, W / 2, 314, m.text, bw - 40, 1);
            DrawText(a, a.fInfo, PadHint(a.view == 1 ? T("[-] 버튼으로 넣은 게임이 여기에 모입니다") : T("게임을 실행하면 최근 순서로 여기에 쌓입니다")), W / 2, 356,
                     m.dim, bw - 40, 1);
        }
    }
    RenderViewTip(a);
}

// 테마 목록 끝의 "<팩> 내려받기" 항목: 이 글 뒤에 팩 폴더 이름이 붙는다
static const char *kThemeDownload = "\x01download:";
static bool IsThemeDownload(const std::string &item) { return item.rfind(kThemeDownload, 0) == 0; }
static const char *kThemeFtp = "\x01ftp";  // 테마 선택 창 맨 아래: PC에서 받기
static bool IsThemeSpecial(const std::string &item) { return !item.empty() && item[0] == '\x01'; }
static const char *PackName(const ThemePack &p) { return CurrentLang() == Lang::En ? p.en : p.ko; }

static void RenderThemePick(App &a) {
    int n = (int)a.themeList.size();
    int rows = std::min(n, 10);
    int bw = PopW(640), bh = 110 + rows * kRowH;
    int bx = (W - bw) / 2, by = (H - bh) / 2;
    MenuStyle m = Menu();
    MenuPanel(a, m, bx, by, bw, bh);
    DrawText(a, a.fBig, T("테마 선택"), W / 2, by + 16, m.title, 0, 1);
    int top = MenuTop("theme", a.themeSel, rows, n);
    for (int i = 0; i < rows; i++) {
        int idx = top + i;
        int y = by + 66 + i * kRowH;
        bool sel = idx == a.themeSel; MenuTouchRow(idx, bx, y, bw);
        if (sel) MenuSel(a, m, bx + 16, y - 4, bw - 32, kRowH);
        bool dl = IsThemeDownload(a.themeList[idx]);
        std::string label = idx == 0 ? std::string(T("기본 (배경 없음)")) : idx < (int)a.themeTitles.size() ? a.themeTitles[idx] : a.themeList[idx];
        if (dl) label = Fmt(T("기본 테마 받기 (%d종) ▶"), kPackCount);
        if (a.themeList[idx] == kThemeFtp) {
            label = T("PC에서 테마 받기 (FTP)");
            dl = true;
        }
        bool cur = !dl && ((idx == 0 && gThemeName.empty()) || (idx > 0 && a.themeList[idx] == gThemeName));
        if (cur) label += T("  (사용 중)");
        SDL_Color c = dl ? m.title : sel ? m.selText : m.dim;
        DrawText(a, a.fList, label, bx + 32, y + 4, c, bw - 64, 0, 0, 0, sel ? kScroll : 0);
    }
    MenuTouchList("theme", &a.themeSel, rows, top, n, 1);
    MenuScrollbar(a, m, bx, by, bw, rows, top, n);
    DrawHint(a, a.fInfo, PadHint(T("[A] 적용   [X] 삭제   [B] 닫기   (테마 폴더: /JoyLauncher/themes)")), W / 2, by + bh - 34, m.dim, bw - 40, 1, 0, 0, kScrollMsg);
    if (a.themeDelAsk > 0 && a.themeDelAsk < n) {
        std::string name = a.themeDelAsk < (int)a.themeTitles.size() && !a.themeTitles[a.themeDelAsk].empty() ? a.themeTitles[a.themeDelAsk]
                                                                                                             : a.themeList[a.themeDelAsk];
        Fill(a, 0, 0, W, H, {0, 0, 0, 120});
        int dy = (H - 170) / 2;  // 화면 가운데 (세로 화면 포함)
        TouchLayer({(W - PopW(800)) / 2, dy, PopW(800), 170});
        NoticeBox(a, m, (W - PopW(800)) / 2, dy, PopW(800), 170, {120, 40, 40, 245});
        DrawText(a, a.fList, Fmt(T("'%s' 테마를 지울까요?"), name.c_str()), W / 2, dy + 26, kWhite, PopW(800) - 40, 1, 0, 0, kScrollMsg);
        DrawText(a, a.fInfo, Fmt(T("/JoyLauncher/themes/%s 폴더가 삭제됩니다"), a.themeList[a.themeDelAsk].c_str()), W / 2, dy + 74, kWhite, PopW(800) - 40, 1);
        DrawHint(a, a.fInfo, PadHint(T("[A] 삭제   [B] 취소")), W / 2, dy + 122, kAccent, 0, 1);
    }
}

// 기본 테마 받기 창: 맨 위 = 전체 받기, 아래 = 팩 하나씩 (설치됨 / 없음)
static void RenderPackPick(App &a) {
    int n = kPackCount + 1;
    int rows = n;
    int bw = PopW(700), bh = 110 + rows * kRowH;
    int bx = (W - bw) / 2, by = (H - bh) / 2;
    MenuStyle m = Menu();
    MenuPanel(a, m, bx, by, bw, bh);
    DrawText(a, a.fBig, T("기본 테마 받기"), W / 2, by + 16, m.title, 0, 1);
    int have = 0;
    for (const auto &p : kPacks) have += IsDirPath(gHome + "/themes/" + p.folder) ? 1 : 0;
    for (int i = 0; i < rows; i++) {
        int y = by + 66 + i * kRowH;
        bool sel = i == a.packSel; MenuTouchRow(i, bx, y, bw);
        if (sel) MenuSel(a, m, bx + 16, y - 4, bw - 32, kRowH);
        if (i == 0) {
            DrawText(a, a.fList, Fmt(have == kPackCount ? T("전체 다시 받기 (%d종, 최신으로)") : T("전체 받기 (%d종)"), kPackCount), bx + 32, y + 4,
                     sel ? m.selText : m.title, bw - 64, 0);
            continue;
        }
        const ThemePack &p = kPacks[i - 1];
        bool in = IsDirPath(gHome + "/themes/" + p.folder);
        DrawText(a, a.fList, PackName(p), bx + 32, y + 4, sel ? m.selText : m.dim, bw - 260, 0, 0, 0, sel ? kScroll : 0);
        DrawText(a, a.fList, in ? T("설치됨 · 다시 받기") : T("받기"), bx + bw - 32, y + 4, in ? m.on : m.title, 0, 2);
    }
    MenuTouchList("pack", &a.packSel, rows, 0, n, 1);
    DrawHint(a, a.fInfo, PadHint(T("[A] 받기   [B] 뒤로   (최신 릴리스에서 받습니다)")), W / 2, by + bh - 34, m.dim, 0, 1);
}

// 앱 목록 창: 설치된 앱 전부. ★ = 앱 즐겨찾기에 넣음, ☆ = 안 넣음
static void RenderAppPick(App &a) {
    int n = (int)a.appList.size();
    int rows = std::min(n, (H - 16 - 110) / kRowH);
    int bw = PopW(980), bh = 110 + rows * kRowH;
    int bx = (W - bw) / 2, by = std::max(8, (H - bh) / 2);
    MenuStyle m = Menu();
    MenuPanel(a, m, bx, by, bw, bh);
    DrawText(a, a.fBig, T("앱 즐겨찾기 목록 관리"), W / 2, by + 16, m.title, 0, 1);
    int top = MenuTop("app", a.appSel, rows, n);
    for (int i = 0; i < rows; i++) {
        int idx = top + i;
        int y = by + 66 + i * kRowH;
        bool sel = idx == a.appSel; MenuTouchRow(idx, bx, y, bw);
        if (sel) MenuSel(a, m, bx + 16, y - 4, bw - 32, kRowH);
        const Game &g = a.appList[idx];
        bool in = std::find(gAppFav.begin(), gAppFav.end(), AppsKey(g.file)) != gAppFav.end();
        std::string label = std::string(in ? "★ " : "☆ ") + g.title + "   " + g.developer;
        DrawText(a, a.fList, label, bx + 32, y + 4, in ? m.on : sel ? m.selText : m.dim, bw - 64, 0, 0, 0, sel ? kScroll : 0);
    }
    MenuTouchList("app", &a.appSel, rows, top, n, 1);
    MenuScrollbar(a, m, bx, by, bw, rows, top, n);
    DrawHint(a, a.fInfo, PadHint(Fmt(T("[A] 실행   [-] 앱 즐겨찾기에 넣기 / 빼기   [B] 닫기   (즐겨찾기 %d개)"), (int)gAppFav.size())), W / 2,
             by + bh - 34, m.dim, bw - 40, 1, 0, 0, kScrollMsg);
}

// 에뮬레이터 선택 창: 지금 카테고리(롬 폴더)의 기종에서 쓸 수 있는 에뮬레이터. 초록 = 설치됨
static void RenderEmuPick(App &a) {
    int n = (int)a.emuList.size();
    int rows = std::min(n, (H - 16 - 150) / kRowH);
    int bw = PopW(900), bh = 150 + rows * kRowH;
    int bx = (W - bw) / 2, by = std::max(8, (H - bh) / 2);
    MenuStyle m = Menu();
    MenuPanel(a, m, bx, by, bw, bh);
    bool gm = !a.emuGame.empty();  // 이 게임 실행기 (A49)
    DrawText(a, a.fBig, gm ? T("이 게임 실행기") : T("에뮬레이터 선택"), W / 2, by + 16, m.title, 0, 1);
    DrawText(a, a.fInfo, Fmt(gm ? T("게임: %s  ·  기종: %s") : T("대상: %s  ·  기종: %s"), a.emuKey.c_str(), a.emuSystem.empty() ? "?" : a.emuSystem.c_str()), W / 2, by + 62, m.dim,
             bw - 60, 1);
    int top = MenuTop("emu", a.emuSel, rows, n);
    for (int i = 0; i < rows; i++) {
        int idx = top + i;
        int y = by + 106 + i * kRowH;
        bool sel = idx == a.emuSel; MenuTouchRow(idx, bx, y, bw);
        if (sel) MenuSel(a, m, bx + 16, y - 4, bw - 32, kRowH);
        const EmuChoice &ch = a.emuList[idx];
        std::string label = ch.label.empty() ? std::string(gm ? T("지정 없음 (폴더·기종 설정 따름)") : T("자동 (롬 모음의 설정 → 설치된 에뮬레이터)")) : ch.label;
        if (!ch.label.empty() && !ch.installed) label += T("  (설치 안 됨)");
        if (ch.current) label = "● " + label;
        SDL_Color off = m.themed ? SDL_Color{(Uint8)((m.dim.r + m.panel.r) / 2), (Uint8)((m.dim.g + m.panel.g) / 2), (Uint8)((m.dim.b + m.panel.b) / 2), 255}
                                 : SDL_Color{110, 110, 125, 255};
        SDL_Color col = !ch.installed ? off : ch.current ? m.on : sel ? m.selText : m.dim;
        DrawText(a, a.fList, label, bx + 32, y + 4, col, bw - 64, 0, 0, 0, sel ? kScroll : 0);
    }
    MenuTouchList("emu", &a.emuSel, rows, top, n, 0);
    MenuScrollbar(a, m, bx, by, bw, rows, top, n, 102);
    DrawHint(a, a.fInfo, PadHint(gm ? T("[A] 선택   [B] 닫기   (기록: /JoyLauncher/game_emu.txt)") : T("[A] 선택   [B] 닫기   (기록: /JoyLauncher/emulators.txt)")), W / 2, by + bh - 34, m.dim, bw - 40, 1, 0, 0, kScrollMsg);
}

static bool Adjustable(MenuAct m) {
    return m == MenuAct::Language || m == MenuAct::Effects || m == MenuAct::EdgeFade || m == MenuAct::EdgeFadeLevel || m == MenuAct::BgmVolume || m == MenuAct::BgmOrder || m == MenuAct::SwapAB ||
           m == MenuAct::Overlay || m == MenuAct::Video || m == MenuAct::Sort;
}

// 항목을 고르는 창 (옵션 창, BGM 창). bw: 창 너비, sub: 옵션의 분류 창 (B = 뒤로)
static void RenderPopup(App &a, const char *title, const std::vector<MenuItem> &items, int *selVar, int bw, bool sub = false) {
    const int selIdx = *selVar;
    int n = (int)items.size();
    int rows = std::min(n, (H - 16 - 110) / kRowH);  // 화면에 다 안 들어가면 커서를 따라 넘김
    int top = MenuTop(title, selIdx, rows, n);
    int bh = 110 + rows * kRowH;
    bw = PopW(bw);
    int bx = (W - bw) / 2, by = std::max(8, (H - bh) / 2);
    MenuStyle m = Menu();
    MenuPanel(a, m, bx, by, bw, bh);
    DrawText(a, a.fBig, title, W / 2, by + 16, m.title, 0, 1);
    for (int i = top; i < top + rows; i++) {
        int y = by + 66 + (i - top) * kRowH;
        bool sel = i == selIdx;
        if (items[i].act != MenuAct::Info) MenuTouchRow(i, bx, y, bw);
        if (sel) MenuSel(a, m, bx + 16, y - 4, bw - 32, kRowH);
        SDL_Color c = items[i].on ? m.on : sel ? m.selText : m.dim;
        bool cat = OptCatOf(items[i].act) > 0;  // 분류: 오른쪽 끝에 ▶
        bool adj = sel && gTouchUi && Adjustable(items[i].act);  // 터치로 쓸 때: 고른 줄 오른쪽에 누를 수 있는 ◀ ▶
        DrawText(a, a.fList, items[i].label, bx + 32, y + 4, c, bw - (adj ? 196 : cat ? 104 : 64), 0, 0, 0, sel ? kScroll : 0);
        if (adj) {
            DrawText(a, a.fList, "◀", bx + bw - 118, y + 4, c, 0, 1);
            DrawText(a, a.fList, "▶", bx + bw - 54, y + 4, c, 0, 1);
            TouchAddButton(12, {bx + bw - 148, y - 4, 62, kRowH});
            TouchAddButton(14, {bx + bw - 86, y - 4, 62, kRowH});
        }
        if (cat) DrawText(a, a.fList, "▶", bx + bw - 56, y + 4, c);
    }
    bool adjustable = selIdx >= 0 && selIdx < n && Adjustable(items[selIdx].act);
    bool opens = selIdx >= 0 && selIdx < n && OptCatOf(items[selIdx].act) > 0;
    const char *hint = sub ? (adjustable ? T("[A] 선택   ◀ ▶ 조절   [B] 뒤로") : T("[A] 선택   [B] 뒤로"))
                     : opens ? T("[A] 열기   [B] 닫기")
                     : adjustable ? T("[A] 선택   ◀ ▶ 조절   [B] 닫기") : T("[A] 선택   [B] 닫기");
    MenuTouchList(title, selVar, rows, top, n, 0);
    MenuScrollbar(a, m, bx, by, bw, rows, top, n);
    DrawHint(a, a.fInfo, PadHint(hint), W / 2, by + bh - 34, m.dim, bw - 40, 1, 0, 0, kScrollMsg);
}

// 옵션 창 (Y)
static void RenderOptions(App &a) { RenderPopup(a, OptTitle(a.optCat), OptItems(a.optCat), &a.optSel, 900, a.optCat > 0); }

// PC에서 테마 받기 (FTP): 주소·포트, 받은 것
static void RenderFtp(App &a) {
    FtpServerStatus st = FtpServerGet();
    int bw = PopW(900), bh = 520, bx = (W - bw) / 2, by = (H - bh) / 2;
    MenuStyle m = Menu();
    MenuPanel(a, m, bx, by, bw, bh, 150, 248);
    TouchLayer({bx, by, bw, bh}, false);
    DrawText(a, a.fBig, T("PC에서 테마 받기 (FTP)"), W / 2, by + 18, m.title, 0, 1);
    if (!st.running) {
        DrawText(a, a.fList, T("FTP 를 열지 못했습니다: ") + st.error, W / 2, by + 120, m.text, bw - 60, 1);
    } else {
        std::string addr = "ftp://" + st.ip + ":" + std::to_string(st.port);
        DrawText(a, a.fTitle, addr, W / 2, by + 78, m.text, bw - 40, 1);
        DrawText(a, a.fInfo, T("테마 빌더 → 파일 → 스위치로 보내기 에 위 주소·포트를 적으세요 (사용자·비밀번호 비움)"), W / 2, by + 132, m.dim, bw - 40, 1);
        DrawText(a, a.fInfo, st.client ? T("PC 연결됨") : T("PC 를 기다리는 중…"), bx + 30, by + 176, st.client ? m.on : m.dim);
        DrawText(a, a.fInfo, Fmt(T("받은 파일 %d개 · 지운 것 %d개"), st.files, st.removed), bx + bw - 30, by + 176, m.text, 0, 2);
        int y = by + 214, from = std::max(0, (int)st.log.size() - 9);
        for (int i = from; i < (int)st.log.size(); i++, y += 30) DrawText(a, a.fDesc, st.log[i], bx + 30, y, m.dim, bw - 60);
    }
    DrawHint(a, a.fInfo, PadHint(T("[B] 닫기 (받은 테마를 다시 읽음) · 이 화면이 열린 동안만 FTP 가 열립니다")), W / 2, by + bh - 40, m.dim, bw - 40, 1);
}

// 종료 확인
static void RenderExitAsk(App &a) {
    MenuStyle m = Menu();
    int py = (H - 160) / 2;  // 화면 가운데 (세로 화면 포함)
    MenuPanel(a, m, (W - PopW(600)) / 2, py, PopW(600), 160);
    DrawText(a, a.fBig, T("런처를 종료합니다"), W / 2, py + 30, m.text, PopW(600) - 40, 1);
    DrawHint(a, a.fInfo, PadHint(T("[A] 종료   [B] 돌아가기")), W / 2, py + 102, m.dim, PopW(600) - 40, 1);
}

// 롬 삭제 마지막 확인 (A50)
static void RenderDelAsk(App &a) {
    MenuStyle m = Menu();
    int bw = PopW(900), bh = 220;
    int bx = (W - bw) / 2, by = (H - bh) / 2;
    MenuPanel(a, m, bx, by, bw, bh);
    DrawText(a, a.fBig, Fmt(T("'%s' 롬을 지울까요?"), gGameCtx.title.c_str()), W / 2, by + 24, m.text, bw - 40, 1, 0, 0, kScrollMsg);
    DrawText(a, a.fInfo, a.delAsk == 2 ? T("롬·짝 파일과 이 게임의 그림·영상이 삭제됩니다 · 되돌릴 수 없습니다")
                                       : T("롬과 짝 파일(bin·트랙·디스크)이 삭제됩니다 · 되돌릴 수 없습니다"),
             W / 2, by + 84, SDL_Color{255, 120, 110, 255}, bw - 40, 1);
    DrawText(a, a.fInfo, gGameCtx.file, W / 2, by + 122, m.dim, bw - 40, 1, 0, 0, kScrollMsg);
    DrawHint(a, a.fInfo, PadHint(T("[A] 삭제   [B] 취소")), W / 2, by + bh - 44, m.dim, bw - 40, 1);
}

// 고른 세이브 백업: 복원 · 지우기
static void RenderBackupAsk(App &a) {
    MenuStyle m = Menu();
    bool del = a.backupAsk == 2;
    int bw = PopW(900), bh = 220;
    int bx = (W - bw) / 2, by = (H - bh) / 2;
    MenuPanel(a, m, bx, by, bw, bh);
    DrawText(a, a.fBig, del ? T("이 백업을 지울까요?") : T("이 백업으로 되돌릴까요?"), W / 2, by + 24, m.text, bw - 40, 1);
    DrawText(a, a.fInfo, BackupLabel(a.backupSel), W / 2, by + 84, m.text, bw - 40, 1, 0, 0, kScrollMsg);
    DrawText(a, a.fInfo, del ? T("지운 백업은 되돌릴 수 없습니다") : T("지금 세이브를 먼저 자동 백업한 뒤 덮어씁니다"), W / 2, by + 122,
             del ? SDL_Color{255, 120, 110, 255} : m.dim, bw - 40, 1);
    DrawHint(a, a.fInfo, PadHint(del ? T("[A] 삭제   [B] 취소") : T("[A] 복원   [X] 백업 지우기   [B] 취소")), W / 2, by + bh - 44, m.dim, bw - 40, 1);
}

// 롬 폴더 고르기 창
static void RenderRootPick(App &a) {
    MenuStyle m = Menu();
    int n = (int)a.rootItems.size();
    int rows = std::max(1, std::min(n, (H - 16 - 170) / kRowH));
    int bw = PopW(1100), bh = 170 + rows * kRowH;
    int bx = (W - bw) / 2, by = std::max(8, (H - bh) / 2);
    MenuPanel(a, m, bx, by, bw, bh);
    TouchLayer({bx, by, bw, bh}, false);  // 창 밖을 눌러도 닫지 않음 (처음 실행의 [B] 는 파일 관리자)
    bool firstList = a.rootFirst && a.rootDir.empty();
    bool found = firstList && n && a.rootItems[0].kind == 9;
    DrawText(a, a.fBig, firstList ? T("롬 폴더 확인") : T("롬 폴더 설정"), W / 2, by + 16, m.title, bw - 40, 1);
    std::string where = firstList ? std::string(found ? T("자동으로 찾은 롬 폴더입니다. 이대로 쓰거나, 파일 관리자에서 직접 고르세요")
                                                      : T("롬 폴더를 자동으로 찾지 못했습니다. 파일 관리자에서 ROMS 폴더를 고르세요"))
                      : a.rootDir.empty() ? a.rootSummary + T("   (roots.txt 에 저장)")
                      : a.rootDir == "\x01" ? std::string(T("앱 안에서 찾아보기: 저장소를 고르세요")) : a.rootDir;
    DrawText(a, a.fInfo, where, W / 2, by + 62, m.dim, bw - 60, 1, 0, 0, kScrollMsg);
    int top = MenuTop("root", a.rootSel, rows, n);
    for (int i = 0; i < rows && top + i < n; i++) {
        int idx = top + i;
        int y = by + 106 + i * kRowH;
        bool sel = idx == a.rootSel; MenuTouchRow(idx, bx, y, bw);
        const RootItem &it = a.rootItems[idx];
        if (sel) MenuSel(a, m, bx + 16, y - 4, bw - 32, kRowH);
        std::string label = it.label;
        if ((it.kind >= 2 && it.kind <= 5) || it.kind == 0 || it.kind == 9) {
            if (it.isSystem) label += T("   · 기종 폴더");
            else if (it.systems > 0) label += Fmt(T("   · 기종 폴더 %d개 (%s)"), it.systems, it.sysNames.c_str());
        }
        bool good = it.isSystem || it.systems > 0;
        SDL_Color c = it.kind == 11 ? m.dim : it.kind == 0 || it.kind == 5 || it.kind == 6 || it.kind == 9 ? m.title : it.kind == 4 ? m.on
                    : sel ? m.selText : good || it.kind == 7 || it.kind == 8 ? m.text : m.dim;
        DrawText(a, a.fList, label, bx + 32, y + 4, c, bw - 64, 0, 0, 0, sel ? kScroll : 0);
    }
    int kind = a.rootSel < n ? a.rootItems[a.rootSel].kind : -1;
    const char *close = a.rootDir.empty() ? (a.rootFirst ? T("[B] 나중에") : T("[B] 닫기")) : T("[B] 위로");
    std::string hint = firstList ? std::string(found ? T("[A] 이대로 사용   [B] 직접 선택 (파일 관리자)") : T("[A] 파일 관리자에서 고르기   [B] 나중에"))
                     : kind == 6 ? std::string(T("[A] 파일 관리자 열기   ")) + close
                     : kind == 8 ? std::string(T("[A] 켜기 / 끄기   ")) + close
                     : kind == 11 ? std::string(close)
                     : kind == 5 ? std::string(T("[A] 등록   ")) + close
                     : kind == 0 ? std::string(T("[A] 이 폴더 사용   ")) + close
                     : kind == 2 ? std::string(T("[A] 열기   [X] 이 폴더 사용   ")) + close
                     : kind == 4 ? std::string(T("[A] 열기   [X] 등록 해제   ")) + close
                                 : std::string(T("[A] 열기   ")) + close;
    MenuTouchList("root", &a.rootSel, rows, top, n, firstList ? 2 : 0);
    MenuScrollbar(a, m, bx, by, bw, rows, top, n, 102);
    DrawHint(a, a.fInfo, PadHint(hint), W / 2, by + bh - 40, m.dim, bw - 40, 1);
}

// 업데이트 창: 새 버전이면 [A] 로 apk 를 받아 설치 화면을 연다 (v1.6.3, 처음엔 설치 허용 설정), [X] 는 브라우저로 릴리스 페이지
static void RenderUpdateLink(App &a) {
    MenuStyle m = Menu();
    int bw = PopW(960), bh = 350, bx = (W - bw) / 2, by = (H - bh) / 2;
    MenuPanel(a, m, bx, by, bw, bh);
    bool newer = gUpdateFound && !gUpdate.version.empty();
    std::string title = newer ? Fmt(T("새 버전 v%s 이 있습니다"), gUpdate.version.c_str())
                      : !a.updErr.empty() ? std::string(T("업데이트 확인 실패"))
                                          : Fmt(T("최신 버전입니다 (v%s)"), CurrentVersion());
    DrawText(a, a.fBig, title, W / 2, by + 18, m.title, bw - 40, 1);
    DrawText(a, a.fInfo, !a.updErr.empty() ? a.updErr : Fmt(T("지금 버전: v%s"), CurrentVersion()), W / 2, by + 70, m.dim, bw - 60, 1, 0, 0,
             kScrollMsg);
    DrawText(a, a.fInfo, T("내려받는 곳 (브라우저 주소)"), W / 2, by + 112, m.dim, bw - 60, 1);
    std::string url = ReleasePageUrl(newer ? gUpdate.version : std::string());
    DrawText(a, a.fList, url, W / 2, by + 146, m.text, bw - 60, 1, 0, 0, kScrollMsg);
    if (newer) {
        DrawText(a, a.fInfo, PadHint(T("[A] 로 바로 받아 설치합니다 (설정·테마는 그대로)")), W / 2, by + 196, m.text, bw - 60, 1, 0, 0, kScrollMsg);
        DrawText(a, a.fInfo, PadHint(T("처음 한 번은 «출처를 알 수 없는 앱 설치» 허용 화면이 열립니다 · 허용 후 다시 [A]")), W / 2, by + 228, m.text, bw - 60, 1, 0, 0,
                 kScrollMsg);
        DrawText(a, a.fInfo, T("안 되면 [X] 로 브라우저에서 JoyLauncher.apk 를 받아 직접 설치하세요"), W / 2, by + 266, m.dim, bw - 60, 1, 0, 0, kScrollMsg);
        DrawHint(a, a.fInfo, PadHint(T("[A] 받아서 설치   [X] 브라우저로 열기   [B] 닫기")), W / 2, by + bh - 44, m.dim, bw - 40, 1);
    } else {
        DrawText(a, a.fInfo, T("페이지의 JoyLauncher.apk 를 받아 직접 설치하세요"), W / 2, by + 196, m.text, bw - 60, 1, 0, 0, kScrollMsg);
        DrawText(a, a.fInfo, T("덮어 설치하면 /JoyLauncher 의 설정·테마는 그대로입니다"), W / 2, by + 228, m.text, bw - 60, 1, 0, 0, kScrollMsg);
        DrawHint(a, a.fInfo, PadHint(T("[A] 브라우저로 열기   [B] 닫기")), W / 2, by + bh - 44, m.dim, bw - 40, 1);
    }
}

static void Render(App &a);

// 오래 걸리는 작업(내려받기) 도중: 쌓인 입력을 비우며 취소 버튼(B, A·B 를 바꿨으면 A)·뒤로·Esc 가 있었는지
static bool gTouchCancels = true;
static bool PollCancel() {
    bool cancel = false;
    ReplayWindowEvents();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) cancel = true;
        if (e.type == SDL_CONTROLLERBUTTONDOWN &&
            e.cbutton.button == (gSwapAB ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B))
            cancel = true;
        if (e.type == SDL_KEYDOWN && (e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_AC_BACK)) cancel = true;
        if (e.type == SDL_FINGERDOWN && gTouchCancels) cancel = true;  // 컨트롤러 없이 터치만 쓰는 기기: 화면을 누르면 멈춤
    }
    return cancel;
}

// 게임 목록: 저장해 둔 목록(library.cache)이 유효하면 그대로 쓰고, 아니면(또는 force) 롬 폴더를 다시 읽어 저장
static std::vector<std::string> gRoots;

// 카테고리 맨 앞에 "즐겨찾기" (즐겨찾기가 있을 때만). keepPos: 지금 보고 있는 카테고리 번호를 맞춰 줌
static void RebuildFavorites(App &a, bool keepPos) {
    bool had = !a.cols.empty() && a.cols[0].virt && a.cols[0].shortName == "favorites";
    if (had) a.cols.erase(a.cols.begin());
    Collection fav;
    fav.name = "즐겨찾기";
    fav.sortBy = "000";
    fav.shortName = "favorites";
    fav.virt = true;
    std::set<std::string> seen;
    for (const auto &c : a.cols)
        for (const auto &g : c.games)
            if (gFavSet.count(g.file) && seen.insert(g.file).second) fav.games.push_back(g);
    bool has = !fav.games.empty();
    if (has) a.cols.insert(a.cols.begin(), fav);
    if (!keepPos) return;
    int shift = (has ? 1 : 0) - (had ? 1 : 0);
    if (had && a.col == 0 && !has) {  // 즐겨찾기를 모두 빼서 카테고리가 사라짐
        a.mode = Mode::Categories;
        a.col = a.catSel = 0;
        a.sel = a.top = 0;
    } else if (!(had && a.col == 0)) {
        a.col = std::max(0, a.col + shift);
    }
    a.catSel = std::max(0, a.catSel + shift);
}

// "앱 즐겨찾기": 앱 목록에서 고른 앱. 카테고리 목록 맨 위(즐겨찾기 바로 아래), 하나라도 있을 때만.
// keepPos: 보던 카테고리·커서를 그대로 (그 카테고리가 사라졌으면 카테고리 목록으로)
static void RebuildAppFavorites(App &a, bool keepPos) {
    auto key = [&](int i) {
        return i >= 0 && i < (int)a.cols.size() ? a.cols[i].shortName + "\x1f" + a.cols[i].name : std::string();
    };
    std::string colKey = key(a.col), catKey = key(a.catSel);
    a.cols.erase(std::remove_if(a.cols.begin(), a.cols.end(),
                                [](const Collection &c) { return c.virt && c.shortName == "hbfav"; }),
                 a.cols.end());
    if (!gAppFav.empty()) {
        Collection hb = AppsFavorites(gAppFav, gHome + "/cache");
        if (!hb.games.empty()) {
            int pos = !a.cols.empty() && a.cols[0].virt && a.cols[0].shortName == "favorites" ? 1 : 0;
            a.cols.insert(a.cols.begin() + pos, hb);
        }
    }
    if (!keepPos) return;
    if (a.cols.empty()) {
        a.mode = Mode::Categories;
        a.col = a.catSel = a.sel = a.top = 0;
        return;
    }
    auto find = [&](const std::string &k) {
        for (int i = 0; i < (int)a.cols.size(); i++)
            if (key(i) == k) return i;
        return -1;
    };
    int c = find(colKey), s = find(catKey);
    if (c < 0) {
        a.mode = Mode::Categories;
        a.col = std::min(a.col, (int)a.cols.size() - 1);
        a.sel = a.top = 0;
    } else {
        a.col = c;
    }
    a.catSel = s >= 0 ? s : std::min(a.catSel, (int)a.cols.size() - 1);
    a.sel = std::min(a.sel, std::max(0, (int)CurCol(a).games.size() - 1));
}

// 쌓여 있는 버튼·키·터치 입력 버리기 (컨트롤러 연결·화면 사건은 그대로)
static void FlushInputs() {
    TouchReset();
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_KEYDOWN, SDL_TEXTINPUT);
    SDL_FlushEvents(SDL_JOYAXISMOTION, SDL_JOYBUTTONUP);
    SDL_FlushEvents(SDL_CONTROLLERAXISMOTION, SDL_CONTROLLERBUTTONUP);
    SDL_FlushEvents(SDL_FINGERDOWN, SDL_FINGERMOTION);
    SDL_FlushEvents(SDL_MOUSEMOTION, SDL_MOUSEWHEEL);
}

// 롬 폴더가 저장된 목록과 같은지 확인이 끝났는지 (v2.0: 확인은 뒤에서 함, libwatch)
static bool gLibChecked = false;

static void LoadGames(App &a, bool force, std::string &log) {
    LibWatchStop();
    std::string cache = gHome + "/library.cache";
#ifdef __ANDROID__
    const bool now = false;
#else
    const bool now = gShotMode;  // 스냅샷: 그 자리에서 확인까지 끝냄
#endif
    Uint32 tSig = SDL_GetTicks();
    std::string base = LibrarySignatureBase(gRoots), cb, cf;
    SDL_Log("[time] signature base %u ms", SDL_GetTicks() - tSig);
    bool watch = false;
    bool have = !force && ReadCacheSignature(cache, cb, cf) && cb == base;
    Uint32 tCache = SDL_GetTicks();
    if (have && !now && LoadLibraryCache(cache, cb + "\t" + cf, a.cols)) {
        // 저장된 목록을 먼저 보여 주고 롬 폴더 확인(수 초)은 뒤에서. 달라졌으면 주 루프가 다시 읽음
        log += "[cache first] " + cache + "\n";
        SDL_Log("[time] cache load %u ms", SDL_GetTicks() - tCache);
        gLibChecked = false;
        watch = true;  // 확인은 아래에서 목록을 다 만든 뒤에 시작
    } else {
        if (a.r && !gShotMode) {
            // 안드로이드: 그린 첫 장이 화면에 안 나올 때가 있어(겹 버퍼) 몇 번 그려 둔다 — 안 그러면 다 읽을 때까지 검은 화면
            for (int i = 0; i < 3; i++) {
                SDL_PumpEvents();
                SDL_SetRenderDrawColor(a.r, 16, 16, 22, 255);
                SDL_RenderClear(a.r);
                DrawText(a, a.fBig, T("게임 목록을 읽는 중..."), W / 2, 300, kWhite, 0, 1);
                DrawText(a, a.fInfo, T("처음 한 번만 오래 걸립니다. 이후에는 저장된 목록을 바로 씁니다."), W / 2, 360, kGrey, 0, 1);
                SDL_RenderPresent(a.r);
            }
        }
        std::string folder = LibraryFolderSignature(gRoots);
        if (have && folder == cf && LoadLibraryCache(cache, cb + "\t" + cf, a.cols)) {
            log += "[cache] " + cache + "\n";
        } else {
            // 그림 캐시 비우기: 읽기에 실패했던 그림(새로 넣은 파일일 수 있음)도 다시 읽게
            a.images.Clear();
            a.thumbs.Clear();
            Uint32 t0 = SDL_GetTicks();
            a.cols = LoadLibrary(gRoots, log);
            SaveLibraryCache(cache, base + "\t" + folder, a.cols);
            log += "[scan] " + std::to_string(SDL_GetTicks() - t0) + " ms\n";
        }
        gLibChecked = true;
    }
#ifdef JOY_BUILDER
    gBaseCols = a.cols;
#endif
    LoadCustomCategories();
    ApplyCustomCategories(a.cols);
    EmuLearnCores(a.cols);
    BuildMenu();
    a.viewSig = 0;
    a.col = std::max(0, std::min(a.col, (int)a.cols.size() - 1));
    RebuildAppFavorites(a, false);
    RebuildFavorites(a, false);
    a.viewSig = 0;
    a.col = std::max(0, std::min(a.col, (int)a.cols.size() - 1));  // 카테고리가 줄었을 때
    if (watch) LibWatchStart(gRoots, cf);
}

static void RenderBody(App &a) {
    TouchFrameBegin();
    ImgPump(a.r);
    MarqueeNextFrame();
    if (a.cols.empty()) {
        HintScope touch;
        Frame(a, "Joy Launcher", PadHint(T("[A] 롬 폴더 고르기     [B] 종료     [X] BGM     [Y] 옵션")));
        DrawText(a, a.fBig, T("게임 목록이 없습니다"), W / 2, 280, kWhite, 0, 1);
        DrawText(a, a.fInfo, PadHint(T("[A] 를 눌러 게임(롬)이 든 폴더를 고르세요 — 고른 폴더는 다음에도 그대로 씁니다")), W / 2, 340, kGrey, W - 100, 1);
        DrawText(a, a.fInfo, T("저장소의 ROMs·Roms·roms 폴더와 페가수스·ES-DE 의 롬 폴더는 자동으로 찾습니다"), W / 2, 376, kGrey, W - 100, 1);
    } else if (a.mode == Mode::Categories) {
        RenderCategories(a);
    } else {
        RenderGames(a);
    }
    if (a.optPick) RenderOptions(a);
    if (a.bgmPick) RenderPopup(a, T("BGM · 소리 설정"), gBgmMenu, &a.bgmSel, PopW(760));
    if (a.themePick) RenderThemePick(a);
    if (a.packPick) RenderPackPick(a);
    if (a.appPick) RenderAppPick(a);
    if (a.emuPick) RenderEmuPick(a);
    if (a.exitAsk) RenderExitAsk(a);
    if (a.delAsk) RenderDelAsk(a);
    if (a.backupAsk) RenderBackupAsk(a);
    if (a.updLink) RenderUpdateLink(a);
    if (a.rootPick) RenderRootPick(a);
    if (a.ftpOpen) RenderFtp(a);
    if (a.messageModal) {  // 여러 줄 ("\n") 이면 줄마다 (한 줄이면 예전 자리 그대로)
        std::vector<std::string> lines;
        std::stringstream ss(a.message);
        for (std::string l; std::getline(ss, l, '\n');) lines.push_back(l);
        int n = std::max(1, (int)lines.size()), lh = 40, boxH = 100 + n * lh, top = H / 2 - 10 - boxH / 2;  // 화면 가운데 (세로 화면 포함)
        Fill(a, 0, 0, W, H, {0, 0, 0, 120});
        TouchLayer({0, 0, W, H});
        TouchAddButton(1, {0, 0, W, H});  // 아무 데나 누르면 닫힘
        NoticeBox(a, Menu(), (W - PopW(800)) / 2, top, PopW(800), boxH, a.messageColor);
        for (int i = 0; i < (int)lines.size(); i++)
            DrawText(a, i ? a.fInfo : a.fList, lines[i], W / 2, top + 30 + i * lh + (i ? 4 : 0), kWhite, PopW(800) - 40, 1, 0, 0, kScrollMsg);
        DrawHint(a, a.fInfo, PadHint(a.messageHint.empty() ? std::string(T("[B] 닫기")) : a.messageHint), W / 2, top + 50 + n * lh, kWhite, 0, 1);
    } else if (!a.message.empty() && SDL_GetTicks() < a.messageUntil) {
        // 여러 줄 알림 ("\n" 으로 나눔): 줄마다 가운데 정렬, 한 번에 보이게
        std::vector<std::string> lines;
        std::stringstream ss(a.message);
        for (std::string l; std::getline(ss, l, '\n');) lines.push_back(l);
        int n = std::max(1, (int)lines.size()), lh = 40;
        int boxH = 50 + n * lh, top = H / 2 - 15 - boxH / 2;  // 화면 가운데 (세로 화면 포함)
        NoticeBox(a, Menu(), (W - PopW(800)) / 2, top, PopW(800), boxH, a.messageColor);
        for (int i = 0; i < n; i++)
            DrawText(a, a.fList, lines[i], W / 2, top + 30 + i * lh - (n > 1 ? 5 : 0), kWhite, PopW(800) - 40, 1, 0, 0, kScrollMsg);
    }
}

// 한 화면 그리기. 반사(reflect) 요소가 있는 화면은 그린 것을 다시 읽어야 해서 그림 한 장(실제 해상도)에 그린 뒤 화면으로 옮김.
// 화면 전환 효과가 켜져 있으면 RenderFrame 이 이미 그림에 그리고 있으므로 그대로
static void Render(App &a) {
    bool need = false;
    if (!a.cols.empty() && !SDL_GetRenderTarget(a.r) && !gSceneFailed)
        for (const Elem &e : (a.mode == Mode::Categories ? gTheme.layout.categories : gTheme.layout.games).elems)
            if (e.type == ElemType::Reflect && e.visible) need = true;
    int pw = ToPx(W), ph = ToPx(H);
    if (need && (!gScene || gSceneW != pw || gSceneH != ph)) {
        if (gScene) SDL_DestroyTexture(gScene);
        gScene = SDL_CreateTexture(a.r, TargetFormat(a.r), SDL_TEXTUREACCESS_TARGET, pw, ph);
        gSceneW = pw;
        gSceneH = ph;
        if (!gScene) gSceneFailed = true;
        else SDL_SetTextureBlendMode(gScene, SDL_BLENDMODE_NONE);
    }
    if (!need || !gScene || SDL_SetRenderTarget(a.r, gScene) != 0) {
        RenderBody(a);
        return;
    }
    if (gScale != 1.0f) SDL_RenderSetLogicalSize(a.r, W, H);
    RenderBody(a);
    SDL_SetRenderTarget(a.r, nullptr);
    SDL_RenderCopy(a.r, gScene, nullptr, nullptr);
}

// 화면 전환 효과 (layout.txt [theme] transition): 직전 화면을 한 장으로 남겨 새 화면과 섞거나 밀어냄.
// out: 최종으로 그릴 곳 (nullptr = 화면). 전환이 없으면 그대로 Render
static SDL_Texture *gTrCur = nullptr, *gTrPrev = nullptr;
static Uint32 gTrAt = 0;
static int gTrDir = 1, gTrCol = -1, gTrView = 0;
static Mode gTrMode = Mode::Categories;
static bool gTrInit = false, gTrPrevOk = false;
static void ApplyCanvas(App &a);
static void RenderFrame(App &a, SDL_Texture *out) {
    ApplyCanvas(a);
    const Layout &l = gTheme.layout;
    bool on = l.transition > 0 && l.transitionMs > 0 && AnimOn();
    if (!on) {
        gTrInit = false;
        SDL_SetRenderTarget(a.r, out);
        Render(a);
        return;
    }
    if (!gTrCur) {
        Uint32 tf = TargetFormat(a.r);
        gTrCur = SDL_CreateTexture(a.r, tf, SDL_TEXTUREACCESS_TARGET, ToPx(W), ToPx(H));
        gTrPrev = SDL_CreateTexture(a.r, tf, SDL_TEXTUREACCESS_TARGET, ToPx(W), ToPx(H));
        if (!gTrCur || !gTrPrev) {  // 렌더 대상 그림을 못 만들면 전환 없이
            gTheme.layout.transition = 0;
            SDL_SetRenderTarget(a.r, out);
            Render(a);
            return;
        }
    }
    Uint32 now = SDL_GetTicks();
    if (gTrInit && (a.mode != gTrMode || (a.mode == Mode::Games && (a.col != gTrCol || a.view != gTrView)))) {
        std::swap(gTrCur, gTrPrev);  // 직전 프레임 = 지난 화면
        gTrPrevOk = true;
        gTrAt = now;
        int n = std::max(1, (int)a.cols.size());
        if (a.mode != gTrMode) gTrDir = a.mode == Mode::Games ? 1 : -1;
        else if (a.col != gTrCol) gTrDir = ((a.col - gTrCol + n) % n) == 1 ? 1 : -1;
        else gTrDir = ((a.view - gTrView + 3) % 3) == 1 ? 1 : -1;
    }
    gTrInit = true;
    gTrMode = a.mode;
    gTrCol = a.col;
    gTrView = a.view;
    SDL_SetRenderTarget(a.r, gTrCur);
    if (gScale != 1.0f) SDL_RenderSetLogicalSize(a.r, W, H);  // 이 그림 안에서도 1280x720 좌표로
    Render(a);
    SDL_SetRenderTarget(a.r, out);
    float t = (now - gTrAt) / (float)l.transitionMs;
    SDL_SetTextureBlendMode(gTrCur, SDL_BLENDMODE_NONE);
    if (gTrPrevOk && t < 1.0f) {
        float k = Ease(t);
        SDL_SetTextureBlendMode(gTrPrev, SDL_BLENDMODE_NONE);
        if (l.transition == 1) {
            SDL_RenderCopy(a.r, gTrPrev, nullptr, nullptr);
            SDL_SetTextureBlendMode(gTrCur, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(gTrCur, (Uint8)(255 * k));
            SDL_RenderCopy(a.r, gTrCur, nullptr, nullptr);
            SDL_SetTextureAlphaMod(gTrCur, 255);
        } else if (l.transition == 3) {
            // rise (better-motion): 새 화면이 8px 옮겨 오며 나타남(감속), 지난 화면은 더 짧게(60%) 사라짐
            int dy = (int)lroundf(gTrDir * 8 * (1 - k));
            float kx = Ease(std::min(1.0f, t / 0.6f));
            SDL_RenderCopy(a.r, gTrCur, nullptr, nullptr);
            SDL_Rect cr = {0, dy, W, H};
            SDL_RenderCopy(a.r, gTrCur, nullptr, &cr);
            SDL_SetTextureBlendMode(gTrPrev, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(gTrPrev, (Uint8)(255 * (1 - kx)));
            SDL_RenderCopy(a.r, gTrPrev, nullptr, nullptr);
            SDL_SetTextureAlphaMod(gTrPrev, 255);
        } else {
            int off = (int)(W * k);
            SDL_Rect pr = {-gTrDir * off, 0, W, H}, cr = {gTrDir * (W - off), 0, W, H};
            SDL_RenderCopy(a.r, gTrPrev, nullptr, &pr);
            SDL_RenderCopy(a.r, gTrCur, nullptr, &cr);
        }
    } else {
        SDL_RenderCopy(a.r, gTrCur, nullptr, nullptr);
    }
}

static void Clamp(App &a) {
    if (a.cols.empty()) return;
    int total = (int)a.cols.size();
    a.catSel = std::max(0, std::min(a.catSel, total - 1));
    a.optSel = std::max(0, std::min(a.optSel, (int)OptItems(a.optCat).size() - 1));
    // 목록 맨 위 항목(top)은 열 수의 배수 (격자는 줄 단위로 넘김).
    // 한 화면을 넘는 목록은 선택 줄을 화면 가운데에 고정하고 목록이 움직임.
    // 처음·끝에서는 목록이 멈추고 선택이 위·아래 끝까지 감
    auto keep = [](int sel, int &top, int n, bool games) {
        int cols, rows;
        ScreenGeom(games, cols, rows);
        int lines = (std::max(n, 1) + cols - 1) / cols;
        int maxTop = std::max(0, lines - rows);
        top = std::max(0, std::min(sel / cols - rows / 2, maxTop)) * cols;
    };
    keep(a.catSel, a.catTop, total, false);
    int n = (int)CurCol(a).games.size();
    a.sel = std::max(0, std::min(a.sel, n - 1));
    keep(a.sel, a.top, n, true);
}

// 테마의 layout.txt 에 문제가 있으면 알림 (자세한 내용은 테마 폴더의 layout_errors.txt)
static void LayoutNotice(App &a) {
    if (gTheme.layout.problems.empty()) return;
    a.message = Fmt(T("테마 layout.txt 에 문제가 %d건 있습니다\n테마 폴더의 layout_errors.txt 를 확인하세요"), (int)gTheme.layout.problems.size());
    a.messageColor = {120, 40, 40, 240};
    a.messageUntil = SDL_GetTicks() + 5000;
}

// 선택이 화면 가운데쯤 오도록 하는 맨 위 항목
static int CenterTop(int sel, bool games) {
    int cols, rows;
    ScreenGeom(games, cols, rows);
    return std::max(0, sel / cols - rows / 2) * cols;
}

// 방향키로 옮긴 선택. 한 줄 목록: ▲▼ 한 칸, ◀▶ 한 쪽. 격자: ▲▼ 한 줄, ◀▶ 한 칸 (끝에서는 그대로)
static int MoveSel(int sel, int n, bool games, int b) {
    int cols, rows;
    ScreenGeom(games, cols, rows);
    // 캐러셀: 방향대로 한 칸, 다른 방향은 보이는 칸 수만큼
    if (const Elem *l = (games ? gTheme.layout.games : gTheme.layout.categories).List()) {
        if (l->style == 1 && l->flow == 1) {  // 옆으로 넘기는 격자: ◀▶ 한 열, ▲▼ 같은 열 안에서 한 칸
            if (b == 12) return sel >= rows ? sel - rows : sel;
            if (b == 14) return sel + rows < n ? sel + rows : sel / rows < (n - 1) / rows ? n - 1 : sel;
            if (b == 13) return sel % rows > 0 ? sel - 1 : sel;
            return sel % rows < rows - 1 && sel + 1 < n ? sel + 1 : sel;
        }
        if (l->style == 2) {
            bool hz = l->direction == 0;
            int page = std::max(1, l->visibleItems);
            if (b == (hz ? 12 : 13)) return sel - 1;
            if (b == (hz ? 14 : 15)) return sel + 1;
            if (b == (hz ? 13 : 12)) return sel - page;
            return sel + page;
        }
    }
    if (cols <= 1) return sel + (b == 13 ? -1 : b == 15 ? 1 : b == 12 ? -rows : rows);
    if (b == 12) return sel - 1;
    if (b == 14) return sel + 1;
    if (b == 13) return sel >= cols ? sel - cols : sel;
    if (sel + cols < n) return sel + cols;
    return sel / cols < (n - 1) / cols ? n - 1 : sel;  // 아랫줄이 짧으면 그 줄의 마지막 칸으로
}

// 화면 위치 저장. resume: 게임(또는 메뉴의 프로그램)을 실행하러 나갈 때만 true
//   -> 돌아왔을 때 그 위치로 복귀. 종료(HOME) 후 다시 켜면 맨 처음 화면(카테고리 목록 맨 위)
static void SaveState(App &a, bool resume = false) {
    if (a.cols.empty()) return;
    mkdir(gHome.c_str(), 0777);
    const std::vector<Game> &games = CurCol(a).games;
    std::string file = a.sel >= 0 && a.sel < (int)games.size() ? games[a.sel].file : std::string();
    int col = a.col, cat = a.catSel;
    if (InSearch(a) && a.col == (int)a.cols.size() - 1) {  // 검색 결과: 그 게임의 원래 카테고리로 적음
        col = 0;
        for (int i = 0; i < (int)a.cols.size() - 1; i++) {
            if (a.cols[i].virt) continue;
            const auto &v = a.cols[i].games;
            if (std::any_of(v.begin(), v.end(), [&](const Game &g) { return g.file == file; })) { col = i; break; }
        }
        cat = col;
    }
    std::ostringstream o;
    o << a.cols[col].name << "\n"
      << file << "\n"
      << (a.mode == Mode::Games ? "games" : "categories") << "\n"
      << cat << "\n"
      << (resume ? "resume" : "") << "\n";
    SafeWrite(gHome + "/state.txt", o.str());
}

// always: 실행 후 복귀가 아니어도 위치 복원 (목록 새로 고침 등)
static bool LoadState(App &a, bool always = false) {
    std::ifstream in(gHome + "/state.txt");
    std::string cn, file, mode, cat, resume;
    if (!std::getline(in, cn) || !std::getline(in, file)) return false;
    std::getline(in, mode);
    std::getline(in, cat);
    std::getline(in, resume);
    if (!always && resume != "resume") return false;
    bool found = false;
    for (size_t i = 0; i < a.cols.size(); i++) {
        if (a.cols[i].name != cn) continue;
        found = true;
        a.col = a.catSel = (int)i;
        const std::vector<Game> &games = CurCol(a).games;  // 정렬·보기가 적용된 순서
        a.sel = std::max(0, std::min(a.sel, (int)games.size() - 1));
        for (size_t j = 0; j < games.size(); j++)
            if (games[j].file == file) a.sel = (int)j;
        a.mode = mode == "games" ? Mode::Games : Mode::Categories;
    }
    if (!found) {  // 보던 카테고리가 없어짐
        a.mode = Mode::Categories;
        a.sel = a.top = 0;
    }
    // 카테고리 화면에서 나갔으면(옵션의 RetroArch 등) 그 카테고리 줄로
    if (a.mode == Mode::Categories && !cat.empty()) {
        int cs = atoi(cat.c_str());
        if (cs >= 0 && cs < (int)a.cols.size()) a.catSel = cs;
    }
    a.top = CenterTop(a.sel, true);
    a.catTop = CenterTop(a.catSel, false);
    return true;
}

// 실행 기록: /JoyLauncher/launch_log.txt 에 최근 kLogMax 개만 (최신이 위)
static const size_t kLogMax = 20;

// what: 실행한 에뮬레이터·앱과 인텐트 인자, how: 그렇게 정한 근거
static void LogLaunch(const App &a, const Game &g, const std::string &what, const std::string &how, const std::string &result) {
    std::string path = gHome + "/launch_log.txt";
    std::vector<std::string> entries;
    {
        std::ifstream in(path, std::ios::binary);
        std::string line, cur;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("[", 0) == 0 && !cur.empty()) {
                entries.push_back(cur);
                cur.clear();
            }
            if (line.rfind("[", 0) == 0 || !cur.empty()) {
                if (!line.empty()) cur += line + "\n";
            }
        }
        if (!cur.empty()) entries.push_back(cur);
    }
    char when[32] = "?";
    time_t now = time(nullptr);
    if (struct tm *t = localtime(&now)) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", t);
    std::string e = std::string("[") + when + "] " + g.title + "\n";
    // 게임이 하나도 없어도 앱 목록에서 앱을 실행할 수 있다: 카테고리가 없을 수 있음
    e += T("  카테고리: ") + (a.cols.empty() ? std::string("-") : T(a.cols[std::max(0, std::min(a.col, (int)a.cols.size() - 1))].name)) + "\n";
    e += T("  롬 파일: ") + g.file + "\n";
    e += T("  목록의 에뮬레이터: ") + (g.metaCore.empty() ? std::string(T("(메타데이터에 없음)")) : g.metaCore) + "\n";
    e += T("  선택 방법: ") + (how.empty() ? std::string("?") : T(how)) + "\n";
    e += T("  실행: ") + (what.empty() ? std::string(T("(없음)")) : what) + "\n";
    e += T("  결과: ") + result + "\n";
    entries.insert(entries.begin(), e);
    if (entries.size() > kLogMax) entries.resize(kLogMax);
    std::ostringstream o;
    o << Fmt(T("# Joy Launcher 실행 기록 (최근 %d개, 최신이 위)"), (int)kLogMax) << "\n\n";
    for (const auto &s : entries) o << s << "\n";
    SafeWrite(path, o.str());
}

static void Notice(App &a, const std::string &text, SDL_Color color, Uint32 ms) {
    a.message = text;
    a.messageColor = color;
    a.messageUntil = SDL_GetTicks() + ms;
}
static const SDL_Color kMsgRed = {120, 40, 40, 240}, kMsgGreen = {40, 100, 60, 240}, kMsgBlue = {60, 70, 120, 240};

// 에뮬레이터를 고를 때 쓰는 정보: 열린 카테고리와 롬 폴더들
static LaunchCtx MakeLaunchCtx(App &a, const Game *g) {
    LaunchCtx c;
    c.game = g;
    if (!a.cols.empty()) {
        int ci = std::max(0, std::min(a.col, (int)a.cols.size() - 1));
        if (InSearch(a) && ci == (int)a.cols.size() - 1 && g)  // 검색 결과: 그 게임의 원래 카테고리로 ("검색: ps2" 를 기종으로 읽지 않게)
            for (int i = 0; i + 1 < (int)a.cols.size(); i++) {
                const auto &v = a.cols[i].games;
                if (!a.cols[i].virt && std::any_of(v.begin(), v.end(), [&](const Game &x) { return x.file == g->file; })) { ci = i; break; }
            }
        const Collection &col = a.cols[ci];
        c.category = col.name;
        c.shortName = col.shortName;
        c.folders = col.folders;
    }
    c.roots = gRoots;
    return c;
}

// 기록(실행 횟수·시간)이 바뀌어 정렬된 목록이 다시 만들어져도 커서는 그 게임에
static void KeepSel(App &a, const std::string &file) {
    if (a.cols.empty() || file.empty()) return;
    const std::vector<Game> &games = CurCol(a).games;
    for (int i = 0; i < (int)games.size(); i++)
        if (games[i].file == file) { a.sel = i; break; }
    Clamp(a);
}
static std::string SelFile(App &a) {
    if (a.cols.empty()) return "";
    const std::vector<Game> &games = CurCol(a).games;
    return a.sel >= 0 && a.sel < (int)games.size() ? games[a.sel].file : std::string();
}
// 실행한 게임: 횟수·시작 시각 기록
static void MarkPlayed(App &a, const std::string &file) {
    std::string cur = SelFile(a);
    CountPlay(file);
    BeginPlay(file);
    KeepSel(a, cur);
}

// 앱(앱 즐겨찾기·앱 목록의 항목) 실행. 런처는 뒤에 남아 있다가 앱을 끝내면 다시 보인다
static bool LaunchApp(App &a, const Game g) {  // 값으로: MarkPlayed 뒤에는 정렬된 목록이 다시 만들어짐
    if (gDemo) {
        Notice(a, T("데모: 실행 대신 알림 — ") + g.title, kMsgGreen, 2500);
        return false;
    }
    SaveState(a, true);
    VideoStop();
    std::string err;
    bool ok = AppsLaunch(g, err);
    if (ok) gVideoHoldUntil = SDL_GetTicks() + 5000;
    if (ok) MarkPlayed(a, g.file);
    else Notice(a, T("앱을 실행하지 못했습니다: ") + err, kMsgRed, 4500);
    LogLaunch(a, g, AppsKey(g.file), T("앱"), ok ? std::string(T("실행함")) : T("실패: ") + err);
    return ok;
}

// 게임 실행: 에뮬레이터를 정해(메타데이터 → 롬 폴더의 기종 → 설치된 에뮬레이터) 인텐트로 연다
static bool LaunchGame(App &a) {
    if (CurCol(a).games.empty()) return false;
    const Game g = CurCol(a).games[a.sel];  // 복사: MarkPlayed 뒤에는 정렬된 목록이 다시 만들어짐
    if (g.launch == kLaunchApp) return LaunchApp(a, g);
    LaunchCtx ctx = MakeLaunchCtx(a, &g);
    LaunchPlan plan;
    std::string err;
    if (!EmuBuildLaunch(ctx, plan, err)) {
        Notice(a, err, kMsgRed, 6000);
        LogLaunch(a, g, "", plan.how, T("실행 안 함: ") + err);
        return false;
    }
    std::string what = plan.emulator + "  |  am start";
    for (const auto &s : plan.args) what += " " + (s.find(' ') == std::string::npos ? s : "'" + s + "'");
    if (gDemo) {
        Notice(a, T("데모: 실행 대신 알림 — ") + g.title + " (" + plan.emulator + ")", kMsgGreen, 2500);
        return false;
    }
    SaveState(a, true);
    VideoStop();
    bool ok = plat::StartActivity(plan.args, err);
    if (ok) {
        gVideoHoldUntil = SDL_GetTicks() + 5000;
        MarkPlayed(a, g.file);
        Notice(a, Fmt(T("%s 실행 중…"), plan.emulator.c_str()), kMsgBlue, 2500);
    } else {
        Notice(a, Fmt(T("실행하지 못했습니다 (%s)"), plan.emulator.c_str()) + std::string("\n") + err, kMsgRed, 7000);
    }
    LogLaunch(a, g, what, plan.how, ok ? std::string(T("실행함")) : T("실패: ") + err);
    return ok;
}

// ---------------------------------------------------------------- 롬 폴더 찾기
// 줄 끝 공백·/ 를 떼고, 내부 저장소의 다른 이름(/sdcard 등)을 실제 경로로
static std::string CleanPath(std::string p) {
    while (!p.empty() && (p.back() == '\r' || p.back() == '\n' || p.back() == ' ' || p.back() == '\t')) p.pop_back();
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    size_t lead = p.find_first_not_of(" \t");
    if (lead == std::string::npos) return "";
    p = p.substr(lead);
    for (const char *alias : {"/sdcard", "/storage/self/primary", "/mnt/sdcard"}) {
        size_t n = strlen(alias);
        if (p.compare(0, n, alias) == 0 && (p.size() == n || p[n] == '/')) {
            p = plat::PrimaryStorage() + p.substr(n);
            break;
        }
    }
    return p;
}

// 롬 폴더 목록.
//   /JoyLauncher/roots.txt 에 적은 폴더 (esde=<ES-DE 폴더>, auto=off 도 여기에)
//   자동: 페가수스의 game_dirs.txt, ES-DE 설정의 롬 폴더, 저장소(내부·SD 카드)마다 ROMs·Roms·roms
static std::vector<std::string> FindRoots(const std::string &first, bool autoDefault, std::string &log) {
    std::vector<std::string> roots;
    auto add = [&](const std::string &raw, const char *why) {
        std::string p = CleanPath(raw);
        if (p.empty() || p[0] == '#' || !IsDirPath(p) || std::find(roots.begin(), roots.end(), p) != roots.end()) return;
        roots.push_back(p);
        log += "[root] " + p + " (" + why + ")\n";
        SDL_Log("[root] %s (%s)", p.c_str(), why);
    };
    bool autoFind = autoDefault;
    if (!first.empty()) add(first, "--root");
    {
        std::ifstream rf(gHome + "/roots.txt");
        std::string line;
        bool firstLine = true;
        while (std::getline(rf, line)) {
            if (firstLine && line.size() >= 3 && (unsigned char)line[0] == 0xEF) line = line.substr(3);
            firstLine = false;
            std::string t = CleanPath(line);
            if (t.empty() || t[0] == '#') continue;
            if (t.rfind("esde=", 0) == 0) { SetEsdeHint(CleanPath(t.substr(5))); continue; }
            if (t.rfind("auto=", 0) == 0) { autoFind = LowerAscii(t.substr(5)) != "off"; continue; }
            add(t, "roots.txt");
        }
    }
    std::vector<plat::Volume> vols = plat::Volumes();
    std::vector<std::string> esde;
    for (const auto &v : vols) esde.push_back(v.path + "/ES-DE");
    SetEsdeCandidates(esde);
    if (!autoFind) return roots;
    for (const auto &v : vols) {
        // 페가수스: 게임 폴더 목록 (한 줄에 폴더 하나)
        std::ifstream gd(v.path + "/pegasus-frontend/game_dirs.txt");
        for (std::string line; std::getline(gd, line);) add(line, "pegasus game_dirs.txt");
        // ES-DE: 설정에 적힌 롬 폴더
        std::ifstream es(v.path + "/ES-DE/settings/es_settings.xml", std::ios::binary);
        std::stringstream ss;
        ss << es.rdbuf();
        std::string x = ss.str();
        size_t p = x.find("name=\"ROMDirectory\"");
        if (p != std::string::npos && (p = x.find("value=\"", p)) != std::string::npos) {
            p += 7;
            add(x.substr(p, x.find('"', p) - p), "ES-DE ROMDirectory");
        }
    }
    // 저장소 맨 위와 그 한 단계 아래(예: /JY_Data/Roms)의 ROMs·Roms·roms·rom 폴더, Emulation/roms.
    // 맨 위 폴더 안에 기종 이름 폴더가 둘 이상 있으면 (예: /Games/GBA, /Games/NDS) 그 폴더도 롬 폴더로
    static const std::set<std::string> kSkip = {"android", "joylauncher", "es-de", "retroarch", "pegasus-frontend", "dcim", "lost.dir"};
    auto romName = [&](const std::string &parent, const std::string &d, const std::string &why) {
        std::string low = LowerAscii(d);
        if (low == "roms" || low == "rom") add(parent + "/" + d, why.c_str());
        if (low == "emulation") add(parent + "/" + d + "/roms", why.c_str());
    };
    for (const auto &v : vols)
        for (const auto &d : ListSubdirs(v.path)) {
            romName(v.path, d, "storage");
            std::string low = LowerAscii(d);
            if (kSkip.count(low) || low == "roms" || low == "rom" || low == "emulation") continue;
            std::string sub = v.path + "/" + d;
            int systems = 0;
            for (const auto &e : ListSubdirs(sub)) {
                romName(sub, e, "storage/" + d);
                if (*EsdeSystemName(LowerAscii(e))) systems++;  // 내장 기종 이름표 (에뮬레이터 표는 롬 폴더를 정한 뒤에 읽음)
            }
            if (systems >= 2) add(sub, "storage: 기종 폴더 모음");
        }
    return roots;
}

// ---- roots.txt 읽고 쓰기 (롬 폴더 고르기 창)
static std::vector<std::string> RootsTxtLines() {
    std::vector<std::string> lines;
    std::ifstream in(gHome + "/roots.txt", std::ios::binary);
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        lines.push_back(l);
    }
    if (!lines.empty() && lines[0].size() >= 3 && (unsigned char)lines[0][0] == 0xEF) lines[0] = lines[0].substr(3);
    return lines;
}
static bool IsRootsTxtFolder(const std::string &line) {
    std::string t = CleanPath(line);
    return !t.empty() && t[0] != '#' && t.rfind("esde=", 0) != 0 && t.rfind("auto=", 0) != 0;
}
static std::vector<std::string> RootsTxtFolders() {
    std::vector<std::string> out;
    for (const auto &l : RootsTxtLines())
        if (IsRootsTxtFolder(l)) out.push_back(CleanPath(l));
    return out;
}
static bool RootsTxtWrite(const std::vector<std::string> &lines) {
    std::string out;
    for (const auto &l : lines) out += l + "\r\n";
    return SafeWrite(gHome + "/roots.txt", out);
}
// 폴더 한 줄 더하기 (이미 있으면 그대로). 파일이 없으면 설명 머리말부터
static bool RootsTxtAdd(const std::string &path) {
    std::string p = CleanPath(path);
    for (const auto &f : RootsTxtFolders())
        if (f == p) return true;
    std::vector<std::string> lines = RootsTxtLines();
    if (lines.empty()) lines = {"# Joy Launcher 롬 폴더 / ROM folders (한 줄에 폴더 하나 / one folder per line)"};
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    lines.push_back(p);
    return RootsTxtWrite(lines);
}
static bool RootsTxtRemove(const std::string &path) {
    std::string p = CleanPath(path);
    std::vector<std::string> lines = RootsTxtLines(), keep;
    for (const auto &l : lines)
        if (!(IsRootsTxtFolder(l) && CleanPath(l) == p)) keep.push_back(l);
    return keep.size() == lines.size() ? true : RootsTxtWrite(keep);
}

// roots.txt 의 auto= (없으면 켜짐)
static bool RootsTxtAutoOn() {
    bool on = true;
    for (const auto &l : RootsTxtLines()) {
        std::string t = CleanPath(l);
        if (t.rfind("auto=", 0) == 0) on = LowerAscii(t.substr(5)) != "off";
    }
    return on;
}
static bool RootsTxtSetAuto(bool on) {
    std::vector<std::string> lines = RootsTxtLines(), keep;
    for (const auto &l : lines)
        if (CleanPath(l).rfind("auto=", 0) != 0) keep.push_back(l);
    if (keep.empty()) keep = {"# Joy Launcher 롬 폴더 / ROM folders (한 줄에 폴더 하나 / one folder per line)"};
    while (!keep.empty() && keep.back().empty()) keep.pop_back();
    if (!on) keep.push_back("auto=off");
    return RootsTxtWrite(keep);
}
// 폴더가 있는 저장소: 내장 / SD 카드 (번호) / 기타
static std::string RootPlace(const std::string &path) {
    for (const auto &v : plat::Volumes())
        if (path == v.path || path.rfind(v.path + "/", 0) == 0) return v.primary ? T("내장") : Fmt(T("SD 카드 (%s)"), v.id.c_str());
    return T("기타");
}

// 폴더 안의 기종 이름 폴더 (내장 기종 이름표). names: 앞의 몇 개
static int CountSystemDirs(const std::string &dir, std::string *names) {
    int n = 0;
    for (const auto &e : ListSubdirs(dir))
        if (*EsdeSystemName(LowerAscii(e))) {
            if (names && n < 4) *names += (n ? ", " : "") + e;
            n++;
        }
    if (names && n > 4) *names += ", …";
    return n;
}
static RootItem RootFolderItem(const std::string &label, const std::string &path, int kind) {
    RootItem it;
    it.label = label;
    it.path = path;
    it.kind = kind;
    it.isSystem = *EsdeSystemName(LowerAscii(path.substr(path.find_last_of('/') + 1))) != 0;
    it.systems = CountSystemDirs(path, &it.sysNames);
    return it;
}
// 처음 실행 확인 창: 자동으로 찾은 롬 폴더 (A 이대로 / B 직접 선택)
static void RootFirstList(App &a) {
    a.rootDir.clear();
    a.rootItems.clear();
    a.rootSel = 0;
    for (const auto &r : gRoots) a.rootItems.push_back(RootFolderItem(RootPlace(r) + ": " + r, r, 9));
    if (a.rootItems.empty()) {
        RootItem it;
        it.kind = 10;
        it.label = T("자동으로 찾은 롬 폴더가 없습니다");
        a.rootItems.push_back(it);
    }
}
// 롬 폴더 고르기 창의 목록 만들기. dir "" = 롬 폴더 설정 (등록된 폴더·자동으로 찾은 폴더·폴더 추가 …), "\x01" = 저장소 목록
static void RootBrowse(App &a, std::string dir) {  // 값으로 받음: it->path 를 넘겨도 rootItems 를 비울 때 안 사라지게
    a.rootDir = dir;
    a.rootItems.clear();
    a.rootSel = 0;
    std::vector<plat::Volume> vols = plat::Volumes();
    if (dir.empty()) {
        std::vector<std::string> reg = RootsTxtFolders();
        bool autoOn = RootsTxtAutoOn();
        auto inside = [&](const std::string &p) {  // 등록된 폴더(또는 그 안)라 이미 읽는 곳
            for (const auto &r : reg)
                if (p == r || p.rfind(r + "/", 0) == 0) return true;
            return false;
        };
        std::vector<std::string> autoShown;
        int autoInside = 0;
        if (autoOn)
            for (const auto &r : gRoots)
                if (std::find(reg.begin(), reg.end(), r) == reg.end()) {
                    if (inside(r)) autoInside++;
                    else autoShown.push_back(r);
                }
        RootItem add;
        add.kind = 6;
        add.label = T("+ 폴더 추가 (파일 관리자)");
        a.rootItems.push_back(add);
        RootItem browse;
        browse.kind = 7;
        browse.label = T("+ 폴더 추가 (앱 안에서 찾아보기 — 파일 관리자가 안 될 때)");
        a.rootItems.push_back(browse);
        RootItem autoItem;
        autoItem.kind = 8;
        autoItem.label = autoOn ? std::string(T("자동 찾기: 켜짐 — 아래 등록된 폴더 + 자동으로 찾은 폴더를 함께 씀"))
                                : std::string(T("자동 찾기: 꺼짐 — 등록된 폴더만 씀"));
        a.rootItems.push_back(autoItem);
        for (const auto &r : reg) a.rootItems.push_back(RootFolderItem(T("등록: ") + RootPlace(r) + "  " + r, r, 4));
        for (const auto &r : autoShown) a.rootItems.push_back(RootFolderItem(T("자동: ") + RootPlace(r) + "  " + r, r, 5));
        if (autoInside > 0) {
            RootItem note;
            note.kind = 11;
            note.label = Fmt(T("자동으로 찾은 폴더 %d곳은 등록된 폴더 안에 있어 이미 함께 읽습니다"), autoInside);
            a.rootItems.push_back(note);
        }
        a.rootSummary = Fmt(T("지금 쓰는 롬 폴더: 등록 %d곳 + 자동 %d곳"), (int)reg.size(), (int)(autoShown.size() + autoInside));
        if (!autoOn) a.rootSummary = Fmt(T("지금 쓰는 롬 폴더: 등록 %d곳 (자동 찾기 꺼짐)"), (int)reg.size());
        return;
    }
    if (dir == "\x01") {
        for (const auto &v : vols) {
            RootItem it;
            it.kind = 3;
            it.path = v.path;
            it.label = (v.primary ? std::string(T("내부 저장소")) : Fmt(T("SD 카드 (%s)"), v.id.c_str())) + "   " + v.path;
            a.rootItems.push_back(it);
        }
        return;
    }
    a.rootItems.push_back(RootFolderItem(T("▶ 이 폴더를 롬 폴더로 사용"), dir, 0));
    RootItem up;
    up.kind = 1;
    up.label = T(".. (위로)");
    a.rootItems.push_back(up);
    for (const auto &d : ListSubdirs(dir)) {
        if (LowerAscii(d) == "android") continue;  // 앱 데이터 (읽을 수 없음)
        a.rootItems.push_back(RootFolderItem(d, dir + "/" + d, 2));
    }
    if (a.rootItems.size() > 2) a.rootSel = 2;
}
// 위 폴더 (저장소 맨 위 → "\x01" 저장소 목록 → "" 롬 폴더 설정)
static std::string RootParent(const std::string &dir) {
    if (dir == "\x01") return "";
    for (const auto &v : plat::Volumes())
        if (v.path == dir) return "\x01";
    size_t s = dir.find_last_of('/');
    return s == std::string::npos || s == 0 ? std::string() : dir.substr(0, s);
}

// 처음 실행: APK 에 든 기본 테마(assets 의 themes/<팩>.zip)를 /JoyLauncher/themes 에 풀어 둔다.
// 설정 파일이 이미 있으면(= 처음이 아님) 하지 않는다: 사용자가 테마를 지운 것일 수 있음
// APK 에 든 기본 테마 하나(assets 의 themes/<팩>.zip)를 /JoyLauncher/themes/<팩> 에 풀기.
// 1 = 됨, 0 = 실패 (err), -1 = 앱에 없음 (err = "noasset", 데스크톱 시험판 등)
static int InstallBundledPack(const ThemePack &p, int &files, std::string &err) {
    files = 0;
    std::vector<char> zip;
    if (!plat::ReadAsset(std::string("themes/") + p.folder + ".zip", zip)) { err = "noasset"; return -1; }
    mkdir((gHome + "/themes").c_str(), 0777);
    std::string tmp = plat::PrivateDir() + "/joy_theme_tmp.zip";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) { err = "tmp"; return 0; }
    bool ok = fwrite(zip.data(), 1, zip.size(), f) == zip.size();
    if (fclose(f) != 0) ok = false;
    if (ok) ok = ExtractThemeZip(tmp, std::string(p.folder) + "/", gHome + "/themes/" + p.folder, files, err);
    else err = "write";
    remove(tmp.c_str());
    if (ok) EnsureThemeNoMedia();
    return ok ? 1 : 0;
}

// 처음 실행: APK 에 든 기본 테마를 /JoyLauncher/themes 에 풀어 둔다.
// 설정 파일이 이미 있으면(= 처음이 아님) 하지 않는다: 사용자가 테마를 지운 것일 수 있음
static void InstallBundledThemes(App &a) {
    if (!ThemeNames().empty() || std::ifstream(gHome + "/settings.txt").good()) return;
    for (const auto &p : kPacks) {
        SDL_SetRenderDrawColor(a.r, 16, 16, 22, 255);
        SDL_RenderClear(a.r);
        DrawText(a, a.fBig, T("기본 테마를 준비하는 중..."), W / 2, 300, kWhite, 0, 1);
        DrawText(a, a.fInfo, PackName(p), W / 2, 360, kGrey, 0, 1);
        SDL_RenderPresent(a.r);
        int files = 0;
        std::string err;
        if (InstallBundledPack(p, files, err) == 0) printf("bundled theme %s: %s\n", p.folder, err.c_str());
    }
}

// 닌텐도 계열 컨트롤러인지 (도움말의 [+] [-] 를 그대로 둘지, START·SELECT 로 바꿀지)
static bool IsNintendoPad(SDL_GameController *gc) {
    if (!gc) return false;
    switch (SDL_GameControllerGetType(gc)) {
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
        return true;
    default:
        break;
    }
    const char *n = SDL_GameControllerName(gc);
    std::string name = LowerAscii(n ? n : "");
    for (const char *k : {"nintendo", "joy-con", "joycon", "switch"})
        if (name.find(k) != std::string::npos) return true;
    return false;
}

static bool UpdateScale(App &a);
static void Rescale(App &a);

// 저장소 권한이 없으면 안내 화면을 띄우고 허용될 때까지 기다린다. 종료를 골랐으면 false
static bool WaitStorageAccess(App &a) {
    Uint32 asked = 0;
    bool first = true;
    while (!plat::HasStorageAccess()) {
        bool go = false;
        ReplayWindowEvents();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) return false;
            if (e.type == SDL_CONTROLLERDEVICEADDED) SDL_GameControllerOpen(e.cdevice.which);
            if (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button <= SDL_CONTROLLER_BUTTON_Y) go = true;
            if (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_START) go = true;
            if (e.type == SDL_FINGERDOWN) go = true;
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_AC_BACK || k == SDLK_ESCAPE) return false;
                if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE || k == SDLK_SELECT) go = true;
            }
        }
        if (go && (first || SDL_GetTicks() - asked > 1500)) {
            first = false;
            asked = SDL_GetTicks();
            plat::RequestStorageAccess();
        }
        if (UpdateScale(a)) Rescale(a);
        SDL_SetRenderDrawColor(a.r, 16, 16, 22, 255);
        SDL_RenderClear(a.r);
        DrawText(a, a.fTitle, "Joy Launcher", W / 2, 150, kAccent, 0, 1);
        DrawText(a, a.fBig, T("저장소의 모든 파일에 접근할 권한이 필요합니다"), W / 2, 260, kWhite, W - 100, 1);
        DrawText(a, a.fInfo, T("롬 폴더를 읽고, 저장소의 JoyLauncher 폴더에 설정·테마를 두기 위해서입니다"), W / 2, 330, kGrey, W - 100, 1);
        DrawText(a, a.fInfo, T("아무 버튼이나 화면을 누르면 설정 화면이 열립니다 → Joy Launcher 를 허용한 뒤 돌아오세요"), W / 2, 372, kGrey, W - 100, 1);
        DrawText(a, a.fInfo, T("뒤로 가기 = 종료"), W / 2, 450, kGrey, 0, 1);
        SDL_RenderPresent(a.r);
        SDL_Delay(30);
    }
    return true;
}

// 런처가 늘 쓰는 글꼴 (창·알림용)
static void OpenAppFonts(App &a) {
    for (TTF_Font **f : {&a.fTitle, &a.fBig, &a.fList, &a.fInfo, &a.fDesc})
        if (*f) { TTF_CloseFont(*f); *f = nullptr; }
    a.fTitle = OpenFontMem(gFontBold, 34);
    a.fBig = OpenFontMem(gFontBold, 30);
    a.fList = OpenFontMem(gFontReg, 27);
    a.fInfo = OpenFontMem(gFontReg, 22);
    a.fDesc = OpenFontMem(gFontReg, 20);
}

// 기기 화면 크기에서 배율을 정한다 (화면이 1920x1080 이면 1.5). 바뀌었으면 true
static bool UpdateScale(App &a) {
    int ow = 0, oh = 0;
    if (SDL_GetRendererOutputSize(a.r, &ow, &oh) != 0 || ow <= 0 || oh <= 0) return false;
    gOutAspect = ow / (float)oh;
    float s = std::max(0.5f, std::min(4.0f, std::min(ow / (float)W, oh / (float)H)));
    if (fabsf(s - gScale) < 0.001f) return false;
    gScale = s;
    return true;
}

static void ResetGpu(App &a, bool all);
static void Rescale(App &a);
// 테마가 정한 화면 좌표 크기(canvas)로 바꾼다. 바뀌면 배율·글꼴·전환 그림을 다시 만든다
static void ApplyCanvas(App &a) {
    int w = gTheme.layout.canvasW > 0 ? gTheme.layout.canvasW : 1280, h = gTheme.layout.canvasH > 0 ? gTheme.layout.canvasH : 720;
    if (w == W && h == H) return;
    W = w;
    H = h;
    SDL_SetRenderTarget(a.r, nullptr);
    SDL_RenderSetLogicalSize(a.r, W, H);
    UpdateScale(a);
    Rescale(a);
    OverlayReset();
}
// 배율이 바뀌었을 때 (화면 크기 변경): 글꼴·글자·작은 그림을 새 해상도로 다시 만든다
static void Rescale(App &a) {
    a.text.Clear();
    a.thumbs.Clear();
    OpenAppFonts(a);
    gFonts.serial = 0xffffffffu;  // 다음에 그릴 때 테마 글꼴도 다시 연다 (FontsSync)
    ResetGpu(a, false);
}

// 그림 장치가 다시 만들어졌을 때: 올려 둔 그림을 모두 버린다 (다음에 그릴 때 다시 읽음)
static void ResetGpu(App &a, bool all) {
    if (all) {
        a.text.Clear();
        a.images.Clear();
        a.backs.Clear();
        a.thumbs.Clear();
        a.lastBack.clear();
        OverlayReset();
        VideoResetGpu();
    }
    if (gTrCur) SDL_DestroyTexture(gTrCur);
    if (gTrPrev) SDL_DestroyTexture(gTrPrev);
    gTrCur = gTrPrev = nullptr;
    gTrInit = gTrPrevOk = false;
    FreeReflect();
}

// ---------------------------------------------------------------- 게임별 롬 삭제 (A50, 스위치 #70 과 같음)
// 롬 삭제 (앱 즐겨찾기 항목·런처 카테고리는 대상 아님). 목록·저장된 목록·즐겨찾기·실행 기록·게임별 실행기에서도 뺀다.
static bool DeleteGame(App &a, const std::string &file, bool media, std::string &msg) {
    const Game *g = nullptr;
    for (const auto &c : a.cols)
        for (const auto &x : c.games)
            if (x.file == file && x.launch != kLaunchApp && !g) g = &x;
    if (!g) { msg = T("목록에서 이 게임을 찾지 못했습니다"); return false; }
    struct stat st;
    if (stat(file.c_str(), &st) != 0) {
        msg = T("롬 파일을 찾을 수 없어 지우지 못했습니다");
        return false;
    }
    std::vector<std::string> files;
    CollectRomFiles(file, 2, files);
    if (media)
        for (const std::string *m : {&g->boxart, &g->screenshot, &g->video})
            if (OwnMedia(*m, file) && std::find(files.begin(), files.end(), *m) == files.end() && stat(m->c_str(), &st) == 0 && S_ISREG(st.st_mode))
                files.push_back(*m);
    // 롬 폴더를 훑는 중에 파일을 지우지 않게 멈춤. 확인이 안 끝난 상태였으면 아래에서 다시 시작
    bool watching = LibWatchPause();
    std::string baseNow = LibrarySignatureBase(gRoots), cb, cf;
    bool cacheOk = ReadCacheSignature(gHome + "/library.cache", cb, cf) && cb == baseNow;
    // 확인이 끝난 뒤에 폴더가 또 바뀌었을 수 있음: 지우기 전 서명이 저장된 목록과 같을 때만 새 서명으로 저장
    bool fresh = cacheOk && gLibChecked && LibraryFolderSignature(gRoots) == cf;
    // 롬 본체 먼저: 못 지우면(외장 SD 쓰기 권한 등) 짝 파일·그림도 건드리지 않음
    if (remove(file.c_str()) != 0) {
        msg = T("롬 파일을 지우지 못했습니다 (쓰기 권한이 없거나 사용 중 · 외장 SD 는 기기에 따라 막힐 수 있음)");
        if (watching) LibWatchResume();
        return false;
    }
    int done = 1, fail = 0;
    for (const auto &f : files)
        if (f != file) (remove(f.c_str()) == 0 ? done : fail)++;
    std::set<std::string> gone(files.begin(), files.end());  // 목록에서 뺄 파일 (짝 파일이 따로 올라 있던 경우 포함)
    for (auto it = gone.begin(); it != gone.end();)
        it = stat(it->c_str(), &st) == 0 ? gone.erase(it) : std::next(it);
    // 기록 정리
    bool favCh = false, playCh = false, timeCh = false;
    for (const auto &f : gone) {
        favCh = gFavSet.erase(f) > 0 || favCh;
        playCh = gPlay.erase(f) > 0 || playCh;
        timeCh = gPlayTime.erase(f) > 0 || timeCh;
        if (!EmuGameValue(f).empty()) EmuSetGame(f, "");
    }
    if (favCh) SaveFavorites();
    if (playCh) SavePlayCounts();
    if (timeCh) SavePlayTimes();
    gViewVersion++;
    auto isGone = [&](const Game &x) { return gone.count(x.file) > 0; };
    // 저장된 목록에서도 빼고 새 서명으로 저장 (다음 시작에 전체를 다시 읽지 않게). 원래 오래된 목록이면 그대로 둠 (다음 시작에 다시 읽음)
    {
        std::string cache = gHome + "/library.cache";
        std::vector<Collection> cc;
        if (cacheOk && LoadLibraryCache(cache, cb + "\t" + cf, cc)) {
            for (auto &c : cc)
                c.games.erase(std::remove_if(c.games.begin(), c.games.end(), isGone), c.games.end());
            cc.erase(std::remove_if(cc.begin(), cc.end(), [](const Collection &c) { return c.games.empty(); }), cc.end());
            if (fresh) {
                SaveLibraryCache(cache, LibrarySignature(gRoots), cc);
            } else {  // 폴더 확인이 안 끝난 목록: "모름"으로 저장하고 다시 확인 → 주 루프가 목록을 새로 읽음
                SaveLibraryCache(cache, baseNow + "\t?", cc);
                gLibChecked = false;
                LibWatchStart(gRoots, "?");
            }
        } else if (watching) {  // 저장된 목록을 못 고침: 다시 확인해서 새로 읽게
            LibWatchStart(gRoots, "?");
        }
    }
    // 화면 목록
    std::string curName = a.cols.empty() ? "" : a.cols[a.col].name;
    for (auto &c : a.cols)
        c.games.erase(std::remove_if(c.games.begin(), c.games.end(), isGone), c.games.end());
    bool curGone = !a.cols.empty() && a.cols[a.col].games.empty();
    a.cols.erase(std::remove_if(a.cols.begin(), a.cols.end(), [](const Collection &c) { return !c.virt && c.games.empty(); }), a.cols.end());
    RebuildFavorites(a, false);
    a.col = 0;
    for (int i = 0; i < (int)a.cols.size(); i++) if (a.cols[i].name == curName) a.col = i;
    if (curGone || a.cols.empty()) { a.mode = Mode::Categories; a.sel = a.top = 0; }
    a.catSel = a.col;
    msg = Fmt(T("삭제했습니다 (파일 %d개)"), done);
    if (fail) msg += Fmt(T(" · 지우지 못한 파일 %d개"), fail);
    return true;
}

#ifndef JOY_BUILDER
// ---------------------------------------------------------------- 게임 이름 검색 (v2.0.0)
static std::string ColKey(const App &a, int i) {
    return i >= 0 && i < (int)a.cols.size() ? a.cols[i].shortName + "\x1f" + a.cols[i].name : std::string();
}
// 검색 결과를 없애고 검색 전 자리로
static void CloseSearch(App &a) {
    if (!InSearch(a)) return;
    a.cols.pop_back();
    a.viewSig = 0;
    a.col = a.catSel = a.sel = a.top = a.view = 0;
    a.mode = Mode::Categories;
    for (int i = 0; i < (int)a.cols.size(); i++) {
        if (ColKey(a, i) == a.searchBack.colKey) {
            a.col = i;
            a.mode = a.searchBack.mode;
            a.view = a.searchBack.view;
        }
        if (ColKey(a, i) == a.searchBack.catKey) a.catSel = i;
    }
    a.viewFor = a.col;
    const std::vector<Game> &games = CurCol(a).games;
    for (int j = 0; j < (int)games.size(); j++)
        if (games[j].file == a.searchBack.file) a.sel = j;
    Clamp(a);
}
// 찾은 게임 수. 있으면 결과 화면으로 옮김
static int StartSearch(App &a, const std::string &query) {
    Collection r;
    r.name = Fmt(T("검색: %s"), query.c_str());
    r.sortBy = "zzz";
    r.shortName = kSearchCat;
    r.virt = true;
    std::set<std::string> seen;
    for (const auto &c : a.cols)
        if (!c.virt)
            for (const auto &g : c.games)
                if (SearchMatch(g.title, query) && seen.insert(g.file).second) r.games.push_back(g);
    if (r.games.empty()) return 0;
    if (InSearch(a)) {  // 결과에서 다시 검색: 돌아갈 자리는 처음 것 그대로
        a.cols.pop_back();
    } else {
        const std::vector<Game> &games = CurCol(a).games;
        a.searchBack.colKey = ColKey(a, a.col);
        a.searchBack.catKey = ColKey(a, a.catSel);
        a.searchBack.file = a.sel >= 0 && a.sel < (int)games.size() ? games[a.sel].file : std::string();
        a.searchBack.mode = a.mode;
        a.searchBack.view = a.viewFor == a.col ? a.view : 0;
    }
    int n = (int)r.games.size();
    a.cols.push_back(std::move(r));
    a.col = a.catSel = (int)a.cols.size() - 1;
    a.sel = a.top = a.view = 0;
    a.viewFor = a.col;
    a.viewSig = 0;
    a.mode = Mode::Games;
    return n;
}

// ---------------------------------------------------------------- 세이브 백업 (v2.0.0)
static const int kBackupKeep = 5;  // 수동·자동 각각 남기는 수
static std::string BackupRoot() { return gHome + "/backup"; }
static std::vector<std::string> VolumePaths() {
    std::vector<std::string> out;
    for (const auto &v : plat::Volumes()) out.push_back(v.path);
    return out;
}
// 백업 폴더. 상태 저장에 딸린 그림이 갤러리에 나오지 않게 .nomedia 를 둠
static void PrepareBackupRoot() {
    mkdir(BackupRoot().c_str(), 0777);
    std::string nm = BackupRoot() + "/.nomedia";
    if (!IsFilePath(nm)) std::ofstream(nm).flush();
}
static std::string BackupError(const std::string &e) {
    return e == "empty" ? T("백업할 세이브를 찾지 못했습니다") : e == "space" ? T("저장 공간이 부족합니다")
         : e == "broken" ? T("백업 파일이 손상되었습니다") : T("파일을 쓰지 못했습니다 · 저장소를 확인하세요");
}

int main(int argc, char **argv) {
    std::string shot;
    int wantCol = -1, wantSel = -1, wantMode = -1, wantCat = -1, wantOpt = -1, wantOptCat = 0;
    std::string wantTheme, wantLang, rootArg;
    bool wantPick = false;
    bool wantAppPick = false;   // 시험: 앱 목록 창
    bool wantBgm = false;       // 시험: BGM · 소리 설정 창
    bool wantEmuPick = false;   // 시험: 에뮬레이터 선택 창
    bool wantFtp = false;
    bool wantUpdLink = false, wantUpdErr = false;
    std::string wantRootPick, addRoot, removeRoot, firstChoice;
    bool dumpLaunch = false;    // 시험: 모든 게임의 실행 인자를 적고 끝
    bool homeArg = false;
#ifdef __ANDROID__
    (void)argc;
    (void)argv;
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");        // 뒤로 가기 = B (취소)
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");       // 기울기 센서를 컨트롤러로 세지 않음
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");                 // 컨트롤러는 안드로이드 입력으로 (버튼 이름이 기기 설정을 따름)
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");            // 1280x720 화면을 기기 해상도로 늘릴 때 부드럽게
#else
    for (int i = 1; i < argc; i++) {
        std::string s = argv[i];
        if (s == "--root" && i + 1 < argc) rootArg = argv[++i];
        else if (s == "--shot" && i + 1 < argc) shot = argv[++i];
        else if (s == "--col" && i + 1 < argc) wantCol = atoi(argv[++i]);
        else if (s == "--cat" && i + 1 < argc) wantCat = atoi(argv[++i]);  // 카테고리 화면 커서
        else if (s == "--opt" && i + 1 < argc) wantOpt = atoi(argv[++i]);  // 옵션 창 열고 커서
        else if (s == "--optcat" && i + 1 < argc) wantOptCat = atoi(argv[++i]);  // 옵션 창 분류 (1 롬 및 앱 · 2 테마 · 3 시스템)
        else if (s == "--lang" && i + 1 < argc) wantLang = argv[++i];  // ko / en (설정보다 우선)
        else if (s == "--theme-unzip" && i + 3 < argc) {  // 테마 zip 풀기 시험: --theme-unzip <zip> <zip 안 폴더/> <풀 곳>
            int files = 0;
            std::string err;
            bool ok = ExtractThemeZip(argv[i + 1], argv[i + 2], argv[i + 3], files, err);
            printf("unzip ok=%d files=%d err=%s\n", ok, files, err.c_str());
            return ok ? 0 : 1;
        } else if (s == "--theme-download") {  // --home 의 themes 에 테마 팩 받기 시험: --theme-download [폴더] (기본 JoyBasic)
            plat::Init();
            int files = 0;
            std::string err, pack = i + 1 < argc && argv[i + 1][0] != '-' ? argv[++i] : "JoyBasic";
            bool ok = DownloadTheme(gHome + "/themes", pack, files, err, [](long long, long long) { return true; });
            printf("theme ok=%d files=%d err=%s\n", ok, files, err.c_str());
            UpdaterShutdown();
            return ok ? 0 : 1;
        } else if (s == "--update-check") {  // 깃헙 최신 릴리스 조회 결과 출력
            plat::Init();
            UpdateInfo u;
            std::string err;
            bool ok = FetchLatestRelease(u, err);
            printf("current=%s ok=%d latest=%s newer=%d size=%lld sha256=%s url=%s err=%s\n", CurrentVersion(), ok,
                   u.version.c_str(), ok ? CompareVersions(u.version, CurrentVersion()) > 0 : 0, u.size,
                   u.sha256.c_str(), u.url.c_str(), err.c_str());
            return ok ? 0 : 1;
        } else if (s == "--sel" && i + 1 < argc) wantSel = atoi(argv[++i]);
        else if (s == "--mode" && i + 1 < argc) wantMode = atoi(argv[++i]);
        else if (s == "--home" && i + 1 < argc) { gHome = argv[++i]; homeArg = true; }
        else if (s == "--theme" && i + 1 < argc) wantTheme = argv[++i];
        else if (s == "--themepick") wantPick = true;
        else if (s == "--demo") gDemo = true;
        else if (s == "--ftp") wantFtp = true;  // 시험: FTP 받기 화면을 열고 시작
        else if (s == "--apppick") wantAppPick = true;
        else if (s == "--bgm") wantBgm = true;
        else if (s == "--emupick") wantEmuPick = true;
        else if (s == "--rootpick") wantRootPick = "\x02";  // 시험: 롬 폴더 설정 창
        else if (s == "--firstrun") wantRootPick = "\x03";  // 시험: 처음 실행 확인 창
        else if (s == "--first-choice" && i + 1 < argc) firstChoice = argv[++i];  // 시험: 처음 실행 확인 창에서 A 또는 B (B 는 JOY_PICK_DIR)
        else if (s == "--rootdir" && i + 1 < argc) wantRootPick = argv[++i];  // 시험: 그 폴더를 보는 창
        else if (s == "--add-root" && i + 1 < argc) addRoot = argv[++i];  // 시험: roots.txt 에 더하고 결과 출력
        else if (s == "--remove-root" && i + 1 < argc) removeRoot = argv[++i];  // 시험: roots.txt 에서 빼고 결과 출력
        else if (s == "--updlink" && i + 1 < argc) {  // 시험: 업데이트 창 (버전 "-" = 최신, "!" = 확인 실패)
            std::string v = argv[++i];
            wantUpdLink = true;
            if (v == "!") wantUpdErr = true;
            else if (v != "-") { gUpdate.version = v; gUpdateFound = true; }
        }
        else if (s == "--dump-launch") dumpLaunch = true;
    }
#endif
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
    WindowEventsInit();     // 창을 만들기 전에 (A47)
    OverlayWatchTouches();  // 렌더러를 만들기 전에 (터치의 원래 좌표를 먼저 봐야 함)
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    TTF_Init();
    plat::Init();
#ifdef __ANDROID__
    SDL_Window *win = SDL_CreateWindow("Joy Launcher", 0, 0, W, H, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN);
#else
    // JOY_SCALE=1.5 (또는 JOY_WINDOW=2400x1080): 고해상도·다른 비율 화면 흉내
    int winW = W, winH = H;
    if (const char *sc = getenv("JOY_SCALE")) { winW = (int)lroundf(W * (float)atof(sc)); winH = (int)lroundf(H * (float)atof(sc)); }
    if (const char *ws = getenv("JOY_WINDOW")) sscanf(ws, "%dx%d", &winW, &winH);
    SDL_Window *win = SDL_CreateWindow(gDemo ? "Joy Launcher 데모 :  Enter/Space=A  Esc=B  T=X  Y=Y  Q/W=L/R  Z/X=ZL/ZR  F=-  방향키" : "Joy Launcher",
                                       gDemo ? SDL_WINDOWPOS_CENTERED : 0, gDemo ? SDL_WINDOWPOS_CENTERED : 0, winW, winH,
                                       shot.empty() ? SDL_WINDOW_SHOWN : SDL_WINDOW_HIDDEN);
    // 데모 창 제목(한글): 만든 뒤 다시 정해야 X11 의 _NET_WM_NAME(UTF-8) 이 붙어 제목 표시줄에서 깨지지 않음
    if (gDemo && win) SDL_SetWindowTitle(win, SDL_GetWindowTitle(win));
#endif
    App a;
    a.r = SDL_CreateRenderer(win, -1, shot.empty() ? SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
                                                   : SDL_RENDERER_SOFTWARE);
    if (!a.r) a.r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!a.r) { printf("renderer: %s\n", SDL_GetError()); return 1; }
    SDL_SetRenderDrawBlendMode(a.r, SDL_BLENDMODE_BLEND);
    // 화면은 늘 1280x720 좌표로 그린다 (테마의 좌표가 이 크기 기준). 기기 화면에는 비율을 지켜 늘려 맞춤
    SDL_RenderSetLogicalSize(a.r, W, H);
    a.text.r = a.r;
    a.images.r = a.r;
    a.backs.r = a.r;
    a.backs.cap = 4;
    a.thumbs.r = a.r;
    if (!plat::ReadAsset("font.ttf", gFontReg) || !plat::ReadAsset("font_bold.ttf", gFontBold)) { printf("font read failed\n"); return 1; }
    UpdateScale(a);
    OpenAppFonts(a);
    LayoutDefault(gTheme.layout);

    gSystemLang = SystemLang();
    ApplyLanguage();
    if (!wantLang.empty()) SetLang(wantLang == "ko" ? Lang::Ko : Lang::En);
    if (!WaitStorageAccess(a)) return 0;
#ifdef __ANDROID__
    gHome = plat::PrimaryStorage() + "/JoyLauncher";
    homeArg = true;
#endif
    (void)homeArg;
    mkdir(gHome.c_str(), 0777);
    gShotMode = !shot.empty();
    // 지난번에 쓰다 끊긴 기록 파일 되살리기 (설정을 읽기 전에)
    SafeRecover(gHome);
    SafeRecover(gHome + "/cache");
    bool firstRun = !std::ifstream(gHome + "/settings.txt").good();  // 처음 실행: 롬 폴더 고르기 창을 연다
    if (!gShotMode) InstallBundledThemes(a);
    LoadSettings();
    if (!wantLang.empty()) { gLanguage = wantLang; ApplyLanguage(); }
#ifndef __ANDROID__
    if (const char *m = getenv("JOY_MARQUEE_MS")) gMarqueeShift = (Uint32)atoi(m);
#endif
    MakeUserFolders();
    gAnimAllowed = !gShotMode;
    LoadUserImages();
    if (!gShotMode) {
        gBgmLive = true;
        ApplyBgm();
    }
    ApplyVideo();
    if (!gShotMode && !gDemo && gAutoUpdate == "on" && UpdaterEnabled()) UpdateCheckStart();
    remove((plat::PrivateDir() + "/JoyLauncher-update.apk").c_str());  // 1.2.0 까지 앱이 받아 두던 업데이트 apk
    if (!gShotMode) ImgLoaderStart();
    // 이전에 중단된 임시 파일 정리
    if (DIR *d = opendir((gHome + "/cache").c_str())) {
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 4 && n.compare(n.size() - 4, 4, ".tmp") == 0) remove((gHome + "/cache/" + n).c_str());
        }
        closedir(d);
    }
    if (!wantTheme.empty()) LoadTheme(wantTheme == "-" ? "" : wantTheme);
    std::string log;
    Uint32 tRoots = SDL_GetTicks();
#ifdef __ANDROID__
    std::vector<std::string> roots = FindRoots("", true, log);
#else
    // 데스크톱 시험판: --root (기본 "roms"). JOY_PRIMARY 를 정했으면 안드로이드처럼 저장소에서도 찾음
    std::vector<std::string> roots = FindRoots(rootArg.empty() && !getenv("JOY_PRIMARY") ? gRoot : rootArg, getenv("JOY_PRIMARY") != nullptr, log);
#endif
    Uint32 tEmu = SDL_GetTicks();
    {
        std::string esde = EsdeLocate(roots);
        EmuLoad(gHome, esde.empty() ? std::vector<std::string>() : std::vector<std::string>{esde});
    }
    SDL_Log("[time] start→roots %u ms, roots %u ms (%d), emu %u ms", tRoots, tEmu - tRoots, (int)roots.size(), SDL_GetTicks() - tEmu);
    LoadFavorites();
    LoadAppFav();
    LoadPlayCounts();
    LoadPlayTimes();
    if (long long sec = FinishPlay()) log += "[play] " + std::to_string(sec) + " s\n";
    CleanBackups(BackupRoot());
    gRoots = roots;
    {
        std::string scan;
        LoadGames(a, false, scan);
        SDL_Log("[time] games ready %u ms", SDL_GetTicks());
        FlushInputs();  // 읽는 동안 눌린 버튼은 버림 (다 읽자마자 게임이 실행되는 일 막기)
        log += scan;
    }
    printf("%s", log.c_str());
    for (auto &c : a.cols) printf("collection %s (%s): %d\n", c.name.c_str(), c.sortBy.c_str(), (int)c.games.size());
#ifndef __ANDROID__
    if (dumpLaunch) {  // 시험: 게임마다 고른 에뮬레이터와 인텐트 인자
        for (size_t ci = 0; ci < a.cols.size(); ci++) {
            a.col = (int)ci;
            for (const auto &g : a.cols[ci].games) {
                if (g.launch == kLaunchApp) continue;
                LaunchCtx ctx = MakeLaunchCtx(a, &g);
                LaunchPlan plan;
                std::string err;
                bool ok = EmuBuildLaunch(ctx, plan, err);
                printf("GAME %s | %s\n  launch: %s\n  ok=%d emu=%s how=%s err=%s\n  args:", a.cols[ci].name.c_str(), g.file.c_str(),
                       g.launch.substr(0, 100).c_str(), ok, plan.emulator.c_str(), plan.how.c_str(), err.c_str());
                for (const auto &s : plan.args) printf(" [%s]", s.c_str());
                printf("\n");
            }
        }
        return 0;
    }
#endif
    (void)dumpLaunch;
    if (LoadState(a)) SaveState(a);  // 복귀 표시는 한 번만 사용 (다음 새 실행은 맨 처음 화면)
    if (wantCol >= 0 && wantCol < (int)a.cols.size()) { a.col = a.catSel = wantCol; a.sel = 0; a.top = 0; }
    if (wantCat >= 0 && wantCat < (int)a.cols.size()) {
        a.catSel = wantCat;
        a.catTop = CenterTop(a.catSel, false);
    }
    if (wantOpt >= 0) { a.optPick = true; a.optCat = std::max(0, std::min(6, wantOptCat)); if (a.optCat == 6) { gBackups = ListBackups(BackupRoot()); BuildMenu(); } a.optSel = wantOpt; Clamp(a); }
    if (wantSel >= 0) a.sel = wantSel;
    if (wantMode >= 0) a.mode = wantMode ? Mode::Games : Mode::Categories;
    Clamp(a);
    LayoutNotice(a);
    auto openThemePick = [&]() {
        a.themeList = ThemeNames();
        // 함께 배포하는 팩(기본테마·레트로테마·벽골김씨테마·레트로게임갤러리테마)을 앞에, 나머지는 이름순
        std::stable_sort(a.themeList.begin(), a.themeList.end(), [](const std::string &x, const std::string &y) {
            auto rank = [](const std::string &f) {
                int i = 0;
                for (const auto &p : kPacks) {
                    if (f == p.folder) return i;
                    i++;
                }
                return i;
            };
            return rank(x) < rank(y);
        });
        a.themeList.insert(a.themeList.begin(), "");
        a.themeTitles.clear();
        for (const auto &f : a.themeList) a.themeTitles.push_back(f.empty() ? "" : ThemeTitle(f));
        a.themeList.push_back(kThemeDownload);  // 기본 테마 전부 한 번에
        a.themeTitles.push_back("");
        a.themeList.push_back(kThemeFtp);
        a.themeTitles.push_back("");
        a.themeSel = 0;
        for (size_t i = 1; i < a.themeList.size(); i++)
            if (a.themeList[i] == gThemeName) a.themeSel = (int)i;
        a.themePick = true;
    };
    auto openFtp = [&]() {
        std::string err;
        a.ftpOpen = true;
        a.optPick = false;
        a.themePick = false;
        if (!FtpServerStart(gHome, 5000, err)) {
            a.ftpOpen = false;
            a.message = T("FTP 를 열지 못했습니다: ") + err;
            a.messageColor = kMsgRed;
            a.messageModal = true;
        }
    };
    auto closeFtp = [&]() {
        FtpServerStatus st = FtpServerGet();
        FtpServerStop();
        a.ftpOpen = false;
        if (st.files || st.removed) {
            // 받은 테마·내 카테고리 다시 읽기
            std::string keep = gThemeName;
            LoadTheme(IsDirPath(gHome + "/themes/" + keep) ? keep : "");
            if (gThemeName != keep) SaveSettings();
            a.backs.Clear();
            a.lastBack.clear();
            a.images.Clear();
            a.thumbs.Clear();
            LoadUserImages();
            SaveState(a);
            std::string log2;
            LoadGames(a, false, log2);
            LoadState(a, true);
            BuildMenu();
            Clamp(a);
            LayoutNotice(a);
            Notice(a, Fmt(T("FTP: 받은 파일 %d개 · 지운 것 %d개 — 테마를 다시 읽었습니다"), st.files, st.removed), kMsgGreen, 3500);
        }
    };
    // 앱 목록 창 (X): 설치된 앱 실행·앱 즐겨찾기
    auto openAppPick = [&]() {
        a.appList = AppsScan();
        if (a.appList.empty()) {
            Notice(a, T("실행할 수 있는 앱을 찾지 못했습니다"), kMsgBlue, 3500);
            return;
        }
        a.appPick = true;
        a.appSel = std::min(a.appSel, (int)a.appList.size() - 1);
    };
    // 에뮬레이터 선택 창: 지금 카테고리(게임 화면이면 고른 게임의 롬 폴더)의 기종
    auto openEmuPick = [&]() {
        const Game *g = nullptr;
        LaunchCtx ctx;
        if (!a.cols.empty()) {
            if (a.mode == Mode::Games) {
                if (!CurCol(a).games.empty()) g = &CurCol(a).games[a.sel];
                ctx = MakeLaunchCtx(a, g);
            } else {
                int keep = a.col;
                a.col = a.catSel;
                if (!a.cols[a.col].games.empty() && !a.cols[a.col].virt) g = &a.cols[a.col].games[0];
                ctx = MakeLaunchCtx(a, g);
                a.col = keep;
            }
        }
        bool app = g && g->launch == kLaunchApp;
        if (!g || app) {
            Notice(a, T("게임이 있는 카테고리(또는 게임)를 고른 뒤 여세요"), kMsgBlue, 3500);
            return;
        }
        a.emuList = EmuChoices(ctx, a.emuSystem);
        if (a.emuList.size() <= 1) {
            Notice(a, T("이 카테고리의 기종을 알 수 없어 고를 수 없습니다\n/JoyLauncher/emulators.txt 에 직접 적을 수 있습니다"), kMsgBlue, 5000);
            return;
        }
        size_t sl = g->file.find_last_of('/'), sl2 = sl == std::string::npos || sl == 0 ? std::string::npos : g->file.find_last_of('/', sl - 1);
        a.emuKey = sl == std::string::npos ? ctx.category : g->file.substr(sl2 == std::string::npos ? 0 : sl2 + 1, sl - (sl2 == std::string::npos ? 0 : sl2 + 1));
        a.emuSel = 0;
        for (size_t i = 0; i < a.emuList.size(); i++)
            if (a.emuList[i].current) a.emuSel = (int)i;
        a.emuGame.clear();
        a.emuPick = true;
    };
    // 이 게임 실행기 (A49): 옵션을 연 게임의 기종에서 고름, game_emu.txt 에 저장
    auto openGameEmuPick = [&]() {
        const Game *g = nullptr;
        if (a.mode == Mode::Games && !a.cols.empty())
            for (const auto &x : CurCol(a).games)
                if (x.file == gGameCtx.file) { g = &x; break; }
        if (!g) {
            Notice(a, T("목록에서 이 게임을 찾지 못했습니다"), kMsgRed, 3000);
            return;
        }
        LaunchCtx ctx = MakeLaunchCtx(a, g);
        a.emuList = EmuChoices(ctx, a.emuSystem, true);
        if (a.emuList.size() <= 1) {
            Notice(a, T("이 게임의 기종을 알 수 없어 고를 수 없습니다"), kMsgBlue, 4000);
            return;
        }
        a.emuGame = g->file;
        a.emuKey = g->title;
        a.emuSel = 0;
        for (size_t i = 0; i < a.emuList.size(); i++)
            if (a.emuList[i].current) a.emuSel = (int)i;
        a.emuPick = true;
    };
    if (wantPick) openThemePick();
    if (wantFtp) openFtp();
    if (wantAppPick) {
        openAppPick();
        if (wantSel >= 0 && a.appPick) a.appSel = std::min(wantSel, (int)a.appList.size() - 1);
    }
    if (wantEmuPick) openEmuPick();
    if (!wantRootPick.empty()) {  // 시험: 롬 폴더 고르기 창 (화면 찍기 전에 열어 둠)
        a.rootPick = true;
        a.rootFirst = wantRootPick == "\x03";
        if (a.rootFirst) RootFirstList(a);
        else RootBrowse(a, wantRootPick == "\x02" ? std::string() : wantRootPick);
        if (wantSel >= 0) a.rootSel = std::min(wantSel, (int)a.rootItems.size() - 1);
    }
    if (wantUpdLink) {
        BuildMenu();
        a.updLink = true;
        if (wantUpdErr) a.updErr = "timeout";
    }
    if (wantBgm) {
        BuildMenu();
        a.bgmPick = true;
        a.bgmSel = gSound == "common" ? 0 : gSound == "theme" ? 1 : gSound == "video" ? 2 : 3;
    }
    OverlayInit(a.r, &gFontBold);

    if (!shot.empty()) {
        ApplyCanvas(a);
#ifndef __ANDROID__
        // 실행을 먼저 시도한 뒤의 화면 (실행 실패 알림 등 확인용)
        if (getenv("JOY_SHOT_LAUNCH") && wantSel >= 0 && a.mode == Mode::Games) { LaunchGame(a); wantSel = -1; }
        // 방향키 이동 시험: JOY_SHOT_NAV="15,14,0" (12 ◀ 13 ▲ 14 ▶ 15 ▼, 0 열기, 1 뒤로) — 이동한 뒤의 화면을 찍음
        if (const char *nav = getenv("JOY_SHOT_NAV")) {
            std::stringstream ns(nav);
            for (std::string tok; std::getline(ns, tok, ',');) {
                int b = atoi(tok.c_str());
                if (b >= 12 && b <= 15) {
                    if (a.mode == Mode::Categories) a.catSel = MoveSel(a.catSel, (int)a.cols.size(), false, b);
                    else a.sel = MoveSel(a.sel, (int)CurCol(a).games.size(), true, b);
                } else if (b == 0 && a.mode == Mode::Categories) {
                    if (a.col != a.catSel) { a.col = a.catSel; a.sel = a.top = 0; }
                    a.mode = Mode::Games;
                } else if (b == 1) {
                    a.mode = Mode::Categories;
                    a.catSel = a.col;
                }
                Clamp(a);
                printf("NAV %d -> catSel=%d catTop=%d sel=%d top=%d\n", b, a.catSel, a.catTop, a.sel, a.top);
            }
        }
        // 시험용 표시 상태: JOY_PAD=xbox (START·SELECT 표시) / JOY_SWAP_AB=1 / JOY_OVERLAY=1 (화면 컨트롤러도 그림)
        if (const char *p = getenv("JOY_PAD")) gPadStartSelect = strcmp(p, "nintendo") != 0;
        if (getenv("JOY_SWAP_AB")) { gSwapAB = true; BuildMenu(); }
#endif
        a.selChanged = SDL_GetTicks() - 1000;
#ifndef __SWITCH__
        // 움직임 시험: JOY_SHOT_ANIM="14,8,30" (버튼, 장 수, 간격 ms) — 버튼을 누른 뒤의 화면을 차례로 <이름>_00.png … 로 찍음
        if (const char *an = getenv("JOY_SHOT_ANIM")) {
            int b = 14, cnt = 8, gap = 30;
            sscanf(an, "%d,%d,%d", &b, &cnt, &gap);
            gAnimAllowed = true;
            for (int i = 0; i < 60; i++) { Render(a); SDL_Delay(15); }
            bool games = a.mode == Mode::Games;
            int &sel = games ? a.sel : a.catSel;
            sel = MoveSel(sel, games ? (int)CurCol(a).games.size() : (int)a.cols.size(), games, b);
            Clamp(a);
            a.selChanged = SDL_GetTicks();
            for (int i = 0; i < cnt; i++) {
                for (Uint32 t0 = SDL_GetTicks(); SDL_GetTicks() - t0 < (Uint32)gap;) Render(a);
                char nm[16];
                snprintf(nm, sizeof(nm), "_%02d.png", i);
                SDL_Surface *f = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(a.r, nullptr, SDL_PIXELFORMAT_ARGB8888, f->pixels, f->pitch);
                IMG_SavePNG(f, (shot.substr(0, shot.size() - 4) + nm).c_str());
                SDL_FreeSurface(f);
            }
            return 0;
        }
#endif
        Render(a);
#ifndef __ANDROID__
        // 미리보기 영상까지 찍기: JOY_SHOT_VIDEO=<첫 장면 뒤 더 기다릴 ms> (영상이 없으면 그대로)
        if (const char *sv = getenv("JOY_SHOT_VIDEO")) {
            VideoEndFrame(100000, true);
            bool got = VideoWaitFrame(8000);
            if (got) SDL_Delay((Uint32)atoi(sv));
            printf("VIDEO %s\n", got ? "frame" : "none");
            Render(a);
        }
        if (getenv("JOY_OVERLAY")) OverlayDraw(a.r, gPadStartSelect);
#endif
        // 화면 전체(실제 점)를 그대로 저장: 논리 크기를 풀고 읽는다 (화면 비율이 다르면 양옆 여백까지)
        int ow = W, oh = H;
        SDL_GetRendererOutputSize(a.r, &ow, &oh);
        SDL_RenderFlush(a.r);
        SDL_RenderSetLogicalSize(a.r, 0, 0);
        SDL_RenderSetViewport(a.r, nullptr);
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(a.r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        IMG_SavePNG(s, shot.c_str());
        if (wantSel >= 0 && a.mode == Mode::Games) LaunchGame(a);
        return 0;
    }

    // ---- 입력: 게임 컨트롤러(안드로이드 입력 장치)·키보드·화면 컨트롤러(터치)
    std::set<SDL_JoystickID> pads;  // 연결된 컨트롤러
    enum { InNone, InPad, InTouch } lastInput = InNone;  // 마지막으로 쓴 입력 (화면 컨트롤러 자동 표시)
    auto usePad = [&](SDL_GameController *gc) { gPadStartSelect = gc && !IsNintendoPad(gc); };
    auto openPad = [&](int index) {
        if (!SDL_IsGameController(index)) return;
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(index);
        SDL_GameController *gc = SDL_GameControllerFromInstanceID(id);
        if (!gc) gc = SDL_GameControllerOpen(index);
        if (!gc) return;
        pads.insert(id);
        usePad(gc);
        lastInput = InNone;
    };
    for (int i = 0; i < SDL_NumJoysticks(); i++) openPad(i);
    int padStickDir = -1;
    bool padZL = false, padZR = false;
    bool running = true;
    int held = -1;
    Uint32 nextRepeat = 0;
    // 화면 가운데 상자에 한 줄 표시 (오래 걸리는 작업 전)
    auto showBusy = [&](const std::string &text) {
        Render(a);
        MenuStyle m = Menu();
        int pw = PopW(800), py = (H - 90) / 2;  // 화면 가운데 (세로 화면 포함)
        MenuPanel(a, m, (W - pw) / 2, py, pw, 90, 0);
        DrawText(a, a.fList, text, W / 2, py + 30, m.text, pw - 40, 1, 0, 0, kScrollMsg);
        SDL_RenderPresent(a.r);
    };
    auto modal = [&](const std::string &text, bool ok) {
        a.message = text;
        a.messageColor = ok ? kMsgGreen : kMsgRed;
        a.messageModal = true;
    };
    // 내려받는 동안의 진행 화면. 취소했으면 false
    Uint32 lastDraw = 0;
    auto drawProgress = [&](const std::string &title, double part) {
        bool cancel = PollCancel();
        if (SDL_GetTicks() - lastDraw >= 100 || part >= 1.0) {
            lastDraw = SDL_GetTicks();
            bool upd = a.updLink;  // 받는 동안은 업데이트 창을 숨기고 진행 상자만 (글자 겹침 방지)
            a.updLink = false;
            Render(a);
            a.updLink = upd;
            Fill(a, 0, 0, W, H, {0, 0, 0, 120});
            MenuStyle m = Menu();
            // 화면 가운데 (세로 화면 포함, v1.7.0): 상자·막대 모두 W·H 기준
            int pw = PopW(800), py = (H - 150) / 2, bw = pw - 80;
            MenuPanel(a, m, (W - pw) / 2, py, pw, 150, 0);
            DrawText(a, a.fList, title, W / 2, py + 20, m.text, pw - 40, 1, 0, 0, kScrollMsg);
            ProgressBar(a, m, (W - bw) / 2, py + 70, bw, 14, part);
            DrawHint(a, a.fInfo, PadHint(T("[B] 취소")), W / 2, py + 100, m.dim, pw - 40, 1);
            SDL_RenderPresent(a.r);
        }
        return !cancel;
    };
    // 옵션 창의 "업데이트": 확인 → 결과와 릴리스 페이지 주소를 보이는 창 (설치는 사용자가 브라우저로 받아 직접)
    auto runUpdate = [&](int) {
        a.updErr.clear();
        if (!gUpdateFound) {
            showBusy(T("업데이트 확인 중..."));
            UpdateCheckStop();
            UpdateInfo info;
            std::string err;
            if (!FetchLatestRelease(info, err)) a.updErr = err;
            else if (CompareVersions(info.version, CurrentVersion()) > 0) {
                gUpdate = info;
                gUpdateFound = true;
                BuildMenu();
            }
        }
        a.optPick = false;
        a.updLink = true;
    };
    // 업데이트 창 [A] (새 버전): apk 를 앱 전용 폴더에 받아 검증 → 설치 화면 (v1.6.3).
    // 처음에는 «출처를 알 수 없는 앱 설치» 허용 설정 화면이 열림 → 허용 뒤 돌아와 다시 [A]
    auto runInstall = [&]() {
        std::string path = plat::PrivateDir() + "/JoyLauncher-update.apk", err;
        auto progress = [&](long long got, long long total) {
            double part = total > 0 ? (double)got / total : 0.0;
            return drawProgress(Fmt(T("v%s 내려받는 중  %.1f / %.1f MB"), gUpdate.version.c_str(), got / 1048576.0, total / 1048576.0), part);
        };
        progress(0, gUpdate.size);
        if (!DownloadUpdateApk(gUpdate, path, err, progress)) {
            Notice(a, err, kMsgRed, 5000);
            return;
        }
        std::string r = plat::InstallApk(path);
        if (r == "perm") Notice(a, T("설정에서 «이 출처 허용» 을 켠 뒤 돌아와 [A] 를 다시 누르세요"), kMsgRed, 7000);
        else if (!r.empty()) Notice(a, std::string(T("설치 화면을 열지 못했습니다: ")) + r + T(" · [X] 로 브라우저에서 받으세요"), kMsgRed, 6000);
        else a.updLink = false;
    };
    // 테마 선택 창의 "기본 테마 n종 내려받기": 최신 릴리스에서 팩마다 받아 /JoyLauncher/themes/<팩 폴더> 에 풀기
    // 테마 선택 창의 "기본 테마 n종 내려받기": 최신 릴리스(스위치판과 같은 테마)에서 팩마다 받아 /JoyLauncher/themes/<팩 폴더> 에 풀기.
    // 받지 못하면 (인터넷 없음 등) APK 에 든 같은 테마를 푼다
    auto runThemeDownload = [&](std::vector<int> list) {
        int cnt = (int)list.size(), k = 0, cur = 0;
        auto progress = [&](long long got, long long total) {
            double part = total > 0 ? (double)got / total : 0.0;
            return drawProgress(Fmt(T("%s 내려받는 중 (%d/%d)  %.1f / %.1f MB"), PackName(kPacks[cur]), k + 1, cnt, got / 1048576.0,
                                    total / 1048576.0),
                                (k + part) / cnt);
        };
        showBusy(T("최신 릴리스 확인 중..."));
        int total = 0, got = 0;
        std::string failed;
        for (k = 0; k < cnt; k++) {
            cur = list[k];
            int files = 0;
            std::string e;
            progress(0, 1);
            // 시험판(버전에 -test): 아직 릴리스에 없는 테마 변경을 시험하도록 APK 에 든 테마를 먼저 푼다
            bool ok = std::string(CurrentVersion()).find("-test") != std::string::npos && InstallBundledPack(kPacks[cur], files, e) == 1;
            if (!ok) ok = DownloadTheme(gHome + "/themes", kPacks[cur].folder, files, e, progress);
            if (!ok && e != T("취소했습니다")) {
                std::string e2;
                if (InstallBundledPack(kPacks[cur], files, e2) == 1) ok = true;
            }
            if (ok) {
                EnsureThemeNoMedia();
                total += files;
                got++;
            } else {
                failed += std::string(failed.empty() ? "" : ", ") + PackName(kPacks[cur]) + " (" + e + ")";
                if (e == T("취소했습니다")) break;
            }
        }
        // 새 그림으로 다시 읽기 (지금 그 테마를 쓰고 있었으면 바로 반영)
        a.backs.Clear();
        a.images.Clear();
        a.lastBack.clear();
        for (int w : list)
            if (gThemeName == kPacks[w].folder) {
                LoadTheme(kPacks[w].folder);
                a.top = CenterTop(a.sel, true);
                a.catTop = CenterTop(a.catSel, false);
                Clamp(a);
            }
        int keepSel = a.packSel;
        openThemePick();
        a.packPick = true;  // 받기 창으로 돌아옴 (B 로 테마 선택 창)
        a.packSel = keepSel;
        if (!failed.empty()) {
            modal(Fmt(T("기본 테마 %d종 받음 (전체 %d종) · 실패: "), got, cnt) + failed, false);
            return;
        }
        if (cnt == 1) Notice(a, PadHint(Fmt(T("%s 테마를 받았습니다 (파일 %d개) · 테마를 골라 [A] 로 적용합니다"), PackName(kPacks[list[0]]), total)), kMsgGreen, 4000);
        else Notice(a, PadHint(Fmt(T("기본 테마 %d종을 받았습니다 (파일 %d개) · 테마를 골라 [A] 로 적용합니다"), cnt, total)), kMsgGreen, 4000);
    };
    // 옵션 창에서 값을 바꾸는 항목 (A 또는 ◀ ▶). dir: +1 / -1
    auto adjust = [&](MenuAct act, int dir) {
        if (act == MenuAct::Language) {
            static const char *kLangs[] = {"auto", "ko", "en"};
            int cur = gLanguage == "ko" ? 1 : gLanguage == "en" ? 2 : 0;
            gLanguage = kLangs[(cur + 3 + dir) % 3];
            ApplyLanguage();
        } else if (act == MenuAct::Effects) {
            gEffects = !gEffects;
        } else if (act == MenuAct::EdgeFade) {
            gEdgeFade = !gEdgeFade;
        } else if (act == MenuAct::EdgeFadeLevel) {
            gEdgeFadeLevel = (gEdgeFadeLevel - 1 + 5 + dir) % 5 + 1;
        } else if (act == MenuAct::Sort) {  // 고른 게임은 그대로 두고 순서만
            std::string file;
            if (!a.cols.empty() && a.sel < (int)CurCol(a).games.size()) file = CurCol(a).games[a.sel].file;
            gSort = (gSort + 4 + dir) % 4;
            if (!a.cols.empty()) {
                const std::vector<Game> &games = CurCol(a).games;
                for (int i = 0; i < (int)games.size(); i++)
                    if (games[i].file == file) a.sel = i;
                Clamp(a);
            }
        } else if (act == MenuAct::Video) {
            gVideoOn = !gVideoOn;
            ApplyVideo();
        } else if (act == MenuAct::SwapAB) {
            gSwapAB = !gSwapAB;
        } else if (act == MenuAct::Overlay) {
            static const char *kModes[] = {"auto", "on", "off"};
            int cur = gOverlayMode == "on" ? 1 : gOverlayMode == "off" ? 2 : 0;
            gOverlayMode = kModes[(cur + 3 + dir) % 3];
        } else if (act == MenuAct::SoundCommon || act == MenuAct::SoundTheme || act == MenuAct::SoundVideo || act == MenuAct::SoundOff) {
            // 소리 선택: 넷 중 하나만 (BGM 과 영상 소리가 함께 나지 않음)
            gSound = act == MenuAct::SoundCommon ? "common" : act == MenuAct::SoundTheme ? "theme" : act == MenuAct::SoundVideo ? "video" : "off";
            ApplyVideo();
            if ((gSound == "common" || gSound == "theme") && BgmCountIn(BgmDir(gSound)) == 0)  // 곡이 없으면 넣을 곳을 알려 줌
                Notice(a,
                       gSound == "common" ? std::string(T("/JoyLauncher/bgm 폴더에 mp3 또는 ogg 파일을 넣으세요"))
                       : gThemeName.empty() ? std::string(T("테마를 쓰지 않고 있습니다 (테마 BGM 은 테마 폴더의 bgm 에 넣습니다)"))
                                            : Fmt(T("/JoyLauncher/themes/%s/bgm 폴더에 mp3 또는 ogg 파일을 넣으세요"), gThemeName.c_str()),
                       kMsgBlue, 4500);
        } else if (act == MenuAct::BgmVolume) {
            gBgmVolume = std::max(0, std::min(100, gBgmVolume + dir * 10));
        } else if (act == MenuAct::BgmOrder) {
            gBgmShuffle = !gBgmShuffle;
        } else if (act == MenuAct::BgmNext) {
            BgmSkip();
            return;
        } else {
            return;
        }
        ApplyBgm();
        SaveSettings();
        BuildMenu();
        a.bgmSel = std::min(a.bgmSel, (int)gBgmMenu.size() - 1);  // BGM 이 아니면 "다음 곡" 이 빠짐
    };
    // BGM · 소리 설정 창 (X 버튼, 옵션 창의 항목). 그 사이 넣은 곡이 있으면 반영하고, 커서는 지금 고른 소리에
    auto openBgm = [&]() {
        ApplyBgm();
        BuildMenu();
        a.bgmPick = true;
        a.bgmSel = gSound == "common" ? 0 : gSound == "theme" ? 1 : gSound == "video" ? 2 : 3;
    };
    // 롬 폴더·에뮬레이터 표·게임 목록 다시 읽기 (SD 카드를 꽂았거나 roots.txt 를 고쳤을 때)
    auto reloadLibrary = [&]() {
        SaveState(a);
        LibWatchStop();  // 확인하는 스레드가 읽는 에뮬레이터 표를 다시 만들기 전에
        std::string log2;
#ifdef __ANDROID__
        gRoots = FindRoots("", true, log2);
#else
        if (getenv("JOY_PRIMARY")) gRoots = FindRoots("", true, log2);
#endif
        {
            std::string esde = EsdeLocate(gRoots);
            EmuLoad(gHome, esde.empty() ? std::vector<std::string>() : std::vector<std::string>{esde});
        }
        LoadGames(a, true, log2);
        LoadState(a, true);
        Clamp(a);
        BuildMenu();
        FlushInputs();
    };
    // 롬 폴더 고르기: 고른 폴더를 roots.txt 에 저장하고 다시 읽음, 그 폴더에서 찾은 게임 수를 알림
    auto chooseRoot = [&](std::string path) {  // 값으로 (고른 줄의 경로가 목록을 바꿀 때 사라지지 않게)
        if (!RootsTxtAdd(path) || (a.pickAutoOff && !RootsTxtSetAuto(false))) {
            Notice(a, T("roots.txt 를 저장하지 못했습니다"), kMsgRed, 4500);
            return;
        }
        a.rootPick = a.rootFirst = a.pickAutoOff = false;
        reloadLibrary();
        int n = 0;
        for (const auto &col : a.cols)
            if (!col.virt)
                for (const auto &g : col.games)
                    if (g.file.rfind(path + "/", 0) == 0) n++;
        a.message = n > 0 ? Fmt(T("롬 폴더를 저장했습니다 (게임 %d개)\n%s"), n, path.c_str())
                          : Fmt(T("저장했지만 이 폴더에서 게임을 찾지 못했습니다\n기종 폴더(GBA·NDS…)가 든 폴더를 고르세요: %s"), path.c_str());
        if (RootsTxtAutoOn()) a.message += std::string("\n") + T("자동 찾기 켜짐: 자동으로 찾은 폴더도 함께 씁니다 (옵션 → 롬 및 앱 설정 → 롬 폴더 설정에서 끌 수 있음)");
        a.messageColor = n > 0 ? kMsgGreen : kMsgRed;
        a.messageModal = true;
    };
    auto openRootPick = [&](bool first) {
        a.rootPick = true;
        a.rootFirst = first;
        if (first) RootFirstList(a);
        else RootBrowse(a, "");
    };
    // 처음 실행 확인 창의 A: 자동으로 찾은 폴더를 그대로 roots.txt 에 (자동 찾기는 켜 둠)
    auto acceptFound = [&]() {
        int saved = 0;
        for (const auto &it : a.rootItems)
            if (it.kind == 9 && RootsTxtAdd(it.path)) saved++;
        a.rootPick = a.rootFirst = false;
        reloadLibrary();
        int n = 0;
        for (const auto &col : a.cols)
            if (!col.virt) n += (int)col.games.size();
        a.message = Fmt(T("롬 폴더 %d곳을 저장했습니다 (게임 %d개)"), saved, n);
        a.messageColor = n > 0 ? kMsgGreen : kMsgRed;
        a.messageModal = true;
    };
    // 안드로이드 파일 관리자(폴더 선택) 열기. 못 열면 앱 안에서 찾아보기. autoOff: 고르면 자동 찾기를 끔 (처음 실행의 직접 선택)
    auto startSystemPicker = [&](bool autoOff) {
        a.pickAutoOff = autoOff;
        if (plat::OpenFolderPicker()) {
            a.folderPicking = true;
            return;
        }
        a.rootPick = true;
        RootBrowse(a, "\x01");
        Notice(a, T("파일 관리자를 열 수 없어 앱 안에서 찾아봅니다"), kMsgBlue, 4000);
    };
    // 세이브 백업·복원 진행 창. 손가락이 화면에 닿아도 멈추지 않음 (복원이 중간에 끊기지 않게) — 멈추려면 B·뒤로 가기
    std::string backupTitle;
    auto backupProgress = [&](long long done, long long total, const std::string &) {
        bool old = gTouchCancels;
        gTouchCancels = false;
        bool go = drawProgress(Fmt(T("%s  %.1f / %.1f MB"), backupTitle.c_str(), done / 1048576.0, total / 1048576.0), total > 0 ? (double)done / total : 0.0);
        gTouchCancels = old;
        return go;
    };
    auto raInRoms = [&]() {  // RetroArch 가 세이브를 롬 폴더에 두는 설정인지 (설정 파일을 읽을 수 있을 때만)
        for (const auto &v : VolumePaths())
            for (const auto &cfg : RetroArchConfigs(v))
                if (CfgValue(cfg, "savefiles_in_content_dir") == "true") return true;
        return false;
    };
    auto makeBackup = [&](bool states, bool autoMade) {
        backupTitle = autoMade ? T("지금 세이브를 자동 백업 중...") : T("세이브 백업 중...");
        showBusy(backupTitle);
        char stamp[32] = "backup";
        time_t now = time(nullptr);
        if (struct tm *t = localtime(&now)) strftime(stamp, sizeof stamp, "%Y-%m-%d_%H%M%S", t);
        PrepareBackupRoot();
        return CreateBackup(BackupRoot(), stamp, FindSaveSources(VolumePaths(), states), autoMade, backupProgress);
    };
    auto refreshBackups = [&]() {
        gBackups = ListBackups(BackupRoot());
        BuildMenu();
        Clamp(a);
    };
    auto runBackup = [&](bool states) {
        BackupResult res = makeBackup(states, false);
        if (res.ok) PruneBackups(BackupRoot(), kBackupKeep, {res.dir});
        refreshBackups();
        if (res.canceled) { modal(T("백업을 취소했습니다"), false); return; }
        if (!res.ok) { modal(T("백업 실패: ") + BackupError(res.error), false); return; }
        std::string msg = Fmt(T("백업했습니다 (파일 %d개 · %.1f MB)"), res.files, res.bytes / 1048576.0);
        if (res.failed) msg += Fmt(T(" · 읽지 못한 파일 %d개"), res.failed);
        else if (raInRoms())
            msg += T(" · 롬 폴더에 저장되는 RetroArch 세이브는 빠짐");
        modal(msg, res.failed == 0);
    };
    auto runRestore = [&](const BackupInfo b) {
        BackupResult cur = makeBackup(b.states, true);
        if (!cur.ok && cur.error != "empty") {  // 지금 세이브를 지키지 못하면 복원하지 않음 (세이브가 하나도 없으면 그대로 진행)
            refreshBackups();
            modal(cur.canceled ? std::string(T("복원을 취소했습니다")) : T("복원하지 않음 · 지금 세이브의 자동 백업 실패: ") + BackupError(cur.error), false);
            return;
        }
        if (cur.failed) {  // 빠진 파일이 있는 자동 백업은 남기지 않음
            for (const auto &x : ListBackups(BackupRoot()))
                if (x.dir == cur.dir) DeleteBackup(BackupRoot(), x);
            refreshBackups();
            modal(Fmt(T("복원하지 않음 · 지금 세이브 중 읽지 못한 파일 %d개"), cur.failed), false);
            return;
        }
        backupTitle = T("세이브 복원 중...");
        BackupResult res = RestoreBackup(b, backupProgress);
        // 다 되돌렸을 때만 오래된 백업 정리 (방금 만든 자동 백업·되돌린 백업은 남김)
        if (res.ok) PruneBackups(BackupRoot(), kBackupKeep, {cur.dir, b.dir});
        refreshBackups();
        if (res.canceled) modal(T("복원 중단 · 일부만 되돌렸습니다 (이전 세이브는 '복원 전 자동' 백업에 있음)"), false);
        else if (!res.ok) modal(T("복원 실패: ") + BackupError(res.error), false);
        else modal(Fmt(T("세이브를 되돌렸습니다 (파일 %d개)"), res.files), true);
    };
    // 게임 이름 검색: 글 입력 창(안드로이드 키보드)을 열고, 결과는 주 반복에서 받음
    auto openSearch = [&]() {
        if (plat::OpenTextPrompt(T("게임 이름 (초성 가능)"), T("검색"), T("취소"))) a.textAsking = true;
        else Notice(a, T("글 입력 창을 열지 못했습니다"), kMsgRed, 3000);
    };
    auto runSearch = [&](const std::string &q) {
        if (q.empty()) return;
        if (StartSearch(a, q) > 0) {
            a.optPick = false;
            a.optCat = 0;
            gGameCtx = GameCtx();
            BuildMenu();
            Clamp(a);
            a.selChanged = SDL_GetTicks();
        } else {
            Notice(a, Fmt(T("찾은 게임이 없습니다: %s"), q.c_str()), kMsgBlue, 2500);
        }
    };
    // 옵션 창의 항목 실행. 분류 창에서 연 창(테마 선택·롬 폴더·앱·에뮬레이터·BGM)은 B 로 닫으면 그 분류 창으로 돌아옴
    auto runMenu = [&](int idx) {
        const auto &items = OptItems(a.optCat);
        if (idx < 0 || idx >= (int)items.size()) return;
        const MenuItem m = items[idx];
        if (OptCatOf(m.act) > 0) {
            a.optCat = OptCatOf(m.act);
            a.optSel = 0;
            if (a.optCat == 6) refreshBackups();
        } else if (m.act == MenuAct::Info) {  // 보여 주기만 하는 줄
        } else if (m.act == MenuAct::Search) {
            openSearch();
        } else if (m.act == MenuAct::BackupNow || m.act == MenuAct::BackupAll) {
            runBackup(m.act == MenuAct::BackupAll);
            FlushInputs();
        } else if (m.act == MenuAct::BackupItem) {
            for (const auto &b : gBackups)
                if (b.dir == m.arg) { a.backupSel = b; a.backupAsk = 1; }
        } else if (m.act == MenuAct::FtpRecv) {
            openFtp();
        } else if (m.act == MenuAct::Theme) {
            openThemePick();
        } else if (m.act == MenuAct::Refresh) {
            reloadLibrary();
            int n = 0;
            for (const auto &col : a.cols)
                if (!col.virt) n += (int)col.games.size();
            a.message = Fmt(T("게임 목록을 새로 읽었습니다 (%d개)"), n);
            a.messageColor = kMsgGreen;
            a.messageModal = true;
        } else if (m.act == MenuAct::Update) {
            runUpdate(idx);
        } else if (m.act == MenuAct::Language || m.act == MenuAct::Effects || m.act == MenuAct::EdgeFade || m.act == MenuAct::EdgeFadeLevel || m.act == MenuAct::SwapAB || m.act == MenuAct::Overlay ||
                   m.act == MenuAct::Video || m.act == MenuAct::Sort) {
            adjust(m.act, 1);
        } else if (m.act == MenuAct::AppFav) {
            openAppPick();
        } else if (m.act == MenuAct::RootPick) {
            openRootPick(false);
        } else if (m.act == MenuAct::EmuPick) {
            openEmuPick();
        } else if (m.act == MenuAct::GameEmu && !gGameCtx.file.empty()) {  // 이 게임 실행기 (A49)
            openGameEmuPick();
        } else if ((m.act == MenuAct::GameDelRom || m.act == MenuAct::GameDelAll) && !gGameCtx.file.empty()) {
            a.delAsk = m.act == MenuAct::GameDelRom ? 1 : 2;  // 마지막 확인 (A50)
        } else if (m.act == MenuAct::BgmMenu) {
            openBgm();
        } else if (m.act == MenuAct::Exit) {
            SaveState(a);
            running = false;
        }
    };
    Uint32 lastAct = SDL_GetTicks();  // 마지막 조작 시각 (뒤에서 확인한 목록을 조작 중에 바꾸지 않으려고)
    auto act = [&](int b) {
        lastAct = SDL_GetTicks();
        TouchFrameBegin();  // 다음에 그릴 때까지 지난 화면의 자리를 누르지 않게
        if (a.ftpOpen) {  // FTP 화면: B 로 닫기만
            if (b == 1) closeFtp();
            return;
        }
        if (a.messageModal) {  // 알림: B(또는 A)로 닫고, 그 외 입력은 무시
            if (b == 1 || b == 0) {
                a.messageModal = false;
                a.messageHint.clear();
                a.message.clear();
            }
            return;
        }
        if (a.exitAsk) {
            if (b == 0) { SaveState(a); running = false; }
            if (b == 0 || b == 1) a.exitAsk = false;
            return;
        }
        if (a.updLink) {  // 새 버전: A 받아서 설치 · X 브라우저 · B 닫기 / 그 밖: A 브라우저 · B 닫기
            bool newer = gUpdateFound && !gUpdate.version.empty() && !gUpdate.url.empty();
            if (newer && b == 0) {
                runInstall();
                return;
            }
            if (b == 0 || (newer && b == 2)) {
                std::string url = ReleasePageUrl(gUpdateFound ? gUpdate.version : std::string());
                if (gDemo || SDL_OpenURL(url.c_str()) != 0) Notice(a, T("브라우저를 열지 못했습니다. 주소를 직접 입력하세요"), kMsgRed, 4500);
            }
            if (b == 0 || b == 1 || (newer && b == 2)) a.updLink = false;
            return;
        }
        if (a.textAsking) return;     // 글 입력 창이 열려 있음
        if (a.folderPicking) return;  // 파일 관리자에서 고르는 중 (결과는 주 반복에서 받음)
        if (a.rootPick) {  // 롬 폴더 확인·설정·찾아보기
            int n = (int)a.rootItems.size();
            const RootItem *it = a.rootSel < n ? &a.rootItems[a.rootSel] : nullptr;
            if (a.rootFirst && a.rootDir.empty()) {  // 처음 실행 확인 창
                bool found = n && a.rootItems[0].kind == 9;
                if (b == 13 && n) a.rootSel = (a.rootSel + n - 1) % n;
                else if (b == 15 && n) a.rootSel = (a.rootSel + 1) % n;
                else if (b == 0) {
                    if (found) acceptFound();
                    else startSystemPicker(true);
                } else if (b == 1) {
                    if (found) startSystemPicker(true);
                    else a.rootPick = a.rootFirst = false;  // 나중에
                }
                return;
            }
            if (b == 13 && n) a.rootSel = (a.rootSel + n - 1) % n;
            else if (b == 15 && n) a.rootSel = (a.rootSel + 1) % n;
            else if (b == 12 && n) a.rootSel = std::max(0, a.rootSel - 10);
            else if (b == 14 && n) a.rootSel = std::min(n - 1, a.rootSel + 10);
            else if (b == 0 && it && it->kind != 11) {  // 11 = 안내 줄
                if (it->kind == 0 || it->kind == 5) chooseRoot(it->path);
                else if (it->kind == 1) RootBrowse(a, RootParent(a.rootDir));
                else if (it->kind == 6) startSystemPicker(false);
                else if (it->kind == 7) RootBrowse(a, "\x01");
                else if (it->kind == 8) {
                    int keep = a.rootSel;
                    RootsTxtSetAuto(!RootsTxtAutoOn());
                    reloadLibrary();
                    RootBrowse(a, "");
                    for (int i = 0; i < (int)a.rootItems.size(); i++)
                        if (a.rootItems[i].kind == 8) keep = i;
                    a.rootSel = keep;
                } else RootBrowse(a, it->path);  // 하위 폴더·저장소·등록된 폴더 열기
            } else if (b == 2 && it) {
                if (it->kind == 2) chooseRoot(it->path);
                else if (it->kind == 4) {
                    std::string gone = it->path;
                    RootsTxtRemove(gone);
                    reloadLibrary();
                    RootBrowse(a, "");
                    Notice(a, T("롬 폴더 등록을 해제했습니다: ") + gone, kMsgBlue, 3500);
                }
            } else if (b == 1) {
                if (a.rootDir.empty()) a.rootPick = a.rootFirst = false;
                else {
                    std::string from = a.rootDir, up = RootParent(a.rootDir);
                    if (up.empty() && a.rootFirst) RootFirstList(a);  // 처음 실행 중 찾아보기에서 나오면 확인 창으로
                    else RootBrowse(a, up);
                    for (int i = 0; i < (int)a.rootItems.size(); i++)  // 방금 있던 폴더에 커서
                        if (a.rootItems[i].path == from) a.rootSel = i;
                }
            }
            return;
        }
        if (a.appPick) {
            int n = (int)a.appList.size();
            if (b == 13) a.appSel = (a.appSel + n - 1) % n;
            else if (b == 15) a.appSel = (a.appSel + 1) % n;
            else if (b == 12) a.appSel = std::max(0, a.appSel - 10);
            else if (b == 14) a.appSel = std::min(n - 1, a.appSel + 10);
            else if (b == 0) LaunchApp(a, a.appList[a.appSel]);
            else if (b == 11) {  // − (SELECT): 앱 즐겨찾기에 넣기 / 빼기
                std::string key = AppsKey(a.appList[a.appSel].file);
                auto it = std::find(gAppFav.begin(), gAppFav.end(), key);
                if (it != gAppFav.end()) gAppFav.erase(it);
                else gAppFav.push_back(key);
                SaveAppFav();
            } else if (b == 1 || b == 2) {  // 닫을 때 카테고리를 다시 만든다
                a.appPick = false;
                RebuildAppFavorites(a, true);
                BuildMenu();
                Clamp(a);
            }
            a.selChanged = SDL_GetTicks() - 1000;
            return;
        }
        if (a.emuPick) {
            int n = (int)a.emuList.size();
            if (b == 13) a.emuSel = (a.emuSel + n - 1) % n;
            else if (b == 15) a.emuSel = (a.emuSel + 1) % n;
            else if (b == 0 && n > 0 && !a.emuGame.empty()) {  // 이 게임 실행기 (A49)
                const EmuChoice &ch = a.emuList[a.emuSel];
                EmuSetGame(a.emuGame, ch.label);
                a.emuPick = false;
                a.emuGame.clear();
                BuildMenu();
                Notice(a, ch.label.empty() ? std::string(T("이 게임: 폴더·기종 설정을 따릅니다")) : Fmt(T("이 게임: %s 로 실행합니다"), ch.label.c_str()), kMsgGreen, 3000);
            } else if (b == 0 && n > 0) {
                const EmuChoice &ch = a.emuList[a.emuSel];
                bool watching = LibWatchPause();  // 확인하는 스레드도 이 표를 읽음
                EmuSetUser(a.emuKey, ch.label);
                if (watching) LibWatchResume();
                a.emuPick = false;
                Notice(a, ch.label.empty() ? Fmt(T("%s: 자동으로 고릅니다"), a.emuKey.c_str()) : Fmt(T("%s: %s 로 실행합니다"), a.emuKey.c_str(), ch.label.c_str()),
                       kMsgGreen, 3000);
            } else if (b == 1) {
                a.emuPick = false;
                a.emuGame.clear();
            }
            return;
        }
        if (a.delAsk) {  // 롬 삭제 마지막 확인 (A50): A 삭제, B 취소
            if (b == 0 && !gGameCtx.file.empty()) {
                std::string msg;
                bool ok = DeleteGame(a, gGameCtx.file, a.delAsk == 2, msg);
                a.optPick = false;
                a.optCat = 0;
                gGameCtx = GameCtx();
                BuildMenu();
                if (a.mode == Mode::Categories) CloseSearch(a);  // 검색 결과를 모두 지웠으면
                Clamp(a);
                Notice(a, msg, ok ? kMsgGreen : kMsgRed, ok ? 3000 : 6000);
            }
            if (b == 0 || b == 1) a.delAsk = 0;
            return;
        }
        if (a.backupAsk) {
            int ask = a.backupAsk;
            if (ask == 1 && b == 2) a.backupAsk = 2;
            else if (b == 1) a.backupAsk = ask == 2 ? 1 : 0;
            else if (b == 0) {
                a.backupAsk = 0;
                if (ask == 1) {
                    runRestore(a.backupSel);
                    FlushInputs();
                } else {
                    bool ok = DeleteBackup(BackupRoot(), a.backupSel);
                    refreshBackups();
                    a.message = ok ? T("백업을 지웠습니다") : T("백업을 다 지우지 못했습니다");
                    a.messageColor = ok ? SDL_Color{40, 100, 60, 240} : SDL_Color{120, 40, 40, 240};
                    a.messageUntil = SDL_GetTicks() + 2500;
                }
            }
            return;
        }
        if (a.bgmPick) {
            int n = (int)gBgmMenu.size();
            if (b == 13) a.bgmSel = (a.bgmSel + n - 1) % n;
            else if (b == 15) a.bgmSel = (a.bgmSel + 1) % n;
            else if (b == 0) adjust(gBgmMenu[a.bgmSel].act, 1);
            else if ((b == 12 || b == 14) && Adjustable(gBgmMenu[a.bgmSel].act)) adjust(gBgmMenu[a.bgmSel].act, b == 14 ? 1 : -1);
            else if (b == 1 || b == 2) a.bgmPick = false;  // B, 또는 연 버튼(X)을 한 번 더
            return;
        }
        if (a.themePick && a.themeDelAsk >= 0) {  // 테마 지우기 확인
            if (b == 0 && a.themeDelAsk > 0 && a.themeDelAsk < (int)a.themeList.size()) {
                std::string folder = a.themeList[a.themeDelAsk], title = a.themeTitles[a.themeDelAsk];
                bool wasCurrent = folder == gThemeName;
                if (wasCurrent) LoadTheme("");  // 쓰던 테마: 먼저 놓고 지움
                bool ok = RemoveTree(gHome + "/themes/" + folder);
                if (wasCurrent) {
                    // 기본테마가 남아 있으면 그것으로, 없으면 테마 없이
                    auto names = ThemeNames();
                    if (std::find(names.begin(), names.end(), "JoyBasic") != names.end()) LoadTheme("JoyBasic");
                    SaveSettings();
                    a.backs.Clear();
                    a.lastBack.clear();
                    BuildMenu();
                    Clamp(a);
                }
                int keep = a.themeDelAsk;
                openThemePick();
                int lastTheme = 0;  // 내려받기 줄이 아닌 마지막 줄
                for (int i = 0; i < (int)a.themeList.size(); i++)
                    if (!IsThemeSpecial(a.themeList[i])) lastTheme = i;
                a.themeSel = std::min(keep, lastTheme);
                Notice(a, ok ? Fmt(T("테마를 지웠습니다: %s"), (title.empty() ? folder : title).c_str())
                             : Fmt(T("테마를 다 지우지 못했습니다: %s"), folder.c_str()),
                       ok ? kMsgGreen : kMsgRed, 2500);
            }
            if (b == 0 || b == 1) a.themeDelAsk = -1;
            return;
        }
        if (a.packPick) {  // 기본 테마 받기 창
            int n = kPackCount + 1;
            if (b == 13) a.packSel = (a.packSel + n - 1) % n;
            else if (b == 15) a.packSel = (a.packSel + 1) % n;
            else if (b == 0) {
                std::vector<int> which;
                if (a.packSel == 0)
                    for (int i = 0; i < kPackCount; i++) which.push_back(i);
                else
                    which.push_back(a.packSel - 1);
                runThemeDownload(which);
            } else if (b == 1) a.packPick = false;
            a.selChanged = SDL_GetTicks() - 1000;
            return;
        }
        if (a.themePick) {
            int n = (int)a.themeList.size();
            if (b == 0 && a.themeList[a.themeSel] == kThemeFtp) {
                openFtp();
                return;
            }
            if ((b == 2 || b == 11) && a.themeSel > 0 && !IsThemeSpecial(a.themeList[a.themeSel])) {  // X / −: 테마 지우기 (묻고)
                a.themeDelAsk = a.themeSel;
                return;
            }
            if (b == 13) a.themeSel = (a.themeSel + n - 1) % n;
            else if (b == 15) a.themeSel = (a.themeSel + 1) % n;
            else if (b == 0 && IsThemeDownload(a.themeList[a.themeSel])) {
                a.packPick = true;
                a.packSel = 0;
            }
            else if (b == 0) {
                LoadTheme(a.themeList[a.themeSel]);
                SaveSettings();
                a.backs.Clear();
                a.lastBack.clear();
                a.themePick = false;
                BuildMenu();
                a.top = CenterTop(a.sel, true);
                a.catTop = CenterTop(a.catSel, false);
                Clamp(a);
                LayoutNotice(a);
            } else if (b == 1) a.themePick = false;
            a.selChanged = SDL_GetTicks() - 1000;
            return;
        }
        if (a.optPick) {
            const auto &items = OptItems(a.optCat);
            int n = (int)items.size();
            if (b == 13) a.optSel = (a.optSel + n - 1) % n;
            else if (b == 15) a.optSel = (a.optSel + 1) % n;
            else if (b == 0) runMenu(a.optSel);
            else if ((b == 12 || b == 14) && Adjustable(items[a.optSel].act)) adjust(items[a.optSel].act, b == 14 ? 1 : -1);
            else if (b == 1 && a.optCat > 0) {  // 분류 창의 B: 윗단계로 (그 분류에 커서)
                int from = a.optCat;
                a.optCat = OptParent(from);
                a.optSel = 0;
                const auto &up = OptItems(a.optCat);
                for (int i = 0; i < (int)up.size(); i++)
                    if (OptCatOf(up[i].act) == from) a.optSel = i;
            } else if (b == 1 || b == 3) {
                a.optPick = false;
                a.optCat = 0;
                if (!gGameCtx.file.empty()) {  // 이 게임 분류 정리
                    gGameCtx = GameCtx();
                    BuildMenu();
                }
            }
            a.selChanged = SDL_GetTicks() - 1000;
            return;
        }
        if (b == 3) {  // Y: 옵션 (게임 목록이면 맨 위에 «이 게임»)
            gGameCtx = GameCtx();
            if (a.mode == Mode::Games && !a.cols.empty() && !CurCol(a).games.empty()) {
                const Game &g = CurCol(a).games[std::max(0, std::min(a.sel, (int)CurCol(a).games.size() - 1))];
                if (g.launch != kLaunchApp && CurCol(a).shortName != "hbfav") gGameCtx = {g.file, g.title};
            }
            BuildMenu();
            a.optPick = true;
            a.optCat = 0;
            a.optSel = 0;
            return;
        }
        if (b == 2) {  // X: BGM · 소리 설정 (스위치판의 홈브루 메뉴 자리. 앱 목록은 옵션 창에서)
            openBgm();
            return;
        }
        if (a.cols.empty()) {  // 게임 목록이 없음: A = 롬 폴더 고르기
            if (b == 0) openRootPick(false);
            if (b == 1 || b == 10) a.exitAsk = true;
            return;
        }
        int ncol = (int)a.cols.size();
        if (a.mode == Mode::Categories) {
            switch (b) {
            case 12: case 13: case 14: case 15: a.catSel = MoveSel(a.catSel, ncol, false, b); break;
            case 0:
                if (a.catSel < ncol) {
                    if (a.col != a.catSel) { a.col = a.catSel; a.sel = a.top = 0; }
                    a.mode = Mode::Games;
                }
                break;
            case 1: case 10: a.exitAsk = true; return;  // 맨 위 화면의 B (또는 +·START): 종료할지 한 번 더 확인
            }
        } else {
            if (InSearch(a) && (b == 1 || b == 6 || b == 7)) {  // 검색 결과에서 나가기: 검색 전 자리로
                CloseSearch(a);
                a.selChanged = SDL_GetTicks();
                return;
            }
            switch (b) {
            case 12: case 13: case 14: case 15:
                a.sel = MoveSel(a.sel, (int)CurCol(a).games.size(), true, b);
                break;
            case 6: a.col = (a.col + ncol - 1) % ncol; a.catSel = a.col; a.sel = a.top = 0; a.viewTipUntil = 0; break;
            case 7: a.col = (a.col + 1) % ncol; a.catSel = a.col; a.sel = a.top = 0; a.viewTipUntil = 0; break;
            case 0: LaunchGame(a); return;  // 런처는 뒤에 남는다 (에뮬레이터를 끝내면 이 화면으로 돌아옴)
            case 1: a.mode = Mode::Categories; a.catSel = a.col; a.viewTipUntil = 0; break;
            case 8: case 9:  // ZL / ZR: 보기 (전체 → 즐겨찾기 → 최근 실행)
                CurCol(a);
                a.view = (a.view + (b == 9 ? 1 : 2)) % 3;
                a.viewFor = a.col;
                a.sel = a.top = 0;
                a.viewTipUntil = SDL_GetTicks() + 2000;
                break;
            case 11: {  // − (SELECT): 즐겨찾기 넣기/빼기
                if (CurCol(a).games.empty()) break;
                std::string file = CurCol(a).games[a.sel].file;
                if (a.cols[a.col].shortName == "hbfav") {  // 앱 즐겨찾기에서는 빼기만 (넣기는 앱 목록 창)
                    std::string key = AppsKey(file);
                    gAppFav.erase(std::remove(gAppFav.begin(), gAppFav.end(), key), gAppFav.end());
                    SaveAppFav();
                    RebuildAppFavorites(a, true);
                    BuildMenu();
                    Notice(a, T("앱 즐겨찾기에서 뺐습니다"), kMsgBlue, 1500);
                    break;
                }
                bool add = !gFavSet.count(file);
                if (add) gFavSet.insert(file);
                else gFavSet.erase(file);
                SaveFavorites();
                gViewVersion++;
                RebuildFavorites(a, true);
                Notice(a, add ? T("즐겨찾기에 넣었습니다") : T("즐겨찾기에서 뺐습니다"), kMsgBlue, 1500);
                break;
            }
            case 10: a.exitAsk = true; return;
            }
        }
        a.selChanged = SDL_GetTicks();
        Clamp(a);
    };
    // 버튼 눌림·뗌 (방향은 누르고 있으면 반복)
    auto press = [&](int b, bool down) {
        if (b < 0) return;
        if (down) {
            act(b);
            held = b;
            nextRepeat = SDL_GetTicks() + 400;
        } else if (held == b) {
            held = -1;
        }
    };
    // A·B 바꾸기: 컨트롤러·화면 컨트롤러의 A 와 B 가 선택(0)·취소(1) 중 무엇인지
    auto swapAB = [&](int b) { return gSwapAB && (b == 0 || b == 1) ? 1 - b : b; };
    bool overlayOn = false;
    bool inBackground = false;  // 다른 앱이 앞에 있음 (이 프레임을 끝으로 SDL 이 런처를 멈춰 둔다)
    if (wantRootPick.empty() && firstRun && !gShotMode && !gDemo) {
        openRootPick(true);  // 처음 실행: 롬 폴더 고르기 (B = 나중에, 자동으로 찾은 폴더만 씀)
        printf("[rootpick] first run\n");
    }
    if (!firstChoice.empty()) {  // 시험: 처음 실행 확인 창의 선택을 그대로 해 보고 결과 출력
        openRootPick(true);
        bool found = !a.rootItems.empty() && a.rootItems[0].kind == 9;
        if (firstChoice == "A" && found) acceptFound();
        else {
            startSystemPicker(true);
            std::string r;
            if (a.folderPicking && plat::FolderPickerResult(r)) {
                a.folderPicking = false;
                if (!r.empty() && r[0] != '!') chooseRoot(r);
                else printf("PICK %s\n", r.empty() ? "(cancel)" : r.c_str());
            }
        }
        printf("FIRST %s | %s\n", firstChoice.c_str(), a.message.c_str());
        std::ifstream rf(gHome + "/roots.txt", std::ios::binary);
        printf("%s", std::string(std::istreambuf_iterator<char>(rf), {}).c_str());
        return 0;
    }
    if (!removeRoot.empty()) {
        printf("REMOVEROOT %d\n", (int)RootsTxtRemove(removeRoot));
        std::ifstream rf(gHome + "/roots.txt", std::ios::binary);
        printf("%s", std::string(std::istreambuf_iterator<char>(rf), {}).c_str());
        return 0;
    }
    if (!addRoot.empty()) {
        chooseRoot(addRoot);
        printf("ADDROOT %s\n", a.message.c_str());
        std::ifstream rf(gHome + "/roots.txt", std::ios::binary);
        printf("%s", std::string(std::istreambuf_iterator<char>(rf), {}).c_str());
        return 0;
    }
    bool updateAlertPending = false;
    // 뒤에서 하는 롬 폴더 확인의 결과. 바뀌었으면 아무 창도 없고 잠시 조작이 없을 때 목록을 다시 읽음
    auto pollLibrary = [&](bool atOnce) {
        LibWatch w = LibWatchPoll();
        if (w == LibWatch::None || w == LibWatch::Running) return;
        if (w == LibWatch::Same) {
            gLibChecked = true;
            printf("[watch] same %d ms\n", LibWatchMs());
            LibWatchStop();
            return;
        }
        bool busy = a.messageModal || a.optPick || a.bgmPick || a.themePick || a.packPick || a.appPick || a.emuPick || a.rootPick || a.updLink || a.folderPicking || a.textAsking || a.exitAsk || a.delAsk ||
                    a.backupAsk || a.ftpOpen || InSearch(a);
        if (busy || (!atOnce && SDL_GetTicks() - lastAct < 1500)) return;
        printf("[watch] changed %d ms\n", LibWatchMs());
        SaveState(a);
        std::string log;
        LoadGames(a, true, log);
        LoadState(a, true);
        Clamp(a);
        BuildMenu();
        FlushInputs();
        TouchCancel();
        Notice(a, T("롬 폴더가 바뀌어 게임 목록을 새로 읽었습니다"), kMsgGreen, 2500);
    };
    // 터치: 손짓을 고르기·실행으로 (touch.cpp)
    auto runTouch = [&]() {
        for (const TouchAction &t : TouchTake()) {
            if (a.textAsking || a.folderPicking) break;  // 다른 창이 앞에 있음
            lastAct = SDL_GetTicks();
            if (t.type == TouchAction::Button) {
                act(t.button);
                break;  // 화면이 바뀌었을 수 있음: 남은 손짓은 옛 자리 기준이므로 버림
            } else if (t.type == TouchAction::Select || t.type == TouchAction::Activate) {
                if (!t.sel) continue;
                bool changed = *t.sel != t.index;
                *t.sel = t.index;
                if (t.sel == &a.sel || t.sel == &a.catSel) {
                    if (changed) a.selChanged = SDL_GetTicks();
                    Clamp(a);
                }
                if (t.type == TouchAction::Activate) { act(0); break; }
            } else if (t.type == TouchAction::LongPress) {  // 길게: 그 칸을 고르고 옵션 창 (Y)
                if (t.sel && t.index >= 0) {
                    if (*t.sel != t.index) a.selChanged = SDL_GetTicks();
                    *t.sel = t.index;
                    Clamp(a);
                }
                act(3);
            } else if (t.type == TouchAction::Flick && a.mode == Mode::Games) {  // 목록과 엇갈린 방향으로 밀기: 이전·다음 카테고리 (L·R)
                act(t.dir > 0 ? 7 : 6);
            }
        }
    };
    bool updateNotified = gAutoUpdate != "on" || gShotMode || gDemo || !UpdaterEnabled();
    while (running) {
        if (a.folderPicking) {  // 파일 관리자에서 돌아옴: 고른 폴더 적용 (취소면 창 그대로)
            std::string r;
            if (plat::FolderPickerResult(r)) {
                a.folderPicking = false;
                if (!r.empty() && r[0] == '!')
                    Notice(a, r == "!provider" ? std::string(T("이 위치는 실제 폴더가 아닙니다 (클라우드·다른 앱). 내부 저장소나 SD 카드의 폴더를 고르세요"))
                                                : T("고른 폴더의 저장소를 찾지 못했습니다 ") + r,
                           kMsgRed, 5000);
                else if (!r.empty()) chooseRoot(r);
            }
        }
        if (a.textAsking) {  // 글 입력 창이 닫힘: 찾기 (빈 글 = 취소)
            std::string q;
            if (plat::TextPromptResult(q)) {
                a.textAsking = false;
                FlushInputs();
                runSearch(q);
            }
        }
        if (held < 12 && !TouchBusy()) pollLibrary(false);  // 방향 버튼을 누르고 있거나 손가락으로 넘기는 중이면 뒤로
#ifndef __ANDROID__
        // 데스크톱 시험: JOY_TOUCH="tap 640 300;drag 640 500 640 200 300;hold 640 300;wait 500;shot a.png;key 1" (화면 좌표) 를 차례로 하고 끝냄
        if (const char *ts = getenv("JOY_TOUCH")) {
            auto frames = [&](Uint32 ms) {
                for (Uint32 t0 = SDL_GetTicks(); SDL_GetTicks() - t0 < ms;) {
                    TouchUpdate(SDL_GetTicks());
                    runTouch();
                    RenderFrame(a, nullptr);
                    SDL_RenderPresent(a.r);
                    SDL_Delay(8);
                }
            };
            frames(400);
            std::stringstream ss(ts);
            for (std::string cmd; std::getline(ss, cmd, ';');) {
                std::stringstream cs(cmd);
                std::string op, file;
                float x = 0, y = 0, x1 = 0, y1 = 0;
                int ms = 200;
                cs >> op;
                if (op == "tap" || op == "hold") {
                    cs >> x >> y;
                    TouchDown(1, x, y, SDL_GetTicks());
                    frames(op == "hold" ? 700 : 40);
                    TouchUp(1, SDL_GetTicks());
                    frames(500);
                } else if (op == "drag" || op == "pull") {  // pull = 손가락을 떼지 않음
                    cs >> x >> y >> x1 >> y1 >> ms;
                    TouchDown(1, x, y, SDL_GetTicks());
                    for (Uint32 t0 = SDL_GetTicks(), t; (t = SDL_GetTicks() - t0) < (Uint32)ms;) {
                        TouchMove(1, x + (x1 - x) * t / ms, y + (y1 - y) * t / ms, SDL_GetTicks());
                        frames(8);
                    }
                    TouchMove(1, x1, y1, SDL_GetTicks());
                    frames(op == "pull" ? 120 : 1);
                    if (op == "drag") { TouchUp(1, SDL_GetTicks()); frames(2500); }
                } else if (op == "up") { TouchUp(1, SDL_GetTicks()); frames(600);
                } else if (op == "wait") { cs >> ms; frames(ms);
                } else if (op == "key") { cs >> ms; act(ms); frames(500);
                } else if (op == "shot") {
                    cs >> file;
                    RenderFrame(a, nullptr);
                    int ow = W, oh = H;
                    SDL_GetRendererOutputSize(a.r, &ow, &oh);
                    SDL_RenderFlush(a.r);
                    SDL_RenderSetLogicalSize(a.r, 0, 0);
                    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(a.r, nullptr, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch);
                    IMG_SavePNG(sf, file.c_str());
                    SDL_FreeSurface(sf);
                    SDL_RenderSetLogicalSize(a.r, W, H);
                }
                printf("TOUCH %s -> mode=%d cat=%d col=%d sel=%d view=%d opt=%d/%d/%d msg=%s\n", cmd.c_str(), (int)a.mode, a.catSel, a.col, a.sel, a.view,
                       a.optPick, a.optCat, a.optSel, a.message.c_str());
            }
            break;
        }
        // 데스크톱 시험: JOY_KEYS="3,0,0" 버튼을 차례로 누른 뒤 JOY_KEYS_SHOT 에 화면을 찍고 끝냄 (게임별 실행기·롬 삭제 등 창 흐름 확인)
        if (const char *keys = getenv("JOY_KEYS")) {
            if (getenv("JOY_WATCH")) {  // 뒤에서 하는 롬 폴더 확인이 끝난 다음부터
                while (LibWatchPoll() == LibWatch::Running) SDL_Delay(5);
                pollLibrary(true);
                printf("WATCH -> checked=%d mode=%d col=%d sel=%d msg=%s\n", gLibChecked, (int)a.mode, a.col, a.sel, a.message.c_str());
            }
            std::stringstream ks(keys);
            for (std::string tok; std::getline(ks, tok, ',');) {
                act(atoi(tok.c_str()));
                if (a.textAsking) {
                    std::string q;
                    if (plat::TextPromptResult(q)) { a.textAsking = false; runSearch(q); }
                }
                printf("KEY %s -> mode=%d col=%d sel=%d opt=%d/%d emuPick=%d delAsk=%d msg=%s\n", tok.c_str(), (int)a.mode, a.col, a.sel,
                       a.optPick, a.optCat, a.emuPick, a.delAsk, a.message.c_str());
            }
            if (const char *ks2 = getenv("JOY_KEYS_SHOT")) {
                gShotMode = true;
                a.selChanged = SDL_GetTicks() - 1000;
                for (int i = 0; i < 30; i++) { Render(a); SDL_Delay(15); }  // 뒤에서 읽는 테마 그림이 다 올라올 때까지
                Render(a);
                SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
                if (sf) {
                    SDL_RenderReadPixels(a.r, nullptr, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch);
                    IMG_SavePNG(sf, ks2);
                    SDL_FreeSurface(sf);
                }
            }
            break;
        }
#endif
        if (!updateNotified) {  // 시작 시 백그라운드 확인 결과 (새 버전이면 한 번 알림)
            UpdateInfo info;
            std::string err;
            int st = UpdateCheckState(info, err);
            if (st != 0) {
                updateNotified = true;
                if (st == 1 && !gUpdateFound) {
                    gUpdate = info;
                    gUpdateFound = true;
                    BuildMenu();
                    updateAlertPending = true;  // 실행할 때마다 알림 창 (A 로 확인) (#56)
                }
            }
        }
        // 새 버전 알림 창: 다른 확인 창·옵션 창이 닫혀 있을 때 띄움
        if (updateAlertPending && !a.messageModal && !a.optPick && !a.themePick && !a.packPick && !a.appPick && !a.ftpOpen && !a.exitAsk && !a.folderPicking && !a.textAsking && !a.backupAsk) {
            updateAlertPending = false;
            a.message = PadHint(Fmt(T("새 버전 v%s 이 있습니다 (현재 v%s)  ·  [Y] 옵션 → 새 버전 받기"), gUpdate.version.c_str(), CurrentVersion()));
            a.messageColor = kMsgBlue;
            a.messageModal = true;
            a.messageHint = T("[A] 확인");
        }
        // 기기 화면 크기: 창을 만든 직후에는 시스템 막대를 숨기기 전 값일 수 있어 프레임마다 확인한다
        if (UpdateScale(a)) {
            Rescale(a);
            OverlayReset();
        }
        // 화면 비율이 바뀌면 (창 크기 변경·화면 회전) 테마 구성을 다시 맞춘다
        if (LayoutFitKey(gOutAspect) != gTheme.fitKey) LoadTheme(gThemeName);
        ApplyCanvas(a);
        // 화면 컨트롤러: 켬 = 항상, 자동 = 연결된 컨트롤러가 없을 때만. 목록·도움말은 늘 직접 누를 수 있으므로(touch.cpp)
        // 컨트롤러가 있는 기기에서 화면을 만졌다고 띄우지 않는다
#ifdef __ANDROID__
        bool wantOverlay = gOverlayMode == "on" || (gOverlayMode == "auto" && pads.empty() && lastInput != InPad);
#else
        bool wantOverlay = gOverlayMode == "on" || (gOverlayMode == "auto" && pads.empty() && lastInput == InTouch);  // 데스크톱: 키보드가 있으므로 터치했을 때만
#endif
        if (overlayOn && !wantOverlay) {
            std::vector<OverlayPress> rel;
            OverlayReleaseAll(rel);
            for (const auto &r : rel) press(swapAB(r.button), false);
        }
        overlayOn = wantOverlay;
        ReplayWindowEvents();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            // ---- 앱 상태 (다른 앱으로 갔다가 돌아옴)
            if (e.type == SDL_APP_WILLENTERBACKGROUND) {
                inBackground = true;
                TouchReset();
                VideoStop();
                BgmPause();
                held = -1;
                continue;
            }
            if (e.type == SDL_APP_DIDENTERFOREGROUND) {
                inBackground = false;
                gVideoHoldUntil = 0;
                BgmResume();
                EmuForgetInstalled();    // 그 사이 에뮬레이터를 깔았거나 지웠을 수 있음
                gBattery.nextRead = 0;
                held = -1;
                if (!a.appPick) RebuildAppFavorites(a, true);
                {   // 하고 온 게임의 플레이 시간 (정렬된 목록이면 순서가 바뀌므로 커서는 그 게임에)
                    std::string cur = SelFile(a);
                    if (long long sec = FinishPlay()) SDL_Log("[play] %lld s", sec);
                    KeepSel(a, cur);
                }
                SaveState(a);            // 복귀 표시 지움 (런처가 살아 있었음)
                Clamp(a);
                a.selChanged = SDL_GetTicks() - 1000;
                continue;
            }
            if (e.type == SDL_RENDER_DEVICE_RESET) { ResetGpu(a, true); continue; }
            if (e.type == SDL_RENDER_TARGETS_RESET) { ResetGpu(a, false); continue; }
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) { OverlayReset(); continue; }
            // ---- 화면 컨트롤러 (터치)
            if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP || e.type == SDL_FINGERMOTION) {
                std::vector<OverlayPress> ev;
                float px = 0, py = 0;
                bool ok = false, over = OverlayEvent(e, overlayOn, ev, px, py, ok);
                for (const auto &p : ev) press(swapAB(p.button), p.down);
                if (e.type == SDL_FINGERDOWN) {
                    lastInput = InTouch;
                    gTouchUi = true;
                    if (over) TouchCancel();
                }
                if (!over) {  // 화면 컨트롤러의 버튼이 아닌 곳: 목록·도움말을 직접 누르기·밀기 (컨트롤러가 연결되어 있어도)
                    int ow = W, oh = H;
                    SDL_GetRendererOutputSize(a.r, &ow, &oh);
                    float k = std::min(ow / (float)W, oh / (float)H);  // 실제 점 → 화면 좌표 (비율이 달라 생긴 양옆 여백 빼고)
                    float x = (px - (ow - W * k) / 2) / k, y = (py - (oh - H * k) / 2) / k;
                    if (e.type == SDL_FINGERUP) TouchUp(e.tfinger.fingerId, e.tfinger.timestamp);
                    else if (ok && e.type == SDL_FINGERDOWN) TouchDown(e.tfinger.fingerId, x, y, e.tfinger.timestamp);
                    else if (ok) TouchMove(e.tfinger.fingerId, x, y, e.tfinger.timestamp);
                    runTouch();
                }
                continue;
            }
            // ---- 게임 컨트롤러 (Xbox·플스·스위치 프로·휴대기 내장 패드 등)
            if (e.type == SDL_CONTROLLERDEVICEADDED) { openPad(e.cdevice.which); continue; }
            if (e.type == SDL_CONTROLLERDEVICEREMOVED) {
                if (SDL_GameController *gc = SDL_GameControllerFromInstanceID(e.cdevice.which)) SDL_GameControllerClose(gc);
                pads.erase(e.cdevice.which);
                usePad(pads.empty() ? nullptr : SDL_GameControllerFromInstanceID(*pads.begin()));
                lastInput = InNone;  // 컨트롤러가 하나도 없으면 화면 컨트롤러가 뜬다
                held = -1;
                continue;
            }
            if (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) {
                int b = -1;
                switch (e.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_A: b = swapAB(0); break;
                case SDL_CONTROLLER_BUTTON_B: b = swapAB(1); break;
                case SDL_CONTROLLER_BUTTON_X: b = 2; break;
                case SDL_CONTROLLER_BUTTON_Y: b = 3; break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: b = 6; break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: b = 7; break;
                case SDL_CONTROLLER_BUTTON_START: b = 10; break;
                case SDL_CONTROLLER_BUTTON_BACK: b = 11; break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT: b = 12; break;
                case SDL_CONTROLLER_BUTTON_DPAD_UP: b = 13; break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: b = 14; break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN: b = 15; break;
                }
                if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                    lastInput = InPad;
                    gTouchUi = false;
                    TouchCancel();
                    usePad(SDL_GameControllerFromInstanceID(e.cbutton.which));  // 지금 쓰는 컨트롤러 기준으로 버튼 이름 표시
                }
                press(b, e.type == SDL_CONTROLLERBUTTONDOWN);
                continue;
            }
            if (e.type == SDL_CONTROLLERAXISMOTION) {
                int v = e.caxis.value;
                if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
                    bool &st = e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? padZL : padZR;
                    bool on = v > 16000;
                    if (on && !st) { lastInput = InPad; gTouchUi = false; TouchCancel(); act(e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? 8 : 9); }
                    st = on;
                } else if (SDL_GameController *gc = SDL_GameControllerFromInstanceID(e.caxis.which)) {
                    int x = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY);
                    const int dead = 16000;
                    int dir = -1;
                    if (std::abs(y) >= std::abs(x) && std::abs(y) > dead) dir = y < 0 ? 13 : 15;
                    else if (std::abs(x) > dead) dir = x < 0 ? 12 : 14;
                    if (dir != padStickDir) {
                        padStickDir = dir;
                        if (dir >= 0) {
                            lastInput = InPad;
                            gTouchUi = false;
                            TouchCancel();
                            press(dir, true);
                        } else if (held >= 12 && held <= 15) {
                            held = -1;
                        }
                    }
                }
                continue;
            }
            if (e.type == SDL_KEYDOWN) {
                int b = -1;
                switch (e.key.keysym.sym) {
                case SDLK_UP: b = 13; break;
                case SDLK_DOWN: b = 15; break;
                case SDLK_LEFT: b = 12; break;
                case SDLK_RIGHT: b = 14; break;
                case SDLK_q: b = 6; break;
                case SDLK_w: b = 7; break;
                case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: case SDLK_SELECT: b = 0; break;
                case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_AC_BACK: b = 1; break;  // 안드로이드의 뒤로 가기 = 취소
                case SDLK_t: b = 2; break;
                case SDLK_f: b = 11; break;
                case SDLK_z: b = 8; break;
                case SDLK_x: b = 9; break;
                case SDLK_y: case SDLK_MENU: b = 3; break;
                }
                if (b >= 0) {
                    TouchCancel();
                    if (e.key.keysym.sym != SDLK_AC_BACK) { lastInput = InPad; gTouchUi = false; }
                    if (!e.key.repeat || (b >= 12 && b <= 15)) act(b);
                }
            }
        }
        if (held >= 12 && held <= 15 && SDL_GetTicks() >= nextRepeat) {
            act(held);
            nextRepeat = SDL_GetTicks() + 70;
        }
        TouchUpdate(SDL_GetTicks());
        runTouch();
        BgmUpdate();
        RenderFrame(a, nullptr);
        // 미리보기 영상: 창(옵션·앱 목록·알림 등)이 화면을 가리면 멈추고, 선택이 잠시 멈춰 있으면 시작
        // 물러나는 프레임이나 게임을 막 실행한 뒤에 다시 시작하면 다른 앱 뒤에서 소리가 나므로 그때도 멈춘 채로 둔다
        bool videoHold = inBackground || (gVideoHoldUntil && (Sint32)(gVideoHoldUntil - SDL_GetTicks()) > 0);
        VideoEndFrame(SDL_GetTicks() - a.selChanged, !videoHold && !(a.optPick || a.bgmPick || a.themePick || a.packPick || a.appPick || a.emuPick ||
                                                                     a.exitAsk || a.updLink || a.rootPick || a.ftpOpen || a.messageModal || a.backupAsk || a.textAsking));
        if (overlayOn) OverlayDraw(a.r, gPadStartSelect);
        SDL_RenderPresent(a.r);
    }
    // 끝내기 전에 소리를 줄이고 오디오·스레드를 모두 닫는다
    BgmShutdown(400);
    LibWatchStop();
    FtpServerStop();
    ImgLoaderStop();
    VideoStop();
    UpdaterShutdown();
    OverlayShutdown();
    a.text.Clear();
    a.images.Clear();
    a.backs.Clear();
    a.thumbs.Clear();
    for (TTF_Font *f : {a.fTitle, a.fBig, a.fList, a.fInfo, a.fDesc})
        if (f) TTF_CloseFont(f);
    SDL_DestroyRenderer(a.r);
    SDL_DestroyWindow(win);
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
    fflush(nullptr);
    return 0;
}
#endif  // JOY_BUILDER
