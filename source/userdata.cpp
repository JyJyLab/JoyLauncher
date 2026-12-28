// 사용자 기록 읽기·쓰기
#include "userdata.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

#include "pegasus.h"
#include "safefile.h"

#ifdef __SWITCH__
#include <switch.h>
std::string gHome = "/JoyLauncher";
#else
#include <chrono>
std::string gHome = "JoyLauncher";
#endif

// 즐겨찾기: /JoyLauncher/favorites.txt (롬 파일 경로 한 줄씩)
std::set<std::string> gFavSet;

// 홈브루 즐겨찾기: 옵션에서 고른 nro (포팅 게임 등) — /JoyLauncher/homebrew_favorites.txt (nro 의 SD 경로 한 줄씩)
std::vector<std::string> gHbFav;

void SaveHbFav() {
    std::ostringstream o;
    o << "# Joy Launcher homebrew favorites (nro paths on the SD card)\n";
    for (const auto &p : gHbFav) o << p << "\n";
    SafeWrite(gHome + "/homebrew_favorites.txt", o.str());
}

void LoadHbFav() {
    gHbFav.clear();
    std::string path = gHome + "/homebrew_favorites.txt", old = gHome + "/homebrew_games.txt";
    bool migrate = !std::ifstream(path).good() && std::ifstream(old).good();  // 0.9.1 시험판의 "홈브루 게임즈" 기록
    std::ifstream in(migrate ? old : path);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty() && line[0] != '#' && std::find(gHbFav.begin(), gHbFav.end(), line) == gHbFav.end())
            gHbFav.push_back(line);
    }
    in.close();
    if (migrate) {
        SaveHbFav();
        if (std::ifstream(path).good()) remove(old.c_str());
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

// 게임별 실행기 (#69): /JoyLauncher/game_emu.txt (core:<코어> 또는 nro:<경로><TAB>롬 경로)
void LoadGameEmus() {
    std::ifstream in(gHome + "/game_emu.txt");
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        size_t t = line.find('\t');
        if (line.empty() || line[0] == '#' || t == std::string::npos) continue;
        SetGameEmu(line.substr(t + 1), line.substr(0, t));
    }
}
void SaveGameEmus() {
    std::string path = gHome + "/game_emu.txt";
    if (GameEmuMap().empty()) { remove(path.c_str()); return; }
    std::ostringstream o;
    o << "# Joy Launcher per-game emulator (value<TAB>rom path)\n";
    for (const auto &kv : GameEmuMap()) o << kv.second << "\t" << kv.first << "\n";
    SafeWrite(path, o.str());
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
static const long long kMaxPlaySec = 24 * 3600;  // 한 번에 더하는 최대 (시계가 바뀐 경우 등)

static unsigned long long ProcessId() {
#ifdef __SWITCH__
    u64 pid = 0;
    if (R_FAILED(svcGetProcessId(&pid, CUR_PROCESS_HANDLE))) return 0;
    return pid;
#else
    const char *p = getenv("JOY_PID");  // 데스크톱 시험용
    return p ? strtoull(p, nullptr, 10) : 1;
#endif
}
// 켜진 뒤 흐른 초 (본체 시계를 바꿔도 영향 없음)
static long long UptimeSec() {
#ifdef __SWITCH__
    return (long long)(armTicksToNs(armGetSystemTick()) / 1000000000ULL);
#else
    return (long long)std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
#endif
}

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
    o << ProcessId() << '\t' << (long long)time(nullptr) << '\t' << UptimeSec() << '\t' << file << "\n";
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
    unsigned long long pid = strtoull(line.c_str(), nullptr, 10), now = ProcessId();
    if (!now || pid != now) return 0;
    long long wall = (long long)time(nullptr) - atoll(line.c_str() + t1 + 1), up = UptimeSec() - atoll(line.c_str() + t2 + 1);
    long long sec = std::min(std::min(wall, up), kMaxPlaySec);
    if (sec <= 0) return 0;
    gPlayTime[line.substr(t3 + 1)] += sec;
    gViewVersion++;
    SavePlayTimes();
    return sec;
}
