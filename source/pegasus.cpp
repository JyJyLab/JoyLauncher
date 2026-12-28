// 게임 목록 읽기
//  1) 페가수스 metadata.pegasus.txt (안드로이드용 launch 는 스위치용으로 변환)
//  2) ES-DE / EmulationStation gamelist.xml
//  3) 목록 파일이 없는 롬 폴더 (폴더 이름·확장자로 기종 자동 인식)
// 같은 롬 파일은 먼저 읽은 쪽 하나만 사용한다.
#include "pegasus.h"
#include "esde.h"
#include "hbmenu.h"
#include "safefile.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <functional>
#include <set>
#include <unordered_map>
#include <sstream>
#include <sys/stat.h>

namespace {

// ---------------------------------------------------------------- 공통 유틸
// 폴더 목록 기억: 목록을 읽는 동안 같은 폴더에서 그림·영상 이름 후보를 수십만 번 확인하므로
// (응애팩 전체 약 30만 번) SD 카드에 매번 묻지 않고 폴더마다 한 번만 읽어 둔다.
struct DirEntry {
    std::string name;
    bool dir;
};
bool gDirCacheOn = false;
std::unordered_map<std::string, std::unordered_map<std::string, DirEntry>> gDirCache;

std::string EntryKey(const std::string &name) {
#ifdef __SWITCH__
    std::string k = name;  // SD 카드(FAT/exFAT)는 대소문자 구분 없음
    for (auto &ch : k) ch = (char)std::tolower((unsigned char)ch);
    return k;
#else
    return name;
#endif
}

const std::unordered_map<std::string, DirEntry> &DirIndex(const std::string &dir) {
    auto it = gDirCache.find(dir);
    if (it != gDirCache.end()) return it->second;
    std::unordered_map<std::string, DirEntry> m;
    if (DIR *d = opendir(dir.c_str())) {
        while (dirent *ent = readdir(d)) {
            std::string n = ent->d_name;
            if (n == "." || n == "..") continue;
            bool isDir;
#ifdef _WIN32  // 테마 빌더 윈도우 빌드: d_type 없음
            struct stat st;
            isDir = stat((dir + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#else
            if (ent->d_type == DT_DIR) isDir = true;
            else if (ent->d_type == DT_REG) isDir = false;
            else {
                struct stat st;
                isDir = stat((dir + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
            }
#endif
            m[EntryKey(n)] = {n, isDir};
        }
        closedir(d);
    }
    return gDirCache.emplace(dir, std::move(m)).first->second;
}

// 기억한 목록에서 찾기. 없으면 nullptr (기억 기능이 꺼져 있으면 사용하지 않음)
const DirEntry *CachedEntry(const std::string &p, bool &usable) {
    usable = false;
    if (!gDirCacheOn) return nullptr;
    size_t slash = p.find_last_of('/');
    if (slash == std::string::npos || slash + 1 >= p.size()) return nullptr;
    usable = true;
    const auto &m = DirIndex(slash == 0 ? "/" : p.substr(0, slash));
    auto it = m.find(EntryKey(p.substr(slash + 1)));
    return it == m.end() ? nullptr : &it->second;
}

bool Exists(const std::string &p) {
    bool usable;
    const DirEntry *e = CachedEntry(p, usable);
    if (usable) return e != nullptr;
    struct stat st;
    return stat(p.c_str(), &st) == 0;
}

bool IsDir(const std::string &p) {
    bool usable;
    const DirEntry *e = CachedEntry(p, usable);
    if (usable) return e && e->dir;
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::string Trim(const std::string &s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string Lower(std::string s) {
    for (auto &c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string Join(const std::string &dir, const std::string &rel) {
    if (rel.empty() || rel[0] == '/') return rel;
    std::string r = rel;
    while (r.rfind("./", 0) == 0) r = r.substr(2);
    return dir + "/" + r;
}

std::string Base(const std::string &path) {
    size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string Stem(const std::string &path) {
    std::string base = Base(path);
    size_t dot = base.find_last_of('.');
    return dot == std::string::npos ? base : base.substr(0, dot);
}

std::string Ext(const std::string &path) {
    std::string base = Base(path);
    size_t dot = base.find_last_of('.');
    return dot == std::string::npos ? "" : Lower(base.substr(dot + 1));
}

// 중복 판정용 경로 키 (대소문자 무시, ./ 정리)
std::string PathKey(std::string p) {
    p = Lower(p);
    size_t q;
    while ((q = p.find("/./")) != std::string::npos) p.erase(q, 2);
    while ((q = p.find("//")) != std::string::npos) p.erase(q, 1);
    return p;
}

std::vector<std::string> ListDir(const std::string &dir, bool dirs) {
    std::vector<std::string> out;
    if (gDirCacheOn) {
        for (const auto &kv : DirIndex(dir))
            if (kv.second.name[0] != '.' && kv.second.dir == dirs) out.push_back(kv.second.name);
        std::sort(out.begin(), out.end());
        return out;
    }
    DIR *d = opendir(dir.c_str());
    if (!d) return out;
    while (dirent *ent = readdir(d)) {
        std::string n = ent->d_name;
        if (n == "." || n == ".." || n[0] == '.') continue;
        if (IsDir(dir + "/" + n) == dirs) out.push_back(n);
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

const char *kImgExts[] = {".png", ".jpg", ".jpeg", ".PNG", ".JPG"};

// 박스아트 찾기: media/<이름>/boxFront.*, 그리고 흔한 이미지 폴더들(<폴더>/<이름>.*)
std::string FindBoxart(const std::string &dir, const std::string &rel) {
    std::string stem = Stem(rel);
    // 페가수스 media/<이름>/ 방식 (대소문자 다른 이름도 확인)
    static const char *mediaNames[] = {"boxFront", "boxfront", "box2dfront", "box", "cartridge", "titlescreen",
                                       "screenshot", "logo", "wheel", "marquee"};
    for (const char *n : mediaNames)
        for (const char *e : kImgExts) {
            std::string m = dir + "/media/" + stem + "/" + n + e;
            if (Exists(m)) return m;
        }
    // 앞쪽일수록 우선. 동영상(video, snap/*.mp4 등)은 쓰지 않음
    static const char *folders[] = {"boxFront", "boxfront", "boxart", "boxarts", "covers", "box", "images", "3dboxes",
                                    "media/images", "media/covers", "media/boxart", "Named_Boxarts", "cartridge",
                                    "titlescreen", "screenshot", "screenshots", "snap", "snaps", "Named_Snaps",
                                    "Named_Titles", "wheel", "logo", "marquee", "marquees"};
    for (const char *f : folders)
        for (const char *e : kImgExts)
            if (Exists(dir + "/" + f + "/" + stem + e)) return dir + "/" + f + "/" + stem + e;
    return "";
}

// 게임 화면 사진(스크린샷·타이틀 화면) 찾기. 동영상은 쓰지 않음
std::string FindScreenshot(const std::string &dir, const std::string &rel) {
    std::string stem = Stem(rel);
    static const char *mediaNames[] = {"screenshot", "screenshots", "snap", "screenshotTitle", "titlescreen", "fanart"};
    for (const char *n : mediaNames)
        for (const char *e : kImgExts) {
            std::string m = dir + "/media/" + stem + "/" + n + e;
            if (Exists(m)) return m;
        }
    static const char *folders[] = {"screenshot", "screenshots", "snap", "snaps", "Named_Snaps", "media/screenshots",
                                    "media/snaps", "titlescreen", "titlescreens", "Named_Titles", "media/titlescreens"};
    for (const char *f : folders)
        for (const char *e : kImgExts)
            if (Exists(dir + "/" + f + "/" + stem + e)) return dir + "/" + f + "/" + stem + e;
    return "";
}

// 미리보기 영상 찾기 (화면 사진이 없을 때 한 장면을 뽑아 쓰기 위해)
std::string FindVideo(const std::string &dir, const std::string &rel) {
    std::string stem = Stem(rel);
    static const char *vexts[] = {".mp4", ".MP4", ".mkv", ".webm", ".avi", ".m4v"};
    for (const char *n : {"video", "videos"})
        for (const char *e : vexts)
            if (Exists(dir + "/media/" + stem + "/" + n + e)) return dir + "/media/" + stem + "/" + n + e;
    static const char *folders[] = {"snap", "snaps", "videos", "video", "media/videos", "Named_Videos", "movies"};
    for (const char *f : folders)
        for (const char *e : vexts)
            if (Exists(dir + "/" + f + "/" + stem + e)) return dir + "/" + f + "/" + stem + e;
    return "";
}

std::string FolderKey(const std::string &name);

// ---------------------------------------------------------------- ES-DE (롬 폴더 밖의 목록·그림)
// ES-DE 는 목록을 ES-DE/gamelists/<기종 폴더>/gamelist.xml 에, 그림·영상을
// ES-DE/downloaded_media/<기종 폴더>/<종류>/<롬 경로(확장자 뺌)>.png 에 둔다 (목록에는 그림 경로가 없음).
std::string gEsdeHint;   // roots.txt 의 esde=<경로>
std::string gEsdeDir;    // 찾은 ES-DE 폴더 ("" = 없음)
std::string gEsdeMedia;  // 그림·영상 폴더 (기본 <ES-DE>/downloaded_media)
std::map<std::string, std::string> gEsdeSysDirs;  // "<상위 폴더>|<기종 폴더 이름>" -> 실제 폴더 ("" = 없음)

std::string ParentDir(const std::string &p) {
    size_t s = p.find_last_of('/');
    return s == std::string::npos || s == 0 ? "" : p.substr(0, s);
}

// parent 안에서 이름이 같은(대소문자 무시) 폴더
std::string EsdeChild(const std::string &parent, const std::string &name) {
    std::string key = parent + "|" + Lower(name);
    auto it = gEsdeSysDirs.find(key);
    if (it != gEsdeSysDirs.end()) return it->second;
    std::string found;
    for (const auto &n : ListDir(parent, true))
        if (Lower(n) == Lower(name)) { found = parent + "/" + n; break; }
    gEsdeSysDirs[key] = found;
    return found;
}

// settings/es_settings.xml 의 MediaDirectory (안드로이드 절대 경로는 ES-DE 폴더 기준으로 바꿈)
std::string EsdeMediaSetting(const std::string &esde) {
    std::ifstream in(esde + "/settings/es_settings.xml", std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string x = ss.str();
    size_t p = x.find("name=\"MediaDirectory\"");
    if (p == std::string::npos) return "";
    size_t v = x.find("value=\"", p);
    if (v == std::string::npos) return "";
    v += 7;
    std::string val = Trim(x.substr(v, x.find('"', v) - v));
    while (!val.empty() && val.back() == '/') val.pop_back();
    if (val.empty()) return "";
    size_t e = val.find("/ES-DE/");
    if (e != std::string::npos && IsDir(esde + val.substr(e + 6))) return esde + val.substr(e + 6);
    if (IsDir(val)) return val;
    if (IsDir(esde + "/" + Base(val))) return esde + "/" + Base(val);
    return "";
}

// ES-DE 폴더 찾기: roots.txt 의 esde=, 롬 폴더 옆(/roms → /ES-DE), 롬 폴더 안
void FindEsde(const std::vector<std::string> &rootDirs) {
    gEsdeDir.clear();
    gEsdeMedia.clear();
    gEsdeSysDirs.clear();
    std::vector<std::string> cand;
    if (!gEsdeHint.empty()) cand.push_back(gEsdeHint);
    for (const auto &r : rootDirs) cand.push_back(ParentDir(r) + "/ES-DE");
    for (const auto &r : rootDirs) cand.push_back(r + "/ES-DE");
    for (const auto &c : cand) {
        if (!IsDir(c + "/gamelists") && !IsDir(c + "/downloaded_media")) continue;
        gEsdeDir = c;
        gEsdeMedia = EsdeMediaSetting(c);
        if (gEsdeMedia.empty()) gEsdeMedia = c + "/downloaded_media";
        return;
    }
}

// <ES-DE>/gamelists/<폴더 이름>/gamelist.xml ("" = 없음)
std::string EsdeGamelist(const std::string &dir) {
    if (gEsdeDir.empty()) return "";
    std::string d = EsdeChild(gEsdeDir + "/gamelists", Base(dir));
    return !d.empty() && Exists(d + "/gamelist.xml") ? d + "/gamelist.xml" : "";
}

// kind 0 = 박스, 1 = 게임 화면, 2 = 영상. rel 은 롬 폴더 기준 경로 (하위 폴더 포함)
std::string EsdeMediaFile(const std::string &dir, const std::string &rel, int kind) {
    if (gEsdeMedia.empty()) return "";
    std::string sys = EsdeChild(gEsdeMedia, Base(dir));
    if (sys.empty()) return "";
    static const std::vector<std::vector<const char *>> types = {
        {"covers", "3dboxes", "physicalmedia", "miniatures", "marquees"}, {"screenshots", "titlescreens", "fanart"}, {"videos"}};
    static const char *vexts[] = {".mp4", ".MP4", ".mkv", ".webm", ".avi", ".m4v"};
    std::string r = rel;
    while (r.rfind("./", 0) == 0) r = r.substr(2);
    size_t dot = r.find_last_of('.');
    std::string noExt = dot == std::string::npos || dot < r.find_last_of('/') + 1 ? r : r.substr(0, dot);
    std::vector<std::string> names = {noExt};
    if (Stem(r) != noExt) names.push_back(Stem(r));
    for (const char *t : types[kind])
        for (const auto &n : names) {
            if (kind == 2) {
                for (const char *e : vexts)
                    if (Exists(sys + "/" + t + "/" + n + e)) return sys + "/" + t + "/" + n + e;
            } else {
                for (const char *e : kImgExts)
                    if (Exists(sys + "/" + t + "/" + n + e)) return sys + "/" + t + "/" + n + e;
            }
        }
    return "";
}

// 그림이 없는 게임만 ES-DE 그림으로 채움 (Pegasus·롬 폴더 쪽 그림이 있으면 그대로)
void AddEsdeMedia(const std::string &dir, const std::string &rel, Game &g) {
    if (gEsdeMedia.empty()) return;
    if (g.boxart.empty()) g.boxart = EsdeMediaFile(dir, rel, 0);
    if (g.screenshot.empty()) g.screenshot = EsdeMediaFile(dir, rel, 1);
    if (g.screenshot.empty() && g.video.empty()) g.video = EsdeMediaFile(dir, rel, 2);
}

// ES-DE 에뮬레이터 표시 이름("MAME 2003-Plus", "PCSX ReARMed", "PPSSPP (Standalone)")을 실행 설정으로.
// 안드로이드 코어 이름 형식으로 만들어 페가수스와 같은 변환(cores.txt 등)을 거친다. 모르면 ""
std::string EsdeEmulatorLaunch(const std::string &label) {
    static const std::vector<std::pair<const char *, const char *>> t = {
        {"ppsspp", "org.ppsspp.ppsspp"},
        {"mame2003plus", "mame2003_plus"}, {"mame2003", "mame2003"}, {"mame2010", "mame2010"}, {"mame2000", "mame2000"},
        {"fbalpha2012neogeo", "fbalpha2012_neogeo"}, {"fbalpha2012cps1", "fbalpha2012_cps1"},
        {"fbalpha2012cps2", "fbalpha2012_cps2"}, {"fbalpha2012cps3", "fbalpha2012_cps3"},
        {"fbalpha2012", "fbalpha2012"}, {"finalburnalpha2012", "fbalpha2012"}, {"fbalpha", "fbalpha"},
        {"finalburnneo", "fbneo"}, {"fbneo", "fbneo"},
        {"pcsxrearmed", "pcsx_rearmed"}, {"beetlepsxhw", "mednafen_psx_hw"}, {"beetlepsx", "mednafen_psx"}, {"swanstation", "swanstation"},
        {"genesisplusgxwide", "genesis_plus_gx_wide"}, {"genesisplusgx", "genesis_plus_gx"}, {"picodrive", "picodrive"},
        {"blastem", "blastem"}, {"gearsystem", "gearsystem"}, {"smsplus", "smsplus"},
        {"mgba", "mgba"}, {"gpsp", "gpsp"}, {"vbam", "vbam"}, {"vbanext", "vba_next"},
        {"snes9x2010", "snes9x2010"}, {"snes9x2005plus", "snes9x2005_plus"}, {"snes9x2005", "snes9x2005"},
        {"snes9x2002", "snes9x2002"}, {"snes9x", "snes9x"}, {"bsnes", "bsnes"}, {"mesens", "mesen-s"},
        {"mesen", "mesen"}, {"fceumm", "fceumm"}, {"nestopia", "nestopia"}, {"quicknes", "quicknes"},
        {"gambatte", "gambatte"}, {"sameboy", "sameboy"}, {"gearboy", "gearboy"},
        {"beetlepcefast", "mednafen_pce_fast"}, {"beetlesupergrafx", "mednafen_supergrafx"}, {"beetlepce", "mednafen_pce"},
        {"beetlewonderswan", "mednafen_wswan"}, {"beetleneopop", "mednafen_ngp"}, {"race", "race"},
        {"beetlelynx", "mednafen_lynx"}, {"handy", "handy"}, {"beetlevb", "mednafen_vb"},
        {"bluemsx", "bluemsx"}, {"fmsx", "fmsx"}, {"dosboxpure", "dosbox_pure"}, {"np2kai", "np2kai"},
        {"flycast", "flycast"}, {"mupen64plusnext", "mupen64plus_next"}, {"melonds", "melonds"}, {"desmume", "desmume"},
        {"beetlesaturn", "mednafen_saturn"}, {"yabasanshiro", "yabasanshiro"}, {"yabause", "yabause"}, {"kronos", "kronos"},
        {"mamecurrent", "mame"},
    };
    std::string key = FolderKey(label);
    if (key.empty()) return "";
    for (const auto &kv : t)
        if (key.find(kv.first) != std::string::npos)
            return std::string(kv.second).find('.') != std::string::npos ? kv.second
                                                                         : std::string("/cores/") + kv.second + "_libretro_android.so";
    return "";
}

bool CoreExists(const std::string &nro) {
#ifdef __SWITCH__
    return Exists(nro);
#else
    // 데스크톱 테스트: JOY_SDROOT 가 있으면 그 아래에서 확인, 없으면 모두 있다고 가정
    const char *root = getenv("JOY_SDROOT");
    if (!root) return true;
    return Exists(std::string(root) + nro);
#endif
}

std::string Quote(const std::string &nro) { return "\"" + nro + "\" \"{file.path}\""; }

// DraStic 스위치판 (DrasticDS_nx). 롬 경로를 넘기면 바로 그 게임을 실행
const char *const kDrastic = "/switch/DrasticDS.nro";
const char *const kDrastic2 = "/switch/drastic/DrasticDS.nro";
// NetherSX2 스위치판 (NaGaa95/NetherSX2_nx, PS2). 첫 인자로 디스크 파일(iso·chd·cso 등)을 주면 바로 그 게임
const char *const kNetherSX2 = "/switch/NetherSX2.nro";
const char *const kNetherSX2b = "/switch/nethersx2/NetherSX2.nro";
// ARMSX2-NX (PalindromicBreadLoaf/ARMSX2-NX, PS2, PCSX2/ARMSX2 기반, 1.7.0). argv[1] 에 디스크 이미지 경로를 주면 바로 부팅
// (main.cpp BootImage). 데이터·BIOS 는 /switch/armsx2 고정. NetherSX2 가 없으면 PS2 기본 실행기
const char *const kArmsx2 = "/switch/armsx2nx.nro";
const char *const kArmsx2b = "/switch/armsx2nx/armsx2nx.nro";
const char *const kArmsx2c = "/switch/armsx2/armsx2nx.nro";
// mupen64plus-nx (JyJyLab, N64 단독 NRO, mupen64plus 원본 + GLideN64). argv[1] 에 롬 경로를 주면 바로 그 게임.
// 동적 재컴파일러(JIT)를 쓰므로 타이틀 오버라이드(전체 메모리)로 실행해야 함. 있으면 N64 기본 실행기
const char *const kMupenNx = "/switch/mupen64plus-nx/mupen64plus-nx.nro";
const char *const kMupenNx2 = "/switch/mupen64plus-nx.nro";
// Dekopon (PalindromicBreadLoaf/dekopon, 3DS, Azahar 기반). 첫 인자로 롬을 주면 바로 그 게임
const char *const kDekopon = "/switch/dekopon.nro";
const char *const kDekopon2 = "/switch/dekopon/dekopon.nro";
// Raikopon (Raibatsu/raikopon, 3DS, Dekopon 포크·최신 Azahar). 첫 인자로 롬
const char *const kRaikopon = "/switch/raikopon.nro";
const char *const kRaikopon2 = "/switch/raikopon/raikopon.nro";
// PPSSPP: 기본판과 ppsspp-nx (NaGaa95/ppsspp-nx, 데이터는 /switch/ppsspp-nx 고정)
const char *const kPpsspp = "/switch/ppsspp/PPSSPP.nro";
const char *const kPpssppNx = "/switch/ppsspp-nx/PPSSPP.nro";

// 에뮬레이터 고르기 (옵션). auto = 있는 것 중 앞의 것
static std::string gPspEmu = "auto", g3dsEmu = "auto";
void SetEmuPrefsImpl(const std::string &psp, const std::string &n3ds) { gPspEmu = psp; g3dsEmu = n3ds; }
bool EmuInstalledImpl(const std::string &which) {
    if (which == "ppsspp") return CoreExists(kPpsspp);
    if (which == "ppsspp-nx") return CoreExists(kPpssppNx);
    if (which == "dekopon") return CoreExists(kDekopon) || CoreExists(kDekopon2);
    if (which == "raikopon") return CoreExists(kRaikopon) || CoreExists(kRaikopon2);
    return false;
}
// 실행할 nro 를 옵션에 맞게 바꾼다 (PSP·3DS 독립 에뮬만). 고른 것이 없으면 그대로
static std::string PreferredNro(const std::string &nro) {
    std::string l = Lower(nro);
    auto first = [](std::initializer_list<const char *> v) -> std::string {
        for (const char *n : v) if (CoreExists(n)) return n;
        return "";
    };
    if (l == Lower(kPpsspp) || l == Lower(kPpssppNx)) {
        // 고른 것 -> 없으면 설치된 것 (하나만 있으면 그것)
        std::string r = gPspEmu == "ppsspp-nx" ? first({kPpssppNx, kPpsspp}) : gPspEmu == "ppsspp" ? first({kPpsspp, kPpssppNx})
                        : CoreExists(nro) ? nro : first({kPpsspp, kPpssppNx});
        return r.empty() ? nro : r;
    }
    if (l == Lower(kDekopon) || l == Lower(kDekopon2) || l == Lower(kRaikopon) || l == Lower(kRaikopon2)) {
        std::string r = g3dsEmu == "raikopon" ? first({kRaikopon, kRaikopon2, kDekopon, kDekopon2})
                        : g3dsEmu == "dekopon" ? first({kDekopon, kDekopon2, kRaikopon, kRaikopon2})
                        : CoreExists(nro) ? nro : first({kDekopon, kDekopon2, kRaikopon, kRaikopon2});
        return r.empty() ? nro : r;
    }
    return nro;
}

// ---------------------------------------------------------------- 기종 표
struct System {
    const char *name;                 // 자동 인식 시 카테고리 이름
    std::vector<std::string> folders; // 폴더 이름 (소문자, 영숫자만). '*' 로 끝나면 접두어
    std::vector<std::string> exts;    // 이 기종 롬 확장자
    std::vector<std::string> targets; // 코어 이름 또는 nro 절대경로 (앞에서부터 있는 것 사용)
};

const std::vector<System> &Systems() {
    static const std::vector<System> s = {
        {"아케이드 (FBA2012)", {"fba2012*", "fbalpha2012*"}, {"zip", "7z"}, {"fbalpha2012", "fbneo"}},
        {"아케이드 (FBNeo)", {"fbneo*", "fba*", "arcade*", "cps1", "cps2", "cps3", "neogeo", "finalburn*"}, {"zip", "7z"}, {"fbneo", "fbalpha2012"}},
        {"아케이드 (MAME)", {"mame*"}, {"zip", "7z"}, {"mame2003_plus", "mame2003"}},
        {"NAOMI", {"naomi*", "atomiswave*"}, {"zip", "7z", "lst", "dat"}, {"flycast"}},
        {"드림캐스트", {"dc", "dreamcast", "segadreamcast"}, {"cdi", "gdi", "chd", "cue", "m3u"}, {"flycast"}},
        {"PlayStation", {"psx", "ps1", "playstation", "playstation1", "ps"}, {"chd", "cue", "pbp", "m3u", "iso", "img", "ccd", "bin"}, {"pcsx_rearmed", "swanstation", "mednafen_psx", "mednafen_psx_hw"}},
        {"PSP", {"psp", "pspminis"}, {"iso", "cso", "chd", "pbp", "elf"}, {kPpsspp, kPpssppNx, "ppsspp"}},
        {"PlayStation 2", {"ps2", "playstation2", "sonyplaystation2"}, {"chd", "iso", "cso", "zso", "gz", "bin", "img", "mdf", "nrg"}, {kNetherSX2, kNetherSX2b, kArmsx2, kArmsx2b, kArmsx2c}},
        {"GBA", {"gba", "gameboyadvance"}, {"gba", "zip", "7z"}, {"mgba", "vba_next", "gpsp"}},
        {"게임보이", {"gb", "gbc", "gameboy", "gameboycolor"}, {"gb", "gbc", "sgb", "zip", "7z"}, {"gambatte", "sameboy", "mgba"}},
        {"패미컴", {"nes", "fc", "famicom", "fds"}, {"nes", "fds", "unf", "unif", "zip", "7z"}, {"fceumm", "nestopia", "mesen"}},
        {"슈퍼패미컴", {"snes", "sfc", "superfamicom", "supernintendo"}, {"sfc", "smc", "swc", "fig", "bs", "zip", "7z"}, {"snes9x", "snes9x2010"}},
        {"메가드라이브", {"md", "megadrive", "genesis", "segacd", "megacd", "mdcd"}, {"md", "gen", "smd", "68k", "sgd", "zip", "7z"}, {"genesis_plus_gx", "picodrive"}},
        {"32X", {"32x", "sega32x"}, {"32x", "zip", "7z"}, {"picodrive"}},
        {"마스터시스템", {"sms", "mastersystem", "mark3", "segamastersystem"}, {"sms", "zip", "7z"}, {"genesis_plus_gx", "smsplus", "gearsystem"}},
        {"게임기어", {"gg", "gamegear"}, {"gg", "zip", "7z"}, {"genesis_plus_gx", "gearsystem"}},
        {"PC엔진", {"pce", "pcengine", "tg16", "turbografx*", "pcecd", "supergrafx", "sgx"}, {"pce", "sgx", "zip", "7z"}, {"mednafen_pce_fast", "mednafen_pce", "geargrafx"}},
        {"원더스완", {"ws", "wsc", "wonderswan*"}, {"ws", "wsc", "pc2", "zip", "7z"}, {"mednafen_wswan"}},
        {"네오지오 포켓", {"ngp", "ngpc", "neogeopocket*"}, {"ngp", "ngc", "zip", "7z"}, {"mednafen_ngp", "race"}},
        {"NDS", {"nds", "nintendods"}, {"nds", "zip", "7z", "rar"}, {kDrastic, kDrastic2, "melonds", "desmume"}},
        {"3DS", {"3ds", "n3ds", "nintendo3ds"}, {"3ds", "cci", "cxi", "3dsx"}, {kDekopon, kDekopon2, kRaikopon, kRaikopon2, "citra"}},
        {"N64", {"n64", "nintendo64"}, {"n64", "z64", "v64", "zip", "7z"}, {kMupenNx, kMupenNx2, "mupen64plus_next", "parallel_n64"}},
        {"새턴", {"ss", "saturn", "segasaturn"}, {}, {"yabasanshiro", "yabause", "kronos", "mednafen_saturn"}},
        {"PC-98", {"pc98", "pc9801"}, {"hdi", "fdi", "d88", "hdm", "nhd"}, {"np2kai"}},
        {"DOS", {"dos", "msdos"}, {"dosz", "exe", "bat", "com"}, {"dosbox_pure"}},
        {"MSX", {"msx", "msx1", "msx2"}, {"mx1", "mx2", "rom", "dsk", "zip", "7z"}, {"bluemsx", "fmsx"}},
        {"아타리 링크스", {"lynx", "atarilynx"}, {"lnx", "zip", "7z"}, {"handy", "mednafen_lynx"}},
        {"버추얼보이", {"vb", "virtualboy"}, {"vb", "vboy", "zip", "7z"}, {"mednafen_vb"}},
        {"PC-FX", {"pcfx"}, {}, {"mednafen_pcfx"}},
        // 1.8 (#54): RetroArch 코어가 있으면 실행하는 기종 (코어가 없으면 목록에 안 나옴)
        {"SG-1000", {"sg1000", "sg1"}, {"sg", "zip", "7z"}, {"genesis_plus_gx", "gearsystem"}},
        {"아타리 2600", {"atari2600", "a2600", "2600"}, {"a26", "bin", "zip", "7z"}, {"stella", "stella2023", "stella2014", "tia"}},
        {"아타리 5200", {"atari5200", "a5200", "5200"}, {"a52", "bin", "zip", "7z"}, {"a5200", "atari800"}},
        {"아타리 7800", {"atari7800", "a7800", "7800"}, {"a78", "bin", "zip", "7z"}, {"prosystem"}},
        {"아타리 재규어", {"atarijaguar", "jaguar"}, {"j64", "jag", "zip"}, {"virtualjaguar"}},
        {"아타리 ST", {"atarist"}, {"st", "msa", "stx", "dim", "ipf", "zip"}, {"hatari"}},
        {"콜레코비전", {"colecovision", "coleco"}, {"col", "rom", "zip", "7z"}, {"gearcoleco", "bluemsx"}},
        {"인텔리비전", {"intellivision", "intv"}, {"int", "bin", "rom", "zip"}, {"freeintv"}},
        {"벡트렉스", {"vectrex"}, {"vec", "bin", "zip", "7z"}, {"vecx"}},
        {"오디세이2", {"odyssey2", "videopac"}, {"bin", "zip", "7z"}, {"o2em"}},
        {"3DO", {"3do", "panasonic3do"}, {"iso", "chd", "cue"}, {"opera"}},
        {"네오지오 CD", {"neogeocd", "neocd", "ngcd"}, {"chd", "cue"}, {"neocd"}},
        {"포켓몬 미니", {"pokemini", "pokemonmini"}, {"min", "zip"}, {"pokemini"}},
        {"게임&워치", {"gameandwatch", "gw"}, {"mgw", "zip"}, {"gw"}},
        {"코모도어 64", {"c64", "commodore64"}, {"d64", "t64", "prg", "crt", "tap", "zip"}, {"vice_x64sc", "vice_x64"}},
        {"아미가", {"amiga", "amiga500", "amiga1200", "amigacd32"}, {"adf", "hdf", "lha", "ipf", "cue", "chd", "zip"}, {"puae", "puae2021"}},
        {"ZX 스펙트럼", {"zxspectrum", "spectrum", "zx"}, {"tzx", "tap", "z80", "sna", "dsk", "zip"}, {"fuse"}},
        {"암스트라드 CPC", {"amstradcpc", "cpc"}, {"dsk", "sna", "cdt", "zip"}, {"cap32", "crocods"}},
        {"X68000", {"x68000", "x68k"}, {"dim", "xdf", "hdf", "2hd", "m3u", "zip"}, {"px68k"}},
        {"ScummVM", {"scummvm"}, {"scummvm", "svm"}, {"scummvm"}},
    };
    return s;
}

int SystemByFolder(const std::string &dirName);
int SystemByExt(const std::string &ext);
// ---------------------------------------------------------------- 개별 에뮬 인식·기종별 실행기 지정 (#55)
// 알려진 개별 에뮬 이름표. /switch 아래 2단계에서 파일 이름(대소문자 무시)으로 찾는다 (nro 안의 제목은 읽지 않음).
// dir: 들어 있어야 하는 폴더 이름 ("" = 아무 곳). 앞의 줄이 먼저 (PPSSPP 기본판·nx 판은 이름이 같아 폴더로 가림)
struct KnownEmu { const char *id, *label, *sys, *file, *dir; };
static const KnownEmu kKnownEmus[] = {
    {"ppsspp-nx", "PPSSPP-nx", "psp", "ppsspp.nro", "ppsspp-nx"},
    {"ppsspp", "PPSSPP", "psp", "ppsspp.nro", ""},
    {"ppsspp", "PPSSPP", "psp", "ppsspp_gl.nro", ""},
    {"drastic", "DraStic", "nds", "drasticds.nro", ""},
    {"drastic", "DraStic", "nds", "drastic.nro", ""},
    {"nethersx2", "NetherSX2", "ps2", "nethersx2.nro", ""},
    {"armsx2nx", "ARMSX2-NX", "ps2", "armsx2nx.nro", ""},
    {"armsx2nx", "ARMSX2-NX", "ps2", "armsx2-nx.nro", ""},
    {"mupen64plus-nx", "mupen64plus-nx", "n64", "mupen64plus-nx.nro", ""},
    {"dekopon", "Dekopon", "3ds", "dekopon.nro", ""},
    {"raikopon", "Raikopon", "3ds", "raikopon.nro", ""},
    {"mgba", "mGBA", "gba", "mgba.nro", ""},
    {"gpsp", "gpSP", "gba", "gpsp.nro", ""},
};
static std::vector<FoundEmu> gFoundEmus;
static bool gEmusScanned = false;
static std::map<std::string, std::string> gEmuOverride;  // 기종 id -> "core:<이름>" / "nro:<경로>"
static std::map<std::string, std::string> gFolderSys;    // 롬 폴더 경로 -> 기종 id / "skip" (수동 기종 지정)
static std::map<std::string, std::string> gFolderEmu;    // 롬 폴더 경로 -> 실행기 (예외, 가장 우선)
static std::string gLastStage;                           // 마지막 BuildLaunch 의 실행기 결정 단계
static std::map<std::string, std::string> gGameEmu;      // 롬 파일 경로 -> 실행기 (게임별 지정, #69, 가장 우선)
// 경로에서 가장 가까운(자신 -> 상위) 폴더 지정. 없으면 nullptr
static const std::string *NearestFolder(const std::map<std::string, std::string> &m, std::string dir) {
    if (m.empty()) return nullptr;
    while (!dir.empty()) {
        auto it = m.find(dir);
        if (it != m.end()) return &it->second;
        size_t sl = dir.find_last_of('/');
        if (sl == std::string::npos || sl == 0) break;
        dir = dir.substr(0, sl);
    }
    return nullptr;
}
static std::string gEmuCachePath;

static std::string SdReal(const std::string &p) {
#ifdef __SWITCH__
    return p;
#else
    const char *root = getenv("JOY_SDROOT");
    return root ? std::string(root) + p : p;
#endif
}

static void SaveEmuCache() {
    if (gEmuCachePath.empty()) return;
    std::ostringstream o;
    for (const auto &e : gFoundEmus) o << e.id << "|" << e.label << "|" << e.sys << "|" << e.path << "\n";
    SafeWrite(gEmuCachePath, o.str());
}

// ARMSX2 두 판은 같은 id(armsx2nx, PS2 실행기 자동 선택 공용)로 두고 이름표만 나눔. 실행 방식은 main.cpp LaunchGame 에서
// NACP 로 다시 가린다 (#72: NaGaa95 판은 롬 경로 인자를 무시)
static std::string ArmsxLabel(const std::string &id, const std::string &label, const std::string &path) {
    if (id != "armsx2nx") return label;
    return IsNagaaArmsx2Nro(path) ? "ARMSX2-nx (NaGaa95)" : "ARMSX2-NX (Yadokari)";
}

void ScanEmusImpl(bool force) {
    if (!force && gEmusScanned) return;
    gFoundEmus.clear();
    std::set<std::string> seen;
    auto check = [&](const std::string &dir, const std::string &name) {
        std::string ln = Lower(name), parent = Lower(Base(dir));
        for (const auto &k : kKnownEmus) {
            if (ln != k.file || (k.dir[0] && parent != k.dir)) continue;
            std::string path = dir + "/" + name;
            if (seen.insert(path).second) gFoundEmus.push_back({k.id, ArmsxLabel(k.id, k.label, path), k.sys, path});
            return;
        }
    };
    auto files = [&](const std::string &dir) {
        std::vector<std::string> out;
        DIR *d = opendir(SdReal(dir).c_str());
        if (!d) return out;
        while (dirent *e = readdir(d)) out.push_back(e->d_name);
        closedir(d);
        std::sort(out.begin(), out.end());
        return out;
    };
    for (const auto &n : files("/switch")) {
        if (n[0] == '.') continue;
        std::string p = "/switch/" + n;
        struct stat st;
        if (stat(SdReal(p).c_str(), &st) != 0) continue;
        if (!S_ISDIR(st.st_mode)) { check("/switch", n); continue; }
        for (const auto &m : files(p))
            if (m[0] != '.') check(p, m);
    }
    gEmusScanned = true;
    SaveEmuCache();
}

void LoadEmusImpl(const std::string &cachePath) {
    gEmuCachePath = cachePath;
    gFoundEmus.clear();
    std::ifstream in(cachePath);
    std::string line;
    bool missing = !in;
    while (std::getline(in, line)) {
        std::vector<std::string> f;
        size_t a = 0, b;
        while ((b = line.find('|', a)) != std::string::npos) { f.push_back(line.substr(a, b - a)); a = b + 1; }
        f.push_back(Trim(line.substr(a)));
        if (f.size() != 4) continue;
        struct stat st;
        if (stat(SdReal(f[3]).c_str(), &st) != 0) { missing = true; break; }  // 옮겼거나 지움 -> 다시 탐색
        gFoundEmus.push_back({f[0], ArmsxLabel(f[0], f[1], f[3]), f[2], f[3]});  // 옛 캐시의 이름표도 바로잡음 (#72)
    }
    gEmusScanned = !missing;
    if (missing) ScanEmusImpl(true);
}

static std::string KnownIdOf(const std::string &path) {
    size_t sl = path.find_last_of('/');
    std::string name = Lower(path.substr(sl + 1)), parent = sl == std::string::npos ? "" : Lower(Base(path.substr(0, sl)));
    for (const auto &k : kKnownEmus)
        if (name == k.file && (!k.dir[0] || parent == k.dir)) return k.id;
    return "";
}
// 고정 경로에 없는 개별 에뮬: 같은 에뮬을 다른 폴더에서 찾았으면 그 경로
static std::string FoundPathFor(const std::string &nro) {
    std::string id = KnownIdOf(nro);
    if (id.empty()) return "";
    for (const auto &f : gFoundEmus)
        if (f.id == id) return f.path;
    return "";
}
const std::vector<FoundEmu> &FoundEmusImpl() { return gFoundEmus; }

std::string SystemId(int sysIdx);
std::vector<EmuSystem> EmuSystemsImpl() {
    std::vector<EmuSystem> out;
    for (size_t i = 0; i < Systems().size(); i++) {
        const System &s = Systems()[i];
        EmuSystem e;
        e.id = SystemId((int)i);
        e.name = s.name;
        for (const auto &t : s.targets)
            if (t[0] != '/' && CoreExists("/retroarch/cores/" + t + "_libretro_libnx.nro") &&
                std::find(e.cores.begin(), e.cores.end(), t) == e.cores.end())
                e.cores.push_back(t);
        for (const auto &t : s.targets) {  // 자동일 때 실제로 쓰는 것
            if (t[0] == '/') {
                std::string p = CoreExists(t) ? t : FoundPathFor(t);
                if (p.empty()) continue;
                for (const auto &f : gFoundEmus) if (f.path == p) e.autoLabel = f.label;
                if (e.autoLabel.empty()) e.autoLabel = Base(p);
            } else if (CoreExists("/retroarch/cores/" + t + "_libretro_libnx.nro")) {
                e.autoLabel = "RetroArch · " + t;
            } else continue;
            break;
        }
        out.push_back(e);
    }
    return out;
}

std::string SystemId(int sysIdx) {
    std::string f = Systems()[sysIdx].folders[0];
    if (!f.empty() && f.back() == '*') f.pop_back();
    return f;
}

std::string GetEmuOverrideImpl(const std::string &sysId) {
    auto it = gEmuOverride.find(sysId);
    return it == gEmuOverride.end() ? "" : it->second;
}
void SetEmuOverrideImpl(const std::string &sysId, const std::string &value) {
    if (value.empty() || value == "auto") gEmuOverride.erase(sysId);
    else gEmuOverride[sysId] = value;
}
const std::map<std::string, std::string> &EmuOverridesImpl() { return gEmuOverride; }

// 지정값 -> 실행할 nro (없어졌으면 "")
static std::string OverrideNro(const std::string &v) {
    std::string nro = v.rfind("core:", 0) == 0 ? "/retroarch/cores/" + v.substr(5) + "_libretro_libnx.nro"
                      : v.rfind("nro:", 0) == 0 ? v.substr(4) : "";
    return !nro.empty() && CoreExists(nro) ? nro : "";
}

// 게임 파일 위치로 기종 id (폴더 -> 상위 폴더 -> 확장자)
static std::string SystemIdOfFile(const std::string &file) {
    size_t sl = file.find_last_of('/');
    std::string d = sl == std::string::npos ? "" : file.substr(0, sl);
    for (int up = 0; up < 2 && !d.empty(); up++) {
        int s = SystemByFolder(Base(d));
        if (s == -2) return "";
        if (s >= 0) return SystemId(s);
        size_t slash = d.find_last_of('/');
        d = slash == std::string::npos ? "" : d.substr(0, slash);
    }
    int s = SystemByExt(Ext(file));
    return s >= 0 ? SystemId(s) : "";
}

// 폴더 수동 기종 지정 -> 기종 번호. 지정 없음 -1, 숨김 -2
int FolderSysIdx(const std::string &dir) {
    const std::string *v = NearestFolder(gFolderSys, dir);
    if (!v) return -1;
    if (*v == "skip") return -2;
    for (size_t i = 0; i < Systems().size(); i++)
        if (SystemId((int)i) == *v) return (int)i;
    return -1;
}

// 스위치 성능/에뮬레이터 부재로 제외하는 폴더
bool ExcludedFolder(const std::string &key) {
    // PS2(NetherSX2)·3DS(Dekopon)는 1.4.0 부터 대상
    static const std::set<std::string> ex = {"gc", "gamecube", "ngc", "wii", "wiiu",
                                             "psvita", "vita", "switch", "ps3", "xbox", "xbox360", "apk", "app", "android",
                                             "win", "windows", "pc"};
    if (ex.count(key)) return true;
    // CPS2·CPS3(캡콤 아케이드)는 이름 안에 ps2·ps3 가 들어 있어도 제외 대상이 아님
    if (key.find("cps") != std::string::npos) return false;
    // "Sony PlayStation 2", "Nintendo 3DS" 처럼 이름 안에 들어 있는 경우
    static const char *part[] = {"playstation3", "playstation4", "ps3", "ps4", "gamecube",
                                 "wiiu", "psvita", "nintendoswitch", "xbox"};
    for (const char *p : part)
        if (key.find(p) != std::string::npos) return true;
    return false;
}

std::string FolderKey(const std::string &name) {
    std::string k;
    for (char c : Lower(name))
        if (std::isalnum((unsigned char)c)) k += c;
    return k;
}

// 폴더 이름(또는 상위 폴더 이름)으로 기종 찾기. 못 찾으면 -1, 제외 폴더면 -2
int SystemByFolder(const std::string &dirName) {
    std::string key = FolderKey(dirName);
    if (key.empty()) return -1;
    if (ExcludedFolder(key)) return -2;
    // "FBNEO ACT" 처럼 단어가 붙은 경우 첫 단어도 확인
    std::string first = FolderKey(dirName.substr(0, dirName.find_first_of(" _-(")));
    if (ExcludedFolder(first)) return -2;
    const auto &sys = Systems();
    for (size_t i = 0; i < sys.size(); i++)
        for (const auto &f : sys[i].folders) {
            bool prefix = !f.empty() && f.back() == '*';
            std::string ff = prefix ? f.substr(0, f.size() - 1) : f;
            if (key == ff || first == ff || (prefix && (key.rfind(ff, 0) == 0 || first.rfind(ff, 0) == 0))) return (int)i;
        }
    return -1;
}


// 확장자만으로 기종 찾기 (확장자가 한 기종에만 쓰이는 경우)
int SystemByExt(const std::string &ext) {
    static const std::map<std::string, std::string> uniq = {
        {"gba", "GBA"}, {"gb", "게임보이"}, {"gbc", "게임보이"}, {"nes", "패미컴"}, {"fds", "패미컴"}, {"sfc", "슈퍼패미컴"},
        {"smc", "슈퍼패미컴"}, {"md", "메가드라이브"}, {"gen", "메가드라이브"}, {"smd", "메가드라이브"}, {"32x", "32X"},
        {"sms", "마스터시스템"}, {"gg", "게임기어"}, {"pce", "PC엔진"}, {"ws", "원더스완"}, {"wsc", "원더스완"},
        {"ngp", "네오지오 포켓"}, {"ngc", "네오지오 포켓"}, {"nds", "NDS"}, {"n64", "N64"}, {"z64", "N64"}, {"v64", "N64"},
        {"cso", "PSP"}, {"pbp", "PlayStation"}, {"cue", "PlayStation"}, {"chd", "PlayStation"}, {"lnx", "아타리 링크스"},
        {"vb", "버추얼보이"}, {"cdi", "드림캐스트"}, {"gdi", "드림캐스트"}, {"hdi", "PC-98"}, {"fdi", "PC-98"}, {"d88", "PC-98"},
        {"dosz", "DOS"}, {"cci", "3DS"}, {"cxi", "3DS"}, {"3ds", "3DS"}, {"zso", "PlayStation 2"},
        {"zip", "아케이드 (FBNeo)"}, {"7z", "아케이드 (FBNeo)"},
        {"a26", "아타리 2600"}, {"a52", "아타리 5200"}, {"a78", "아타리 7800"}, {"j64", "아타리 재규어"}, {"jag", "아타리 재규어"},
        {"col", "콜레코비전"}, {"vec", "벡트렉스"}, {"min", "포켓몬 미니"}, {"mgw", "게임&워치"}, {"d64", "코모도어 64"},
        {"t64", "코모도어 64"}, {"adf", "아미가"}, {"tzx", "ZX 스펙트럼"}, {"cdt", "암스트라드 CPC"}, {"xdf", "X68000"},
        {"msa", "아타리 ST"}, {"scummvm", "ScummVM"}, {"svm", "ScummVM"}, {"sg", "SG-1000"},
    };
    auto it = uniq.find(ext);
    if (it == uniq.end()) return -1;
    const auto &sys = Systems();
    for (size_t i = 0; i < sys.size(); i++)
        if (it->second == sys[i].name) return (int)i;
    return -1;
}

// 메타데이터의 코어 이름 또는 안드로이드 앱 패키지명으로 기종 찾기.
// 못 찾으면 -1, 스위치 대상에서 제외한 기종의 에뮬레이터면 -2.
// (위에서부터 부분 일치. 더 구체적인 이름을 먼저)
int SystemByIdent(const std::string &ident) {
    static const std::vector<std::pair<const char *, const char *>> t = {
        // PS2 (NetherSX2) · 3DS (Dekopon)
        {"aethersx2", "PlayStation 2"}, {"nethersx2", "PlayStation 2"}, {"armsx2", "PlayStation 2"}, {"pcsx2", "PlayStation 2"},
        {"lrps2", "PlayStation 2"}, {"virtualapplications.play", "PlayStation 2"},
        {"citra", "3DS"}, {"lime3ds", "3DS"}, {"azahar", "3DS"}, {"mandarine", "3DS"}, {"panda3ds", "3DS"}, {"dekopon", "3DS"},
        // 제외 기종: PS3·GC/Wii/WiiU·스위치·비타·엑스박스·윈도우
        {"rpcs3", "-"}, {"aps3e", "-"}, {"dolphin", "-"}, {"cemu", "-"}, {"yuzu", "-"}, {"suyu", "-"}, {"sudachi", "-"},
        {"citron", "-"}, {"dev.eden", "-"}, {"strato", "-"}, {"skyline", "-"}, {"ryujinx", "-"}, {"vita3k", "-"},
        {"xenia", "-"}, {"winlator", "-"}, {"mobox", "-"}, {"exagear", "-"}, {"gamehub", "-"},
        // 1.7 까지 기본 숨김이던 기종 (1.8 부터 코어가 있으면 표시, settings.txt 의 hide_cores 로 숨길 수 있음)
        {"melonds", "NDS"}, {"desmume", "NDS"}, {"drastic", "NDS"}, {"nds4droid", "NDS"},
        {"mupen64", "N64"}, {"parallel_n64", "N64"}, {"m64plus", "N64"},
        {"yabause", "새턴"}, {"yabasanshiro", "새턴"}, {"yabasanshioro", "새턴"}, {"kronos", "새턴"},
        {"mednafen_saturn", "새턴"}, {"beetle_saturn", "새턴"},
        {"flycast", "드림캐스트"}, {"reicast", "드림캐스트"}, {"redream", "드림캐스트"},
        // 스위치 대상 기종
        {"duckstation", "PlayStation"}, {"swanstation", "PlayStation"}, {"pcsx", "PlayStation"},
        {"mednafen_psx", "PlayStation"}, {"beetle_psx", "PlayStation"}, {"epsxe", "PlayStation"}, {"fpse", "PlayStation"},
        {"ppsspp", "PSP"},
        {"mesen-s", "슈퍼패미컴"}, {"mesen_s", "슈퍼패미컴"}, {"snes9x", "슈퍼패미컴"}, {"bsnes", "슈퍼패미컴"},
        {"fceumm", "패미컴"}, {"nestopia", "패미컴"}, {"quicknes", "패미컴"}, {"mesen", "패미컴"},
        {"gambatte", "게임보이"}, {"sameboy", "게임보이"}, {"gearboy", "게임보이"}, {"tgbdual", "게임보이"},
        {"gpsp", "GBA"}, {"vba", "GBA"}, {"meteor", "GBA"}, {"myboy", "GBA"}, {"pizzaboy", "GBA"},
        {"blastem", "메가드라이브"}, {"md.emu", "메가드라이브"},
        {"mednafen_pce", "PC엔진"}, {"mednafen_supergrafx", "PC엔진"}, {"beetle_pce", "PC엔진"}, {"geargrafx", "PC엔진"},
        {"mednafen_wswan", "원더스완"}, {"beetle_wswan", "원더스완"},
        {"mednafen_ngp", "네오지오 포켓"}, {"beetle_ngp", "네오지오 포켓"},
        {"mame", "아케이드 (MAME)"}, {"fbneo", "아케이드 (FBNeo)"}, {"fbalpha", "아케이드 (FBNeo)"},
        {"dosbox", "DOS"}, {"np2", "PC-98"}, {"nekop2", "PC-98"}, {"bluemsx", "MSX"}, {"fmsx", "MSX"},
        {"handy", "아타리 링크스"}, {"mednafen_lynx", "아타리 링크스"}, {"mednafen_vb", "버추얼보이"},
        {"mednafen_pcfx", "PC-FX"},
        // 1.8 (#54) 추가 기종
        {"stella", "아타리 2600"}, {"a5200", "아타리 5200"}, {"atari800", "아타리 5200"}, {"prosystem", "아타리 7800"},
        {"virtualjaguar", "아타리 재규어"}, {"hatari", "아타리 ST"}, {"gearcoleco", "콜레코비전"}, {"freeintv", "인텔리비전"},
        {"vecx", "벡트렉스"}, {"o2em", "오디세이2"}, {"opera", "3DO"}, {"4do", "3DO"}, {"neocd", "네오지오 CD"},
        {"pokemini", "포켓몬 미니"}, {"vice", "코모도어 64"}, {"puae", "아미가"}, {"uae", "아미가"}, {"fuse", "ZX 스펙트럼"},
        {"cap32", "암스트라드 CPC"}, {"crocods", "암스트라드 CPC"}, {"px68k", "X68000"}, {"scummvm", "ScummVM"},
        {"gearsystem", "마스터시스템"},
    };
    std::string id = Lower(ident);
    if (id.empty()) return -1;
    for (const auto &kv : t) {
        if (id.find(kv.first) == std::string::npos) continue;
        if (kv.second[0] == '-') return -2;
        const auto &sys = Systems();
        for (size_t i = 0; i < sys.size(); i++)
            if (sys[i].name == std::string(kv.second)) return (int)i;
        return -1;
    }
    return -1;
}

std::string TargetFor(int sysIdx) {
    if (sysIdx < 0) return "";
    for (const auto &t : Systems()[sysIdx].targets) {
        std::string nro = t[0] == '/' ? t : "/retroarch/cores/" + t + "_libretro_libnx.nro";
        if (CoreExists(nro)) return Quote(nro);
        if (t[0] == '/' && !FoundPathFor(t).empty()) return Quote(FoundPathFor(t));  // 다른 폴더에 둔 개별 에뮬
    }
    return "";
}

// 스위치판 기종 판단 (#55): 폴더 -> 상위 폴더 -> 메타데이터 코어 이름(기종 판단에만) -> 확장자.
// 메타데이터의 에뮬 지정(launch·altemulator·nro)은 안드로이드·PC 용이라 실행기 결정에는 쓰지 않는다. -2 = 제외 기종
int FolderSysIdx(const std::string &dir);
// 폴더 예외 에뮬이 있으면 그것 (기종의 코어·에뮬이 없어도 게임을 목록에 남김), 없으면 기종의 실행 대상
std::string FolderTarget(const std::string &dir, int sys) {
    if (const std::string *fe = NearestFolder(gFolderEmu, dir)) {
        std::string nro = OverrideNro(*fe);
        if (!nro.empty()) return Quote(nro);
    }
    return TargetFor(sys);
}
int SystemForGame(const std::string &dir, const std::string &file, const std::string &hint) {
    int fo = FolderSysIdx(dir);  // 수동 기종 지정 (-2 = 숨김)
    if (fo != -1) return fo;
    std::string d = dir;
    for (int up = 0; up < 2 && !d.empty(); up++) {
        int s = SystemByFolder(Base(d));
        if (s != -1) return s;
        size_t slash = d.find_last_of('/');
        d = slash == std::string::npos ? "" : d.substr(0, slash);
    }
    if (!hint.empty()) {
        int s = SystemByIdent(hint);
        if (s != -1) return s;
    }
    return SystemByExt(Ext(file));
}

// 안드로이드용 launch(am start ...)를 스위치 실행 템플릿으로 바꾼다. 변환 불가면 빈 문자열.
// 숨길 코어 (settings.txt hide_cores). SetHiddenCores 로 바꿀 수 있음
std::vector<std::string> gHiddenCores;  // 1.8 부터 기본값 없음 (#54)

// ---------------------------------------------------------------- MAME 계열 롬셋 확인
// 롬셋 이름(zip 이름)이 코어가 지원하는 목록에 있는지 보고 코어를 고른다 (romfs:/sets/<코어>.txt).
#ifdef __SWITCH__
static const char *kSetsDir = "romfs:/sets/";
#else
static const char *kSetsDir = "romfs/sets/";
#endif

const std::set<std::string> *CoreSets(const std::string &core) {
    static std::map<std::string, std::set<std::string>> cache;
    auto it = cache.find(core);
    if (it == cache.end()) {
        std::set<std::string> sets;
        std::ifstream in(std::string(kSetsDir) + core + ".txt");
        std::string line;
        while (std::getline(in, line)) {
            line = Trim(line);
            if (!line.empty()) sets.insert(line);
        }
        it = cache.emplace(core, std::move(sets)).first;
    }
    return it->second.empty() ? nullptr : &it->second;
}

// launch 가 MAME 계열이면 롬셋을 지원하는 코어로 바꾼다. 지원하는 코어가 없으면 "" (숨김).
// prefer: 원래 지정된 코어 (없으면 가벼운 mame2003_plus 부터)
std::string PickMameCore(const std::string &launch, const std::string &file) {
    static const char *mames[] = {"mame2003_plus", "mame2010"};
    std::string prefer;
    for (const char *m : mames)
        if (launch.find(std::string("/") + m + "_libretro") != std::string::npos) prefer = m;
    bool latest = launch.find("mamearcade_libretro") != std::string::npos ||
                  launch.find("/mame_libretro") != std::string::npos;
    if (prefer.empty() && !latest) return launch;  // MAME 계열 아님
    std::string ext = Ext(file);
    if (ext != "zip" && ext != "7z") return launch;
    std::string set = Lower(Stem(file));
    std::vector<std::string> order;
    if (!prefer.empty()) order.push_back(prefer);
    for (const char *m : mames)
        if (prefer != m) order.push_back(m);
    bool anyList = false;
    for (const auto &c : order) {
        const std::set<std::string> *sets = CoreSets(c);
        std::string nro = "/retroarch/cores/" + c + "_libretro_libnx.nro";
        if (!sets) continue;
        anyList = true;
        if (sets->count(set) && CoreExists(nro)) return Quote(nro);
    }
    // 목록 파일이 없으면 판단하지 않고 원래대로
    if (!anyList) return launch;
    return "";
}

// ---------------------------------------------------------------- 코어 대체 설정 (/JoyLauncher/cores.txt)
// [auto] 런처 기본값 (실행할 때마다 다시 씀), [user] 사용자 지정 (런처가 건드리지 않음, auto 보다 우선)
//   형식: <안드로이드 코어 이름 또는 앱 패키지명>=<스위치 코어 이름>[,<다음 후보>...]
//         값이 / 로 시작하면 nro 경로, none 이면 그 코어의 게임을 숨김
typedef std::vector<std::pair<std::string, std::string>> CoreMap;  // 순서 유지

CoreMap gUserCores;

// 코어 이름 정리: 경로·파일 이름 꼬리를 떼고 소문자로 ("/retroarch/cores/fbalpha2012_libretro_libnx.nro" -> "fbalpha2012").
// 코어가 아닌 nro 경로는 소문자 경로 그대로
std::string NormCoreKey(const std::string &s) {
    std::string t = Lower(Trim(s));
    for (const char *suf : {"_libretro_libnx.nro", "_libretro_android.so", "_libretro.so", "_libretro"}) {
        size_t p = t.find(suf);
        if (p == std::string::npos) continue;
        size_t b = t.rfind('/', p);
        b = b == std::string::npos ? 0 : b + 1;
        return t.substr(b, p - b);
    }
    return t;
}

std::vector<std::string> SplitList(const std::string &v) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : v + ",") {
        if (c == ',') {
            cur = Trim(cur);
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}

// 후보 목록에서 스위치에 있는 첫 번째 실행 파일. none 이면 "-" (숨김)
std::string ResolveCores(const std::string &list) {
    for (const auto &c : SplitList(list)) {
        if (Lower(c) == "none") return "-";
        std::string nro = c[0] == '/' ? c : "/retroarch/cores/" + NormCoreKey(c) + "_libretro_libnx.nro";
        if (CoreExists(nro)) return Quote(nro);
    }
    return "";
}

std::vector<std::string> Tokenize(const std::string &s);

// 실행 설정에 적힌 코어 이름 (xxx_libretro_android.so -> xxx), 없으면 앱 패키지/nro 경로, 그것도 없으면 ""
std::string LaunchCoreName(const std::string &launch) {
    size_t p = launch.find("_libretro_android");
    if (p != std::string::npos) {
        size_t b = launch.rfind('/', p);
        return launch.substr(b + 1, p - b - 1);
    }
    for (const auto &t : Tokenize(launch)) {
        if (t.find(".nro") != std::string::npos) return t;
        size_t s = t.find('/');  // -n 패키지/액티비티
        if (t.find('.') != std::string::npos && s != std::string::npos && t[0] != '/') return t.substr(0, s);
    }
    return "";
}

// 바이오스 등 게임이 아닌 아케이드 롬
bool IsBiosName(const std::string &stem) {
    static const std::set<std::string> b = {"neogeo", "pgm", "skns", "qsound", "decocass", "isgsm", "nmk004", "ym2608",
                                            "bubsys", "coleco", "msx", "spectrum", "cchip", "naomi", "naomi2", "awbios",
                                            "hod2bios", "f355bios", "f355dlx", "airlbios", "naomigd", "stvbios",
                                            "konamigx", "cpzn1", "cpzn2", "coh1000c", "coh1000t", "coh1002m", "tps",
                                            "taitofx1", "hng64", "megaplay", "megatech", "segasp", "triforce", "chihiro"};
    return b.count(Lower(stem)) > 0;
}

// ---------------------------------------------------------------- 공용 추가 함수
struct Library {
    std::map<std::string, Collection> cols;
    std::set<std::string> seen;  // PathKey
    std::map<std::string, std::string> shortNames;  // collection 이름 -> shortname
    std::string log;

    bool Add(const std::string &colName, const std::string &sortBy, Game g) {
        std::string key = PathKey(g.file);
        if (seen.count(key)) return false;
        seen.insert(key);
        if (g.sortKey.empty()) g.sortKey = g.title;
        Collection &c = cols[colName];
        c.name = colName;
        // 이 게임이 들어 있는 롬 폴더 이름 (테마 배경을 폴더 이름으로 찾음)
        std::string folder = Base(g.file.substr(0, g.file.find_last_of('/')));
        if (std::find(c.folders.begin(), c.folders.end(), folder) == c.folders.end()) c.folders.push_back(folder);
        if (c.sortBy.empty()) c.sortBy = sortBy.empty() ? colName : sortBy;
        c.games.push_back(g);
        return true;
    }
};

// 메타데이터의 실행 설정(launch)으로 스위치에서 실행할 대상을 정한다 (cur.launch·metaCore·how).
// 실행할 수 없으면(숨김) false. ident: launch 가 없을 때 기종 판단에 쓸 에뮬레이터 이름 (ES-DE 표시 이름 등)
bool ResolveLaunch(const std::string &dir, const std::string &launch, Game &cur, const std::string &ident = "") {
    // 스위치판: 메타데이터의 에뮬 지정은 무시하고 기종만 판단 -> 기종별 실행기(지정 또는 자동)
    cur.metaCore = launch.empty() ? ident : LaunchCoreName(launch);
    int s = SystemForGame(dir, cur.file, cur.metaCore);
    if (s < 0) return false;  // 제외 기종(-2) 또는 기종 모름
    cur.sys = SystemId(s);
    cur.launch = FolderTarget(dir, s);
    cur.how = std::string("기종 판단 (") + Systems()[s].name + ")";
    if (cur.launch.empty()) return false;
    std::string before = cur.launch;
    cur.launch = PickMameCore(cur.launch, cur.file);
    if (cur.launch != before) cur.how += " + MAME 롬셋 목록으로 선택";
    return !cur.launch.empty();
}

// ---------------------------------------------------------------- 1) 페가수스
struct Entry {
    std::string key;
    std::string value;
};

std::vector<Entry> ReadEntries(const std::string &path) {
    std::vector<Entry> out;
    std::ifstream in(path, std::ios::binary);
    if (!in) return out;
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (first) {
            if (line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
                (unsigned char)line[2] == 0xBF)
                line = line.substr(3);
            first = false;
        }
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if ((line[0] == ' ' || line[0] == '\t') && !out.empty()) {
            std::string t = Trim(line);
            std::string &v = out.back().value;
            if (t == ".") v += "\n";
            else if (!v.empty() && v.back() != '\n') v += " " + t;
            else v += t;
            continue;
        }
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        out.push_back({Lower(Trim(line.substr(0, colon))), Trim(line.substr(colon + 1))});
    }
    return out;
}

// 목록 파일이 있는 폴더에서 목록 밖 롬도 등록 (ES-DE·Pegasus 와 같은 동작, BACKLOG #51)
struct AutoOpt {
    std::string col;                       // 넣을 카테고리 (비면 폴더 이름, 자동 인식 카테고리)
    const std::set<std::string> *exts = nullptr;    // 이 확장자만 (Pegasus extensions:)
    const std::set<std::string> *noExts = nullptr;  // 이 확장자 제외 (Pegasus ignore-extensions:)
    const std::string *launch = nullptr;   // 메타데이터의 실행 설정 (Pegasus launch:)
    std::string sort;                      // 카테고리 정렬 이름 (col 을 쓸 때)
};
void ScanAuto(const std::string &dir, Library &lib, const AutoOpt &opt = AutoOpt());

void ParsePegasus(const std::string &dir, Library &lib) {
    // 제외 기종 폴더(ps2, 3ds, win 등)는 목록이 있어도 읽지 않음 (수동 기종 지정이 있으면 그것을 따름)
    if (FolderSysIdx(dir) == -2 || (FolderSysIdx(dir) == -1 && ExcludedFolder(FolderKey(Base(dir))))) {
        lib.log += "[skip] " + dir + "\n";
        return;
    }
    std::vector<Entry> entries = ReadEntries(dir + "/metadata.pegasus.txt");
    std::string colName, colLaunch, colSort;
    std::set<std::string> ignored;
    // 컬렉션마다 extensions: 가 있으면 목록 밖 파일도 같은 컬렉션에 넣는다 (Pegasus 와 같게)
    struct ColScan { std::string name, launch, sort; std::set<std::string> exts, noExts; };
    std::vector<ColScan> colScans;
    auto extList = [](const std::string &v, std::set<std::string> &out) {
        std::string cur;
        for (char ch : v + ",") {
            if (ch == ',' || ch == ' ' || ch == '\t') {
                if (!cur.empty()) { if (cur[0] == '.') cur.erase(0, 1); if (!cur.empty()) out.insert(Lower(cur)); }
                cur.clear();
            } else cur += ch;
        }
    };
    Game cur;
    // 이미지 asset 우선순위: boxFront > box > cartridge > titlescreen > screenshot > logo/wheel > marquee
    static const char *kAssetKeys[] = {"assets.boxfront", "assets.box_front", "assets.box", "assets.boxfull", "assets.box_full",
                                       "assets.cartridge", "assets.titlescreen", "assets.screenshot", "assets.screenshots",
                                       "assets.logo", "assets.wheel", "assets.marquee"};
    const int kAssetN = sizeof(kAssetKeys) / sizeof(kAssetKeys[0]);
    // 게임 화면 사진 우선순위: screenshot > titlescreen
    static const char *kShotKeys[] = {"assets.screenshot", "assets.screenshots", "assets.screenshot_title",
                                      "assets.titlescreen", "assets.title_screen"};
    const int kShotN = sizeof(kShotKeys) / sizeof(kShotKeys[0]);
    std::vector<std::string> shots(kShotN);
    std::string videoAsset;
    std::vector<std::string> assets(kAssetN);
    bool inGame = false;
    int added = 0, missing = 0, unsupported = 0;

    auto flush = [&]() {
        if (!inGame) return;
        inGame = false;
        if (cur.file.empty()) return;
        std::string rel = cur.file;
        // files: 목록이면 첫 파일
        if (rel.find(' ') != std::string::npos && !Exists(Join(dir, rel))) rel = rel.substr(0, rel.find(' '));
        cur.file = Join(dir, rel);
        if (ignored.count(Base(cur.file))) return;
        if (Ext(cur.file) == "custom" || Ext(cur.file) == "apk") { unsupported++; return; }  // 안드로이드 앱 실행용 항목
        if (!Exists(cur.file)) { missing++; return; }
        std::string launch = cur.launch.empty() ? colLaunch : cur.launch;
        if (!ResolveLaunch(dir, launch, cur)) { unsupported++; return; }
        // assets.* 중 실제로 있는 이미지 중 우선순위가 가장 높은 것, 없으면 폴더 탐색
        cur.boxart.clear();
        for (const std::string &a : assets)
            if (!a.empty() && Exists(Join(dir, a))) { cur.boxart = Join(dir, a); break; }
        if (cur.boxart.empty()) cur.boxart = FindBoxart(dir, rel);
        cur.screenshot.clear();
        for (const std::string &a : shots)
            if (!a.empty() && Exists(Join(dir, a))) { cur.screenshot = Join(dir, a); break; }
        if (cur.screenshot.empty()) cur.screenshot = FindScreenshot(dir, rel);
        cur.video.clear();
        if (cur.screenshot.empty()) {
            if (!videoAsset.empty() && Exists(Join(dir, videoAsset))) cur.video = Join(dir, videoAsset);
            else cur.video = FindVideo(dir, rel);
        }
        AddEsdeMedia(dir, rel, cur);
        std::string name = colName.empty() ? Base(dir) : colName;
        if (lib.Add(name, colSort, cur)) added++;
    };

    for (const Entry &e : entries) {
        if (e.key == "collection") {
            flush();
            colScans.push_back(ColScan());
            colScans.back().name = e.value;
            colName = e.value;
            colLaunch.clear();
            colSort.clear();
            continue;
        }
        if (e.key == "game") {
            flush();
            cur = Game();
            std::fill(assets.begin(), assets.end(), std::string());
            std::fill(shots.begin(), shots.end(), std::string());
            videoAsset.clear();
            cur.title = e.value;
            inGame = true;
            continue;
        }
        if (!inGame) {
            if (e.key == "launch" || e.key == "command") colLaunch = e.value;
            else if (e.key == "sort-by" || e.key == "sort_by") colSort = e.value;
            else if ((e.key == "extension" || e.key == "extensions") && !colScans.empty()) extList(e.value, colScans.back().exts);
            else if ((e.key == "ignore-extension" || e.key == "ignore-extensions") && !colScans.empty())
                extList(e.value, colScans.back().noExts);
            else if ((e.key == "shortname" || e.key == "short_name") && !colName.empty() && !e.value.empty() &&
                     !lib.shortNames.count(colName))
                lib.shortNames[colName] = e.value;
            else if (e.key == "ignore-file" || e.key == "ignore-files") {
                ignored.insert(Base(e.value));
                lib.seen.insert(PathKey(Join(dir, e.value)));  // 플레이리스트·자동 인식에서도 숨김
            }
            continue;
        }
        if (e.key == "file" || e.key == "files") cur.file = e.value;
        else if (e.key == "launch" || e.key == "command") cur.launch = e.value;
        else if (e.key == "developer") cur.developer = e.value;
        else if (e.key == "genre") cur.genre = e.value;
        else if (e.key == "release") cur.release = e.value;
        else if (e.key == "players") cur.players = e.value;
        else if (e.key == "description" || e.key == "summary") cur.description = e.value;
        else if (e.key == "sort-title" || e.key == "sort_title") cur.sortKey = e.value;
        else if (e.key.compare(0, 7, "assets.") == 0) {
            for (int i = 0; i < kAssetN; i++)
                if (e.key == kAssetKeys[i] && assets[i].empty()) assets[i] = e.value;  // video 등은 무시
            for (int i = 0; i < kShotN; i++)
                if (e.key == kShotKeys[i] && shots[i].empty()) shots[i] = e.value;
            if ((e.key == "assets.video" || e.key == "assets.videos") && videoAsset.empty()) videoAsset = e.value;
        }
    }
    flush();
    char buf[512];
    snprintf(buf, sizeof(buf), "[pegasus] %s: %d (missing %d, unsupported %d)\n", dir.c_str(), added, missing, unsupported);
    lib.log += buf;
    // 컬렉션 설정(launch·sort-by)은 컬렉션 끝까지 쌓이므로 마지막 값을 다시 읽어 둔다
    {
        size_t ci = (size_t)-1;
        bool inG = false;
        for (const Entry &e : entries) {
            if (e.key == "collection") { ci++; inG = false; continue; }
            if (e.key == "game") { inG = true; continue; }
            if (inG || ci >= colScans.size()) continue;
            if (e.key == "launch" || e.key == "command") colScans[ci].launch = e.value;
            else if (e.key == "sort-by" || e.key == "sort_by") colScans[ci].sort = e.value;
        }
    }
    for (const ColScan &c : colScans) {
        if (c.exts.empty()) continue;  // files: 만 있는 컬렉션은 목록 전용 (Pegasus 와 같음)
        AutoOpt o;
        o.col = c.name.empty() ? Base(dir) : c.name;
        o.exts = &c.exts;
        o.noExts = &c.noExts;
        o.launch = &c.launch;
        o.sort = c.sort;
        ScanAuto(dir, lib, o);
    }
}

// ---------------------------------------------------------------- 2) gamelist.xml
std::string XmlUnescape(std::string s) {
    static const std::pair<const char *, const char *> ents[] = {
        {"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&#39;", "'"}};
    for (const auto &e : ents) {
        size_t p;
        while ((p = s.find(e.first)) != std::string::npos) s.replace(p, strlen(e.first), e.second);
    }
    return Trim(s);
}

std::string XmlTag(const std::string &block, const char *tag) {
    std::string open = std::string("<") + tag + ">", close = std::string("</") + tag + ">";
    size_t a = block.find(open);
    if (a == std::string::npos) return "";
    a += open.size();
    size_t b = block.find(close, a);
    return b == std::string::npos ? "" : XmlUnescape(block.substr(a, b - a));
}

// xmlPath: 롬 폴더 밖의 목록 (ES-DE/gamelists/<폴더>/gamelist.xml). 비어 있으면 <dir>/gamelist.xml
void ParseGamelist(const std::string &dir, Library &lib, const std::string &xmlPath = "") {
    bool esde = !xmlPath.empty();
    if (FolderSysIdx(dir) == -2 || (FolderSysIdx(dir) == -1 && ExcludedFolder(FolderKey(Base(dir))))) {
        lib.log += "[skip] " + dir + "\n";
        return;
    }
    std::ifstream in(esde ? xmlPath : dir + "/gamelist.xml", std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string xml = ss.str();
    // 기종 전체 에뮬레이터 (ES-DE: 목록 맨 앞 <alternativeEmulator><label>)
    std::string sysEmu;
    size_t ae = xml.find("<alternativeEmulator>");
    if (ae != std::string::npos && ae < xml.find("<gameList")) {
        size_t aeEnd = xml.find("</alternativeEmulator>", ae);
        sysEmu = XmlTag(xml.substr(ae, aeEnd == std::string::npos ? std::string::npos : aeEnd - ae), "label");
    }
    // ES-DE 는 폴더 이름이 곧 기종 이름(gba, megadrive) → 카테고리는 런처의 기종 이름으로
    int sys = FolderSysIdx(dir) >= 0 ? FolderSysIdx(dir) : SystemByFolder(Base(dir));
    std::string col = esde && sys >= 0 ? Systems()[sys].name : Base(dir);
    int added = 0, missing = 0, unsupported = 0;
    size_t pos = 0;
    while ((pos = xml.find("<game", pos)) != std::string::npos) {
        if (xml.compare(pos, 6, "<game>") != 0 && xml.compare(pos, 6, "<game ") != 0) { pos += 5; continue; }
        size_t end = xml.find("</game>", pos);
        if (end == std::string::npos) break;
        std::string blk = xml.substr(pos, end - pos);
        pos = end + 7;
        if (XmlTag(blk, "hidden") == "true") {
            std::string hp = XmlTag(blk, "path");
            if (!hp.empty()) lib.seen.insert(PathKey(Join(dir, hp)));  // 목록 밖 자동 등록에서도 숨김
            continue;
        }
        Game g;
        std::string rel = XmlTag(blk, "path");
        if (rel.empty()) continue;
        g.file = Join(dir, rel);
        if (!Exists(g.file) || IsDir(g.file)) { missing++; continue; }
        g.title = XmlTag(blk, "name");
        if (g.title.empty()) g.title = Stem(rel);
        g.description = XmlTag(blk, "desc");
        g.developer = XmlTag(blk, "developer");
        g.genre = XmlTag(blk, "genre");
        g.players = XmlTag(blk, "players");
        std::string rd = XmlTag(blk, "releasedate");
        if (rd.size() >= 4) g.release = rd.substr(0, 4);
        std::string emu = XmlTag(blk, "altemulator");
        if (emu.empty()) emu = sysEmu;
        if (!ResolveLaunch(dir, EsdeEmulatorLaunch(emu), g, Lower(emu))) { unsupported++; continue; }
        g.how = std::string(esde ? "ES-DE gamelist" : "gamelist.xml") + (emu.empty() ? "" : " (" + emu + ")") + ", " + g.how;
        std::string img = XmlTag(blk, "image");
        if (img.empty()) img = XmlTag(blk, "thumbnail");
        g.boxart = !img.empty() && Exists(Join(dir, img)) ? Join(dir, img) : FindBoxart(dir, rel);
        g.screenshot = FindScreenshot(dir, rel);
        if (g.screenshot.empty()) g.video = FindVideo(dir, rel);
        AddEsdeMedia(dir, rel, g);
        if (lib.Add(col, "", g)) added++;
    }
    char buf[640];
    snprintf(buf, sizeof(buf), "[%s] %s: %d (missing %d, unsupported %d)\n", esde ? "esde" : "gamelist", dir.c_str(), added,
             missing, unsupported);
    lib.log += buf;
    // 목록에 없는 롬도 같은 카테고리로 (ES-DE 는 폴더를 먼저 다 찾고 gamelist 는 정보만 덧씌움)
    AutoOpt o;
    o.col = col;
    ScanAuto(dir, lib, o);
}

// ---------------------------------------------------------------- 3) 목록 없는 롬 폴더
bool NeverRomExt(const std::string &e) {
    static const std::set<std::string> never = {"txt", "xml", "json", "png", "jpg", "jpeg", "gif", "bmp", "mp4", "mkv",
                                                "avi", "pdf", "nfo", "dat", "ini", "cfg", "srm", "sav", "state", "db",
                                                "lpl", "log", "htm", "html", "ips", "bps", "ups", "xdelta", "sha1",
                                                "md5", "sfv", "url", "lnk", "pegasus", "webp", "mp3", "ogg", "wav"};
    return never.count(Lower(e)) > 0;
}
// 수동 기종 지정 폴더용: 문서·그림·세이브가 아니면 롬 (기종 표에 없는 확장자도)
bool AnyRomExt(const std::string &file) { return !Ext(file).empty() && !NeverRomExt(Ext(file)); }
bool IsRomFile(const std::string &file, int sysIdx) {
    std::string e = Ext(file);
    if (e.empty()) return false;
    if (NeverRomExt(e)) return false;
    static const std::set<std::string> never = {"txt", "xml", "json", "png", "jpg", "jpeg", "gif", "bmp", "mp4", "mkv",
                                                "avi", "pdf", "nfo", "dat", "ini", "cfg", "srm", "sav", "state", "db",
                                                "lpl", "log", "htm", "html", "ips", "bps", "ups", "xdelta", "sha1",
                                                "md5", "sfv", "url", "lnk", "pegasus"};
    if (never.count(e)) return false;
    // .md 는 메가드라이브 폴더에서만 롬 (그 밖에서는 README.md 같은 문서)
    if (e == "md" && (sysIdx < 0 || std::string(Systems()[sysIdx].name) != "메가드라이브")) return false;
    if (sysIdx >= 0) {
        const auto &ex = Systems()[sysIdx].exts;
        if (ex.empty()) return e == "chd" || e == "cue" || e == "iso" || e == "m3u" || e == "ccd";
        return std::find(ex.begin(), ex.end(), e) != ex.end();
    }
    return SystemByExt(e) >= 0;
}

void ScanAuto(const std::string &dir, Library &lib, const AutoOpt &opt) {
    int fo = FolderSysIdx(dir);
    int sys = fo != -1 ? fo : SystemByFolder(Base(dir));
    if (sys == -2) return;
    if (fo == -1 && !opt.col.empty() && ExcludedFolder(FolderKey(Base(dir)))) return;
    std::vector<std::string> files = ListDir(dir, false);
    // m3u 가 가리키는 디스크 파일, cue 와 짝인 bin 은 숨김
    std::set<std::string> hide;
    for (const auto &f : files) {
        std::string e = Ext(f);
        if (e == "m3u") {
            std::ifstream in(dir + "/" + f);
            std::string line;
            while (std::getline(in, line)) {
                line = Trim(line);
                if (!line.empty() && line[0] != '#') hide.insert(Lower(Base(line)));
            }
        }
        if (e == "cue") {
            std::string st = Lower(Stem(f));
            for (const auto &g : files)
                if (Ext(g) == "bin" && Lower(g).rfind(st, 0) == 0) hide.insert(Lower(g));
        }
    }
    int added = 0;
    for (const auto &f : files) {
        if (hide.count(Lower(f))) continue;
        if (opt.exts) {
            // Pegasus extensions: 가 정한 확장자 (기종 표의 확장자와 상관없이)
            if (!opt.exts->count(Lower(Ext(f))) || (opt.noExts && opt.noExts->count(Lower(Ext(f))))) continue;
        } else if (fo >= 0 ? !IsRomFile(f, sys) && !AnyRomExt(f) : !IsRomFile(f, sys)) continue;  // 수동 기종 폴더: 문서·그림 말고는 롬
        if (lib.seen.count(PathKey(dir + "/" + f))) continue;  // 목록에 이미 있음·ignore-files·hidden
        if (Ext(f) == "zip" && IsBiosName(Stem(f))) continue;
        Game g;
        g.file = dir + "/" + f;
        g.title = Stem(f);
        if (sys < 0) sys = SystemForGame(dir, g.file, "");
        if (sys >= 0) g.sys = SystemId(sys);
        g.launch = sys >= 0 ? FolderTarget(dir, sys) : "";
        g.how = opt.col.empty() ? "메타데이터 없음, 폴더 이름/확장자로 추정" : "목록에 없는 파일, 폴더 이름/확장자로 추정";
        bool user = false;
        if (opt.launch && !opt.launch->empty()) {
            // 메타데이터 컬렉션의 launch 로 (목록 항목과 같은 방식)
            if (!ResolveLaunch(dir, *opt.launch, g)) continue;
            g.how = "목록에 없는 파일, 컬렉션 launch, " + g.how;
            user = true;  // MAME 롬셋 고르기·cores.txt 는 ResolveLaunch 가 처리
        }
        if (!g.launch.empty() && !user) {
            std::string before = g.launch;
            g.launch = PickMameCore(g.launch, g.file);
            if (g.launch != before) g.how += " + MAME 롬셋 목록으로 선택";
        }
        if (g.launch.empty()) continue;
        g.boxart = FindBoxart(dir, f);
        g.screenshot = FindScreenshot(dir, f);
        if (g.screenshot.empty()) g.video = FindVideo(dir, f);
        AddEsdeMedia(dir, f, g);
        std::string col = opt.col.empty() ? Base(dir) : opt.col;
        std::string sortBy = opt.col.empty() ? "~" + col : opt.sort;  // 자동 인식 카테고리는 뒤쪽으로
        if (lib.Add(col, sortBy, g)) added++;
    }
    if (added) {
        char buf[512];
        snprintf(buf, sizeof(buf), "[auto%s] %s: %d\n", opt.col.empty() ? "" : "+list", dir.c_str(), added);
        lib.log += buf;
    }
}

// ---------------------------------------------------------------- 폴더 순회
// 그림·영상만 들어 있는 폴더 (롬 폴더로 보지 않음)
bool IsMediaFolder(const std::string &dir) {
    std::string key = FolderKey(Base(dir));
    return key == "media" || key == "boxart" || key == "snap" || key == "wheel" || key == "images" || key == "videos" ||
           key == "marquees" || key == "manuals" || key == "downloadedmedia" || key == "covers" || key == "screenshots" ||
           key == "box" || key == "boxfront" || key == "cartridge" || key == "logo" || key == "marquee" ||
           key == "screenshot" || key == "titlescreen" || key == "video" || key == "boxarts" || key == "3dboxes" ||
           key == "snaps" || key == "namedboxarts" || key == "esde" || key == "gamelists" || key == "downloadedmedia";
}

void Scan(const std::string &dir, int depth, Library &lib, bool parentHasMeta = false) {
    if (IsMediaFolder(dir)) return;
    bool meta = true;
    if (Exists(dir + "/metadata.pegasus.txt")) ParsePegasus(dir, lib);
    else if (Exists(dir + "/gamelist.xml")) ParseGamelist(dir, lib);
    else if (!parentHasMeta && !EsdeGamelist(dir).empty()) ParseGamelist(dir, lib, EsdeGamelist(dir));
    else {
        meta = false;
        // 메타데이터 폴더의 하위 폴더(NAOMI/ikaruga 같은 게임 데이터 폴더)는 자동 등록하지 않음
        if (!parentHasMeta) ScanAuto(dir, lib);
    }
    if (depth <= 0) return;
    for (const auto &s : ListDir(dir, true)) Scan(dir + "/" + s, depth - 1, lib, meta || parentHasMeta);
}


std::vector<std::string> Tokenize(const std::string &s) {
    std::vector<std::string> out;
    std::string cur;
    bool quote = false, any = false;
    for (char c : s) {
        if (c == '"') { quote = !quote; any = true; continue; }
        if (!quote && (c == ' ' || c == '\t')) {
            if (any) out.push_back(cur);
            cur.clear();
            any = false;
            continue;
        }
        cur += c;
        any = true;
    }
    if (any) out.push_back(cur);
    return out;
}

}  // namespace

void SetEmuPrefs(const std::string &psp, const std::string &n3ds) { SetEmuPrefsImpl(psp, n3ds); }
void LoadEmus(const std::string &p) { LoadEmusImpl(p); }
void SetFolderSys(const std::string &dir, const std::string &v) { if (v.empty() || v == "auto") gFolderSys.erase(dir); else gFolderSys[dir] = v; }
void SetFolderEmu(const std::string &dir, const std::string &v) { if (v.empty() || v == "auto") gFolderEmu.erase(dir); else gFolderEmu[dir] = v; }
const std::map<std::string, std::string> &FolderSysMap() { return gFolderSys; }
const std::map<std::string, std::string> &FolderEmuMap() { return gFolderEmu; }
std::string LastLaunchStage() { return gLastStage; }
// 목록에 안 보이는 폴더 찾기: base 아래 depth 단계까지, 파일은 있는데 게임 목록에 하나도 없는 폴더와 그 이유
std::vector<HiddenFolder> FindHiddenFolders(const std::string &base, int depth, const std::set<std::string> &gameDirs) {
    std::vector<HiddenFolder> out;
    std::function<void(const std::string &, int, bool)> walk = [&](const std::string &dir, int left, bool underList) {
        if (IsMediaFolder(dir)) return;
        bool hasList = Exists(dir + "/metadata.pegasus.txt") || Exists(dir + "/gamelist.xml");
        std::vector<std::string> files;
        for (const auto &f : ListDir(dir, false))
            if (IsRomFile(f, -1) || !Ext(f).empty()) files.push_back(f);
        std::vector<std::string> roms;
        for (const auto &f : files)
            if (Ext(f) != "txt" && Ext(f) != "xml" && Ext(f) != "png" && Ext(f) != "jpg") roms.push_back(f);
        if (!roms.empty() && !gameDirs.count(dir)) {
            HiddenFolder h;
            h.path = dir;
            h.files = (int)roms.size();
            std::map<std::string, int> ec;
            for (const auto &f : roms) ec[Lower(Ext(f))]++;
            for (const auto &kv : ec) if (h.ext.empty() || kv.second > ec[h.ext]) h.ext = kv.first;
            int fo = FolderSysIdx(dir);
            int sys = SystemForGame(dir, dir + "/" + roms[0], "");
            if (fo == -2) h.reason = "숨김 지정";
            else if (underList && fo == -1 && !NearestFolder(gFolderEmu, dir)) h.reason = "목록 파일 하위";
            else if (sys == -2) h.reason = "제외 기종";
            else if (sys < 0) h.reason = "기종 모름";
            else if (FolderTarget(dir, sys).empty()) h.reason = "실행기 없음";
            else h.reason = "확장자 불일치";
            out.push_back(h);
        }
        if (left <= 0) return;
        for (const auto &s : ListDir(dir, true)) walk(dir + "/" + s, left - 1, underList || hasList);
    };
    for (const auto &s : ListDir(base, true)) walk(base + "/" + s, depth - 1, Exists(base + "/metadata.pegasus.txt"));
    return out;
}

std::string AutoSystemOfFolder(const std::string &dir) {
    // 수동 지정을 빼고 폴더 이름(자신 -> 상위)으로만 본 기종 id ("" = 모름, "skip" = 제외 기종)
    std::string d = dir;
    for (int up = 0; up < 2 && !d.empty(); up++) {
        int s = SystemByFolder(Base(d));
        if (s == -2) return "skip";
        if (s >= 0) return SystemId(s);
        size_t sl = d.find_last_of('/');
        d = sl == std::string::npos ? "" : d.substr(0, sl);
    }
    return "";
}
void ScanEmus(bool force) { ScanEmusImpl(force); }
std::string GetGameEmu(const std::string &file) {
    auto it = gGameEmu.find(file);
    return it == gGameEmu.end() ? "" : it->second;
}
void SetGameEmu(const std::string &file, const std::string &value) {
    if (value.empty() || value == "auto") gGameEmu.erase(file);
    else gGameEmu[file] = value;
}
const std::map<std::string, std::string> &GameEmuMap() { return gGameEmu; }
std::string GameSystemId(const Game &g) { return g.sys.empty() ? SystemIdOfFile(g.file) : g.sys; }
std::string GameEmuNro(const std::string &value) { return OverrideNro(value); }
const std::vector<FoundEmu> &FoundEmus() { return FoundEmusImpl(); }
std::vector<EmuSystem> EmuSystems() { return EmuSystemsImpl(); }
std::string GetEmuOverride(const std::string &id) { return GetEmuOverrideImpl(id); }
void SetEmuOverride(const std::string &id, const std::string &v) { SetEmuOverrideImpl(id, v); }
const std::map<std::string, std::string> &EmuOverrides() { return EmuOverridesImpl(); }

// 롬 폴더 이름("PS2 한글"·"Nintendo 3DS" 등)으로 찾은 기종의 테마 그림 이름 (ES-DE 기종 이름). 모르면 ""
// 안드로이드판의 EmuSystemForFolder 그림 찾기와 같은 역할 (빌더 테마가 두 판에서 같은 그림을 쓰게)
std::string ThemeSystemId(const std::string &folder) {
    int sys = SystemByFolder(folder);
    if (sys < 0) return "";
    for (const auto &f : Systems()[sys].folders) {
        if (f.empty() || f.back() == '*') continue;
        if (const char *id = EsdeSystemName(f)) if (*id) return id;
    }
    const std::string &f0 = Systems()[sys].folders.empty() ? std::string() : Systems()[sys].folders[0];
    return f0.empty() || f0.back() == '*' ? "" : f0;
}
bool EmuInstalled(const std::string &which) { return EmuInstalledImpl(which); }

void SetHiddenCores(const std::vector<std::string> &cores) { gHiddenCores = cores; }

// cores.txt 는 1.5 부터 쓰지 않음 (#55): [user] 를 기종별 실행기 지정으로 옮기고 cores.txt.old 로 이름을 바꾼다
static std::string gCoreMigrateNote;
void LoadCoreConfig(const std::string &path) {
    gUserCores.clear();
    gCoreMigrateNote.clear();
    std::ifstream in(path);
    if (!in) return;
    std::string line, moved, skipped;
    bool inUser = false;
    while (std::getline(in, line)) {
        std::string t = Trim(line);
        if (t.size() >= 3 && (unsigned char)t[0] == 0xEF) t = Trim(t.substr(3));
        if (!t.empty() && t[0] == '[') { inUser = Lower(t) == "[user]"; continue; }
        if (!inUser || t.empty() || t[0] == '#' || t[0] == ';') continue;
        size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string k = Trim(t.substr(0, eq)), v = Trim(t.substr(eq + 1));
        int sys = SystemByIdent(k);
        std::string r = ResolveCores(v);  // "\"<nro>\" \"{file.path}\"", 없으면 "", none 이면 "-"
        if (sys < 0 || r.size() < 3 || r[0] != '"') { skipped += (skipped.empty() ? "" : ", ") + k; continue; }
        std::string nro = r.substr(1, r.find('"', 1) - 1), id = SystemId(sys);
        if (GetEmuOverrideImpl(id).empty())
            SetEmuOverrideImpl(id, nro.rfind("/retroarch/cores/", 0) == 0 ? "core:" + NormCoreKey(nro) : "nro:" + nro);
        moved += std::string(moved.empty() ? "" : ", ") + Systems()[sys].name;
    }
    in.close();
    rename(path.c_str(), (path + ".old").c_str());
    if (!moved.empty()) gCoreMigrateNote = "MOVED:" + moved;
    if (!skipped.empty()) gCoreMigrateNote += std::string(gCoreMigrateNote.empty() ? "" : "\n") + "SKIP:" + skipped;
}

std::vector<Collection> LoadLibrary(const std::vector<std::string> &rootDirs, std::string &log) {
    Library lib;
    gDirCache.clear();
    gDirCacheOn = true;
    FindEsde(rootDirs);
    if (!gEsdeDir.empty()) lib.log += "[esde] " + gEsdeDir + " (media " + gEsdeMedia + ")\n";
    for (const auto &r : rootDirs) {
        if (!IsDir(r)) continue;
        // 루트 자체는 목록 파일이 있을 때만 (롬을 루트에 직접 두는 경우는 드묾)
        if (Exists(r + "/metadata.pegasus.txt")) ParsePegasus(r, lib);
        for (const auto &s : ListDir(r, true)) Scan(r + "/" + s, 1, lib);
    }
    // 수동 지정 폴더는 깊이·상위 목록 파일·롬 루트와 상관없이 읽는다 (목록에 안 보이던 폴더, #55)
    std::set<std::string> forced;
    for (const auto *m : {&gFolderSys, &gFolderEmu})
        for (const auto &kv : *m)
            if (kv.second != "skip") forced.insert(kv.first);
    for (const auto &d : forced) {
        if (!IsDir(d)) continue;
        if (Exists(d + "/metadata.pegasus.txt")) ParsePegasus(d, lib);
        else if (Exists(d + "/gamelist.xml")) ParseGamelist(d, lib);
        ScanAuto(d, lib);  // 이미 등록된 파일은 건너뜀 (lib.seen)
    }
    gDirCacheOn = false;
    gDirCache.clear();
    log = lib.log;
    std::vector<Collection> out;
    for (auto &kv : lib.cols) {
        Collection c = kv.second;
        // DrasticDS 는 .7z 를 못 읽음
        c.games.erase(std::remove_if(c.games.begin(), c.games.end(),
                                     [](const Game &g) {
                                         return Ext(g.file) == "7z" && g.launch.find("/DrasticDS.nro") != std::string::npos;
                                     }),
                      c.games.end());
        // 숨길 코어(성능 범위 밖)로 실행되는 게임 빼기
        if (!gHiddenCores.empty()) {
            int before = (int)c.games.size();
            c.games.erase(std::remove_if(c.games.begin(), c.games.end(),
                                         [](const Game &g) {
                                             for (const auto &h : gHiddenCores)
                                                 if (g.launch.find("/" + h + "_libretro") != std::string::npos ||
                                                     g.launch.find("/" + h + ".nro") != std::string::npos)
                                                     return true;
                                             return false;
                                         }),
                          c.games.end());
            if ((int)c.games.size() != before) {
                char buf[256];
                snprintf(buf, sizeof(buf), "[hide] %s: %d\n", c.name.c_str(), before - (int)c.games.size());
                log += buf;
            }
        }
        if (c.games.empty()) continue;
        auto sn = lib.shortNames.find(c.name);
        if (sn != lib.shortNames.end()) c.shortName = sn->second;
        std::sort(c.games.begin(), c.games.end(), [](const Game &a, const Game &b) { return a.sortKey < b.sortKey; });
        out.push_back(c);
    }
    std::sort(out.begin(), out.end(), [](const Collection &a, const Collection &b) { return a.sortBy < b.sortBy; });
    return out;
}

bool BuildLaunch(const Game &g, std::string &nroPath, std::string &argString) {
    std::vector<std::string> tok = Tokenize(g.launch);
    if (tok.empty()) return false;
    argString.clear();
    for (size_t i = 0; i < tok.size(); i++) {
        std::string t = tok[i];
        size_t p;
        while ((p = t.find("{file.path}")) != std::string::npos) t.replace(p, 11, g.file);
        if (i == 0) {
            // 기종별 실행기 지정이 있으면 그것으로 (메타데이터 launch 에 nro 를 직접 적은 게임은 그대로)
            // 실행기 결정: ⓪ 게임별 지정 (#69) ① 폴더 예외 ② 기종 지정 ③ 자동
            size_t sl = g.file.find_last_of('/');
            auto ge = gGameEmu.find(g.file);
            std::string gov = ge == gGameEmu.end() ? "" : OverrideNro(ge->second);  // 지정한 실행기가 없어졌으면 다음 단계
            const std::string *fe = NearestFolder(gFolderEmu, sl == std::string::npos ? "" : g.file.substr(0, sl));
            std::string fov = fe ? OverrideNro(*fe) : "";
            std::string ov = OverrideNro(GetEmuOverrideImpl(g.sys.empty() ? SystemIdOfFile(g.file) : g.sys));
            gLastStage = !gov.empty() ? "게임 지정" : !fov.empty() ? "폴더 예외" : !ov.empty() ? "기종 지정" : "자동";
            t = nroPath = !gov.empty() ? gov : !fov.empty() ? fov : !ov.empty() ? ov : PreferredNro(t);
            if (!CoreExists(t) && !FoundPathFor(t).empty()) t = nroPath = FoundPathFor(t);
        }
        if (!argString.empty()) argString += " ";
        argString += "\"" + t + "\"";
    }
    return Lower(nroPath).size() > 4 && Lower(nroPath).substr(Lower(nroPath).size() - 4) == ".nro";
}

// ---------------------------------------------------------------- 게임 목록 저장 (/JoyLauncher/library.cache)
// 시작할 때마다 전체 롬 폴더를 다시 읽지 않도록 읽은 결과를 저장해 두고 그대로 쓴다.
// 다음이 바뀌면 자동으로 다시 읽는다: 런처 버전, 롬 폴더 구성(2단계), metadata.pegasus.txt·gamelist.xml 의
// 수정 시각·크기, 롬 폴더 항목 수, 스위치 코어 목록, cores.txt [user], 숨길 코어 설정. (그림만 넣고 뺀 경우는 메뉴에서 새로 고침)
namespace {
const char *kCacheMagic = "JOYLIB 3";  // 2: 기종 id 열 추가 (#55) · 3: 서명을 앞부분·폴더 둘로 나눔 (v2.0.0)

// 폴더 하나를 한 번만 훑어 항목 수와 하위 폴더 이름을 얻는다 (stat 없이 d_type, 모르면 stat).
// 전역 상태(폴더 캐시)를 쓰지 않으므로 다른 스레드에서 불러도 된다
bool EntryIsDir(const std::string &dir, const dirent *e) {
#ifndef _WIN32
    if (e->d_type == DT_DIR) return true;
    if (e->d_type == DT_REG) return false;
#endif
    struct stat st;
    return stat((dir + "/" + e->d_name).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

void SigDir(const std::string &dir, int depth, std::string &sig, const std::atomic<bool> *cancel) {
    if ((cancel && *cancel) || IsMediaFolder(dir)) return;
    sig += "D" + dir + "\n";
    for (const char *f : {"/metadata.pegasus.txt", "/gamelist.xml"}) {
        struct stat st;
        if (stat((dir + f).c_str(), &st) == 0)
            sig += std::string(f) + " " + std::to_string((long long)st.st_mtime) + " " + std::to_string((long long)st.st_size) + "\n";
    }
    // 폴더 안 항목 수: 롬 파일만 넣고 빼도 다시 읽게 (BACKLOG #51)
    std::vector<std::string> subs;
    if (DIR *d = opendir(dir.c_str())) {
        long n = 0;
        while (dirent *e = readdir(d)) {
            if (cancel && *cancel) break;
            n++;
            if (depth > 0 && e->d_name[0] != '.' && EntryIsDir(dir, e)) subs.push_back(e->d_name);
        }
        closedir(d);
        sig += "n" + std::to_string(n) + "\n";
    }
    std::sort(subs.begin(), subs.end());
    for (const auto &s : subs) SigDir(dir + "/" + s, depth - 1, sig, cancel);
}

std::string SigHash(const std::string &sig) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char ch : sig) h = (h ^ ch) * 1099511628211ULL;
    char buf[32];
    snprintf(buf, sizeof(buf), "%016llx", (unsigned long long)h);
    return buf;
}

std::string Esc(const std::string &s) {
    std::string o;
    for (char ch : s) {
        if (ch == '\\') o += "\\\\";
        else if (ch == '\t') o += "\\t";
        else if (ch == '\n') o += "\\n";
        else if (ch == '\r') continue;
        else o += ch;
    }
    return o;
}

std::string Unesc(const std::string &s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[++i];
            o += n == 't' ? '\t' : n == 'n' ? '\n' : n;
        } else {
            o += s[i];
        }
    }
    return o;
}

std::vector<std::string> SplitTab(const std::string &line) {
    std::vector<std::string> v;
    size_t a = 0;
    while (true) {
        size_t b = line.find('\t', a);
        v.push_back(Unesc(line.substr(a, b == std::string::npos ? std::string::npos : b - a)));
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return v;
}
}  // namespace

void SetEsdeHint(const std::string &path) { gEsdeHint = path; }

// [user] 에 적었지만 스위치에 코어가 하나도 없는 항목 ("키=값, ..."), 없으면 ""
std::string UserCoreProblems() { return gCoreMigrateNote; }

// 앞부분: 런처 버전·코어·에뮬·설정·ES-DE 목록 (빨리 끝남, 전역을 읽으므로 주 스레드에서만)
std::string LibrarySignatureBase(const std::vector<std::string> &rootDirs) {
    std::string sig = std::string(kCacheMagic) + " " + __DATE__ + " " + __TIME__ + "\n";
    for (const auto &h : gHiddenCores) sig += "H" + h + "\n";
    for (const auto &kv : gUserCores) sig += "U" + kv.first + "=" + kv.second + "\n";
    std::string coreDir = "/retroarch/cores";
#ifndef __SWITCH__
    if (const char *sd = getenv("JOY_SDROOT")) coreDir = std::string(sd) + coreDir;
#endif
    if (DIR *d = opendir(coreDir.c_str())) {
        std::vector<std::string> names;
        while (dirent *e = readdir(d))
            if (e->d_name[0] != '.' && !EntryIsDir(coreDir, e)) names.push_back(e->d_name);
        closedir(d);
        std::sort(names.begin(), names.end());
        for (const auto &n : names) sig += "C" + n + "\n";
    }
    sig += CoreExists(kPpsspp) ? "PPSSPP\n" : "";
    sig += CoreExists(kDrastic) ? "DRASTIC\n" : "";
    sig += CoreExists(kDrastic2) ? "DRASTIC2\n" : "";
    sig += CoreExists(kNetherSX2) || CoreExists(kNetherSX2b) ? "NETHERSX2\n" : "";
    sig += CoreExists(kArmsx2) || CoreExists(kArmsx2b) || CoreExists(kArmsx2c) ? "ARMSX2NX\n" : "";
    sig += CoreExists(kDekopon) || CoreExists(kDekopon2) ? "DEKOPON\n" : "";
    sig += CoreExists(kMupenNx) || CoreExists(kMupenNx2) ? "MUPENNX\n" : "";
    sig += CoreExists(kPpssppNx) ? "PPSSPPNX\n" : "";
    sig += CoreExists(kRaikopon) || CoreExists(kRaikopon2) ? "RAIKOPON\n" : "";
    for (const auto &e : gFoundEmus) sig += "EMU " + e.path + "\n";
    for (const auto &kv : gFolderSys) sig += "FSYS " + kv.first + "=" + kv.second + "\n";  // 폴더 기종 지정이 바뀌면 다시 읽음  // 다른 폴더의 개별 에뮬
    // ES-DE 폴더와 그 목록들
    FindEsde(rootDirs);
    if (!gEsdeDir.empty()) {
        sig += "E" + gEsdeDir + "\nM" + gEsdeMedia + "\n";
        for (const auto &d : ListDir(gEsdeDir + "/gamelists", true)) {
            struct stat st;
            std::string f = gEsdeDir + "/gamelists/" + d + "/gamelist.xml";
            if (stat(f.c_str(), &st) == 0)
                sig += "G" + d + " " + std::to_string((long long)st.st_mtime) + " " + std::to_string((long long)st.st_size) + "\n";
        }
    }
    return SigHash(sig);
}

// 폴더 부분: 롬 폴더 구성·목록 파일·항목 수 (수 초 걸릴 수 있음, 아무 스레드에서나). cancel 이 켜지면 "" 를 돌려줌
std::string LibraryFolderSignature(const std::vector<std::string> &rootDirs, const std::atomic<bool> *cancel) {
    std::string sig;
    for (const auto &r : rootDirs) {
        struct stat st;
        if (stat(r.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        sig += "R" + r + "\n";
        SigDir(r, 2, sig, cancel);
    }
    return cancel && *cancel ? "" : SigHash(sig);
}

std::string LibrarySignature(const std::vector<std::string> &rootDirs) {
    return LibrarySignatureBase(rootDirs) + "\t" + LibraryFolderSignature(rootDirs);
}

bool ReadCacheSignature(const std::string &path, std::string &base, std::string &folder) {
    std::ifstream in(path, std::ios::binary);
    std::string line, magic = std::string(kCacheMagic) + "\t";
    if (!std::getline(in, line) || line.rfind(magic, 0) != 0) return false;
    size_t t = line.find('\t', magic.size());
    if (t == std::string::npos) return false;
    base = line.substr(magic.size(), t - magic.size());
    folder = line.substr(t + 1);
    return true;
}

bool SaveLibraryCache(const std::string &path, const std::string &sig, const std::vector<Collection> &cols) {
    std::ostringstream o;
    {
        o << kCacheMagic << "\t" << sig << "\n";
        for (const auto &c : cols) {
            o << "C\t" << Esc(c.name) << "\t" << Esc(c.sortBy) << "\t" << Esc(c.shortName);
            for (const auto &f : c.folders) o << "\t" << Esc(f);
            o << "\n";
            for (const auto &g : c.games)
                o << "G\t" << Esc(g.title) << "\t" << Esc(g.file) << "\t" << Esc(g.launch) << "\t" << Esc(g.developer)
                  << "\t" << Esc(g.genre) << "\t" << Esc(g.release) << "\t" << Esc(g.players) << "\t"
                  << Esc(g.description) << "\t" << Esc(g.boxart) << "\t" << Esc(g.screenshot) << "\t" << Esc(g.video)
                  << "\t" << Esc(g.sortKey) << "\t" << Esc(g.metaCore) << "\t" << Esc(g.how) << "\t" << Esc(g.sys) << "\n";
        }
        o << "END\n";
    }
    return SafeWrite(path, o.str());
}

bool LoadLibraryCache(const std::string &path, const std::string &sig, std::vector<Collection> &cols, bool trust) {
    std::ifstream in(path, std::ios::binary);
    std::string line;
    if (!std::getline(in, line)) return false;
    if (trust ? line.rfind(std::string(kCacheMagic) + "\t", 0) != 0 : line != std::string(kCacheMagic) + "\t" + sig) return false;
    std::vector<Collection> out;
    bool end = false;
    while (std::getline(in, line)) {
        if (line == "END") { end = true; break; }
        std::vector<std::string> v = SplitTab(line);
        if (v[0] == "C" && v.size() >= 4) {
            Collection c;
            c.name = v[1];
            c.sortBy = v[2];
            c.shortName = v[3];
            c.folders.assign(v.begin() + 4, v.end());
            out.push_back(c);
        } else if (v[0] == "G" && v.size() >= 15 && !out.empty()) {
            Game g;
            g.title = v[1]; g.file = v[2]; g.launch = v[3]; g.developer = v[4]; g.genre = v[5]; g.release = v[6];
            g.players = v[7]; g.description = v[8]; g.boxart = v[9]; g.screenshot = v[10]; g.video = v[11];
            g.sortKey = v[12]; g.metaCore = v[13]; g.how = v[14];
            if (v.size() >= 16) g.sys = v[15];
            out.back().games.push_back(g);
        } else {
            return false;
        }
    }
    if (!end || out.empty()) return false;  // 중간에 끊긴 파일
    cols = std::move(out);
    return true;
}
