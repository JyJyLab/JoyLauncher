// 사용자 기록 읽기·쓰기
#include "userdata.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

#include "safefile.h"

std::string gHome = "JoyLauncher";

// 즐겨찾기: /JoyLauncher/favorites.txt (롬 파일 경로 한 줄씩)
std::set<std::string> gFavSet;

// 앱 즐겨찾기: 앱 목록에서 고른 안드로이드 앱 — /JoyLauncher/app_favorites.txt ("패키지/액티비티" 한 줄씩)
// (스위치판의 홈브루 즐겨찾기 자리. 카테고리의 테마 그림 이름은 그대로 hbfav)
std::vector<std::string> gAppFav;

void SaveAppFav() {
    std::ostringstream o;
    o << "# Joy Launcher app favorites (package/activity)\n";
    for (const auto &p : gAppFav) o << p << "\n";
    SafeWrite(gHome + "/app_favorites.txt", o.str());
}

void LoadAppFav() {
    gAppFav.clear();
    std::ifstream in(gHome + "/app_favorites.txt");
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty() && line[0] != '#' && std::find(gAppFav.begin(), gAppFav.end(), line) == gAppFav.end())
            gAppFav.push_back(line);
    }
}

void LoadFavorites() {
    gFavSet.clear();
    std::ifstream in(gHome + "/favorites.txt");
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty() && line[0] != '#') gFavSet.insert(line);
    }
}

void SaveFavorites() {
    std::ostringstream o;
    o << "# Joy Launcher favorites (rom paths)\n";
    for (const auto &f : gFavSet) o << f << "\n";
    SafeWrite(gHome + "/favorites.txt", o.str());
}

// 실행 횟수: /JoyLauncher/playcount.txt (횟수<TAB>마지막 실행 시각(유닉스 초)<TAB>롬 경로) — 테마의 {playcount} {lastplayed}
unsigned gViewVersion = 1;  // 즐겨찾기·실행 기록이 바뀔 때 +1 (보기 목록 다시 만들기)
std::map<std::string, PlayStat> gPlay;
void LoadPlayCounts() {
    gPlay.clear();
    std::ifstream in(gHome + "/playcount.txt");
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t t1 = line.find('\t'), t2 = t1 == std::string::npos ? t1 : line.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;
        PlayStat &p = gPlay[line.substr(t2 + 1)];
        p.count = atoi(line.substr(0, t1).c_str());
        p.last = atoll(line.substr(t1 + 1, t2 - t1 - 1).c_str());
    }
}
void SavePlayCounts() {
    std::ostringstream o;
    for (const auto &kv : gPlay) o << kv.second.count << '\t' << kv.second.last << '\t' << kv.first << "\n";
    SafeWrite(gHome + "/playcount.txt", o.str());
}
void CountPlay(const std::string &file) {
    PlayStat &p = gPlay[file];
    gViewVersion++;
    p.count++;
    p.last = (long long)time(nullptr);
    SavePlayCounts();
}

// ---------------------------------------------------------------- 플레이 시간
std::map<std::string, long long> gPlayTime;
static const long long kMaxPlaySec = 12 * 3600;  // 한 번에 더하는 최대 (게임을 켜 둔 채 다른 일을 한 경우 등)

// 안드로이드판은 게임 중에도 뒤에 남지만 시스템이 런처를 끌 수 있으므로, 프로세스가 아니라 "기기를 켠 시각"이 같은지로 이어진 것을 가린다
// (그 사이 기기를 다시 켰거나 시계를 바꿨으면 더하지 않음)
static long long ClockSec(clockid_t id) {
    struct timespec t {};
    return clock_gettime(id, &t) == 0 ? (long long)t.tv_sec : 0;
}
static long long BootAt() { return (long long)time(nullptr) - ClockSec(CLOCK_BOOTTIME); }
// 켜진 뒤 흐른 초. 기기가 잠든(절전) 동안은 멈춤 → 절전 시간은 플레이 시간에 들어가지 않음
static long long UptimeSec() { return ClockSec(CLOCK_MONOTONIC); }

void LoadPlayTimes() {
    gPlayTime.clear();
    std::ifstream in(gHome + "/playtime.txt");
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t t = line.find('\t');
        if (t == std::string::npos || line[0] == '#') continue;
        long long sec = atoll(line.substr(0, t).c_str());
        if (sec > 0) gPlayTime[line.substr(t + 1)] = sec;
    }
}
void SavePlayTimes() {
    std::ostringstream o;
    for (const auto &kv : gPlayTime) o << kv.second << '\t' << kv.first << "\n";
    SafeWrite(gHome + "/playtime.txt", o.str());
}
void BeginPlay(const std::string &file) {
    std::ofstream o(gHome + "/cache/playing", std::ios::trunc);
    o << BootAt() << '\t' << (long long)time(nullptr) << '\t' << UptimeSec() << '\t' << file << "\n";
}
long long FinishPlay() {
    std::string path = gHome + "/cache/playing", line;
    {
        std::ifstream in(path);
        if (!std::getline(in, line)) line.clear();
    }
    remove(path.c_str());
    size_t t1 = line.find('\t'), t2 = t1 == std::string::npos ? t1 : line.find('\t', t1 + 1),
           t3 = t2 == std::string::npos ? t2 : line.find('\t', t2 + 1);
    if (t3 == std::string::npos || t3 + 1 >= line.size()) return 0;
    if (llabs(atoll(line.c_str()) - BootAt()) > 60) return 0;
    long long wall = (long long)time(nullptr) - atoll(line.c_str() + t1 + 1), up = UptimeSec() - atoll(line.c_str() + t2 + 1);
    long long sec = std::min(std::min(wall, up), kMaxPlaySec);
    if (sec <= 0) return 0;
    gPlayTime[line.substr(t3 + 1)] += sec;
    gViewVersion++;
    SavePlayTimes();
    return sec;
}
