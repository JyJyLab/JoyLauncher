// 페가수스 metadata.pegasus.txt 파서 (Joy Launcher 용 최소 구현)
#pragma once
#include <atomic>
#include <map>
#include <set>
#include <string>
#include <vector>

struct Game {
    std::string title;
    std::string file;        // 절대 경로 (SD 기준)
    std::string launch;      // 실행 템플릿 (컬렉션 기본값 또는 게임별 값)
    std::string developer;
    std::string genre;
    std::string release;
    std::string players;
    std::string description;
    std::string boxart;      // 박스 이미지 절대 경로 (없으면 빈 값)
    std::string screenshot;  // 게임 화면 사진(스크린샷·타이틀) 절대 경로 (없으면 빈 값)
    std::string video;       // 화면 사진이 없을 때 장면을 뽑을 미리보기 영상 (없으면 빈 값)
    std::string sortKey;
    std::string metaCore;    // 메타데이터에 적힌 원래 코어(앱) 이름 (실행 기록용)
    std::string how;         // 실행 코어를 정한 방법 (실행 기록용)
    std::string sys;         // 기종 id (기종별 실행기 지정용, 모르면 빈 값)
};

struct Collection {
    std::string name;
    std::string sortBy;      // sort-by 값 (없으면 이름)
    std::string shortName;   // shortname 값 (테마 배경·로고 이름에 사용, 없으면 빈 값)
    bool virt = false;       // 런처가 만든 카테고리 (즐겨찾기). 목록 캐시에 저장하지 않음
    bool custom = false;     // 나만의 카테고리 (/JoyLauncher/categories.txt)
    std::vector<std::string> folders;  // 게임이 들어 있는 롬 폴더 이름들 (/roms/<이름>)
    std::vector<Game> games;
};

// rootDirs 각각의 아래 metadata.pegasus.txt 를 (2단계 깊이까지) 읽어 컬렉션 목록을 만든다.
// 같은 collection 이름은 하나로 합친다. 파일이 실제로 없는 게임은 제외한다.
// 이 코어로 실행되는 게임은 목록에서 뺀다 (코어 이름, 예: "flycast"). 기본: 없음 (1.8, #54)
// /JoyLauncher/cores.txt 읽기·정리 ([auto] 다시 쓰기, [user] 보존). LoadLibrary 전에 호출
void LoadCoreConfig(const std::string &path);
// cores.txt [user] 중 스위치에 코어가 하나도 없는 항목 ("키=값, ..."), 없으면 ""
std::string UserCoreProblems();
void SetHiddenCores(const std::vector<std::string> &cores);
std::vector<Collection> LoadLibrary(const std::vector<std::string> &rootDirs, std::string &log);
// ES-DE 폴더(gamelists·downloaded_media) 위치 지정 (roots.txt 의 esde=<경로>). 없으면 롬 폴더 옆 /ES-DE 등을 자동으로 찾음
void SetEsdeHint(const std::string &path);

// 게임 목록 저장/불러오기. 서명(sig)이 같을 때만 저장된 목록을 쓴다.
// 서명 = 앞부분(버전·코어·에뮬·설정, 빠름) + TAB + 폴더 부분(롬 폴더 구성, 느림 — 다른 스레드에서 불러도 됨)
std::string LibrarySignatureBase(const std::vector<std::string> &rootDirs);
std::string LibraryFolderSignature(const std::vector<std::string> &rootDirs, const std::atomic<bool> *cancel = nullptr);
std::string LibrarySignature(const std::vector<std::string> &rootDirs);
bool ReadCacheSignature(const std::string &path, std::string &base, std::string &folder);  // 저장된 목록의 서명
bool SaveLibraryCache(const std::string &path, const std::string &sig, const std::vector<Collection> &cols);
// trust = true: 변경 확인(sig) 없이 저장된 목록을 그대로 씀 (게임을 하고 돌아온 직후)
bool LoadLibraryCache(const std::string &path, const std::string &sig, std::vector<Collection> &cols, bool trust = false);

// launch 템플릿을 실행 파일 경로와 인자 문자열로 나눈다. {file.path} 를 치환한다.
// 에뮬레이터 고르기: psp = auto/ppsspp/ppsspp-nx, n3ds = auto/dekopon/raikopon
void SetEmuPrefs(const std::string &psp, const std::string &n3ds);
bool EmuInstalled(const std::string &which);
// 개별 에뮬 인식·기종별 실행기 지정 (#55)
struct FoundEmu { std::string id, label, sys, path; };  // sys = 기종 id
struct EmuSystem { std::string id, name, autoLabel; std::vector<std::string> cores; };  // autoLabel = 자동일 때 쓰는 것  // cores = 설치된 RetroArch 코어
void LoadEmus(const std::string &cachePath);  // 저장된 탐색 결과 (없거나 경로가 사라졌으면 다시 탐색)
void ScanEmus(bool force);                    // /switch 2단계 다시 탐색 (새로 고침)
const std::vector<FoundEmu> &FoundEmus();
std::vector<EmuSystem> EmuSystems();
std::string GetEmuOverride(const std::string &sysId);              // "" = 자동
void SetEmuOverride(const std::string &sysId, const std::string &value);  // core:<이름> / nro:<경로> / auto
const std::map<std::string, std::string> &EmuOverrides();
// 롬 폴더 설정 (#55 3단): 폴더 -> 기종 (수동, "skip" = 숨김) / 폴더 -> 실행기 예외 (가장 우선)
void SetFolderSys(const std::string &dir, const std::string &value);  // "" 또는 auto = 자동
void SetFolderEmu(const std::string &dir, const std::string &value);  // core:/nro:, "" = 없음
const std::map<std::string, std::string> &FolderSysMap();
const std::map<std::string, std::string> &FolderEmuMap();
std::string AutoSystemOfFolder(const std::string &dir);
// 게임별 실행기 지정 (#69): 롬 파일 경로 -> core:<이름> / nro:<경로>. 폴더 예외·기종 지정보다 먼저 적용
std::string GetGameEmu(const std::string &file);
void SetGameEmu(const std::string &file, const std::string &value);  // "" 또는 auto = 지정 없음
const std::map<std::string, std::string> &GameEmuMap();
std::string GameSystemId(const Game &g);           // 게임의 기종 id (모르면 "")
std::string GameEmuNro(const std::string &value);  // 지정값 -> 실행할 nro (없어졌으면 "")
// 목록에 안 보이는 폴더 (#55): reason = 기종 모름 / 제외 기종 / 실행기 없음 / 확장자 불일치 / 목록 파일 하위 / 숨김 지정
struct HiddenFolder { std::string path, reason, ext; int files = 0; };
std::vector<HiddenFolder> FindHiddenFolders(const std::string &base, int depth, const std::set<std::string> &gameDirs);
std::string LastLaunchStage();  // 마지막 BuildLaunch 의 실행기 결정 단계 (폴더 예외 / 기종 지정 / 자동)
bool BuildLaunch(const Game &g, std::string &nroPath, std::string &argString);
// 롬 폴더 이름으로 찾은 기종의 테마 그림 이름 (모르면 "")
std::string ThemeSystemId(const std::string &folder);
