// 사용자 기록 (v2.0.0 에 main.cpp 에서 분리): 즐겨찾기 · 앱 즐겨찾기 · 실행 횟수 · 플레이 시간.
// 모두 /JoyLauncher 아래의 글 파일이고, 저장은 safefile 의 SafeWrite 를 쓴다
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

extern std::string gHome;  // 설정·상태·테마 폴더 (/JoyLauncher)

extern std::set<std::string> gFavSet;    // favorites.txt (롬 파일 경로 한 줄씩)
extern std::vector<std::string> gAppFav;  // app_favorites.txt ("패키지/액티비티" 한 줄씩)
void LoadFavorites();
void SaveFavorites();
void LoadAppFav();
void SaveAppFav();

// 실행 횟수: playcount.txt (횟수<TAB>마지막 실행 시각(유닉스 초)<TAB>롬 경로) — 테마의 {playcount} {lastplayed}
extern unsigned gViewVersion;  // 즐겨찾기·실행 기록이 바뀔 때 +1 (보기 목록 다시 만들기)
struct PlayStat { int count = 0; long long last = 0; };
extern std::map<std::string, PlayStat> gPlay;
void LoadPlayCounts();
void SavePlayCounts();
void CountPlay(const std::string &file);

// 플레이 시간 (v2.0.0): playtime.txt (초<TAB>롬 경로).
// 게임·앱을 열 때 cache/playing 에 시작 시각을 남기고(BeginPlay), 런처로 돌아오면(또는 다시 켜지면) 그 차이를 더한다(FinishPlay).
// 기기가 잠든 시간은 빠진다. 게임을 끝내지 않고 다른 앱을 쓴 시간은 런처로 돌아올 때까지 들어간다
extern std::map<std::string, long long> gPlayTime;
void LoadPlayTimes();
void SavePlayTimes();
void BeginPlay(const std::string &file);
long long FinishPlay();  // 이번에 더한 초 (0 = 없음)
