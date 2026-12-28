// 사용자 기록 (v2.0.0 에 main.cpp 에서 분리): 즐겨찾기 · 홈브루 즐겨찾기 · 게임별 실행기 · 실행 횟수 · 플레이 시간.
// 모두 /JoyLauncher 아래의 글 파일이고, 저장은 safefile 의 SafeWrite 를 쓴다
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

extern std::string gHome;  // 설정·상태·테마 폴더 (/JoyLauncher)

extern std::set<std::string> gFavSet;    // favorites.txt (롬 파일 경로 한 줄씩)
extern std::vector<std::string> gHbFav;  // homebrew_favorites.txt (nro 의 SD 경로 한 줄씩)
void LoadFavorites();
void SaveFavorites();
void LoadHbFav();
void SaveHbFav();

// 게임별 실행기 (#69): game_emu.txt (core:<코어> 또는 nro:<경로><TAB>롬 경로)
void LoadGameEmus();
void SaveGameEmus();

// 실행 횟수: playcount.txt (횟수<TAB>마지막 실행 시각(유닉스 초)<TAB>롬 경로) — 테마의 {playcount} {lastplayed}
extern unsigned gViewVersion;  // 즐겨찾기·실행 기록이 바뀔 때 +1 (보기 목록 다시 만들기)
struct PlayStat { int count = 0; long long last = 0; };
extern std::map<std::string, PlayStat> gPlay;
void LoadPlayCounts();
void SavePlayCounts();
void CountPlay(const std::string &file);

// 플레이 시간 (v2.0.0): playtime.txt (초<TAB>롬 경로).
// 실행을 예약할 때 cache/playing 에 시작 시각을 남기고(BeginPlay), 런처가 다시 뜰 때 그 차이를 더한다(FinishPlay).
// 게임이 끝나 hbloader 가 런처를 다시 올리면 같은 프로세스다. HOME 에서 끄고 나중에 켜면 다른 프로세스이므로 더하지 않는다
extern std::map<std::string, long long> gPlayTime;
void LoadPlayTimes();
void SavePlayTimes();
void BeginPlay(const std::string &file);
long long FinishPlay();  // 이번에 더한 초 (0 = 없음)
