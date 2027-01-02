// 게임 목록 (페가수스 metadata.pegasus.txt · ES-DE gamelist.xml · 롬 폴더 자동 인식)
#pragma once
#include <atomic>
#include <map>
#include <string>
#include <vector>

struct Game {
    std::string title;
    std::string file;        // 절대 경로 (앱 즐겨찾기 항목은 "app://패키지/액티비티")
    std::string launch;      // 실행 방법: 페가수스 launch 원문, "@sys:<기종>", "@app" (emulators.h)
    std::string developer;
    std::string genre;
    std::string release;
    std::string players;
    std::string description;
    std::string boxart;      // 박스 이미지 절대 경로 (없으면 빈 값)
    std::string screenshot;  // 게임 화면 사진(스크린샷·타이틀) 절대 경로 (없으면 빈 값)
    std::string video;       // 미리보기 영상 (게임 화면에서 재생. 없으면 빈 값)
    std::string sortKey;
    std::string metaCore;    // 메타데이터에 적힌 코어(앱) 이름 (실행 기록용)
    std::string how;         // 실행 방법을 정한 근거 (실행 기록용)
};

struct Collection {
    std::string name;
    std::string sortBy;      // sort-by 값 (없으면 이름)
    std::string shortName;   // shortname 값 (테마 배경·로고 이름에 사용, 없으면 빈 값)
    bool virt = false;       // 런처가 만든 카테고리 (즐겨찾기·앱 즐겨찾기). 목록 캐시에 저장하지 않음
    bool custom = false;     // 나만의 카테고리 (/JoyLauncher/categories.txt)
    std::vector<std::string> folders;  // 게임이 들어 있는 롬 폴더 이름들
    std::vector<Game> games;
};

// rootDirs 각각의 아래 metadata.pegasus.txt 를 (2단계 깊이까지) 읽어 컬렉션 목록을 만든다.
// 같은 collection 이름은 하나로 합친다. 파일이 실제로 없는 게임은 제외한다.
// 에뮬레이터 표(EmuLoad)를 먼저 읽어 두어야 한다.
std::vector<Collection> LoadLibrary(const std::vector<std::string> &rootDirs, std::string &log);
// ES-DE 폴더(gamelists·downloaded_media) 위치 지정 (roots.txt 의 esde=<경로>). 없으면 롬 폴더 옆 /ES-DE 등을 자동으로 찾음
void SetEsdeHint(const std::string &path);
// 그 밖에 찾아볼 ES-DE 폴더 후보 (저장소 루트의 /ES-DE 등)
void SetEsdeCandidates(const std::vector<std::string> &dirs);
// 찾은 ES-DE 폴더 ("" = 없음)
std::string EsdeLocate(const std::vector<std::string> &rootDirs);

// 게임 목록 저장/불러오기. 서명(sig)이 같을 때만 저장된 목록을 쓴다.
// 서명 = 앞부분(버전·코어·에뮬·설정, 빠름) + TAB + 폴더 부분(롬 폴더 구성, 느림 — 다른 스레드에서 불러도 됨)
std::string LibrarySignatureBase(const std::vector<std::string> &rootDirs);
std::string LibraryFolderSignature(const std::vector<std::string> &rootDirs, const std::atomic<bool> *cancel = nullptr);
std::string LibrarySignature(const std::vector<std::string> &rootDirs);
bool ReadCacheSignature(const std::string &path, std::string &base, std::string &folder);  // 저장된 목록의 서명
bool SaveLibraryCache(const std::string &path, const std::string &sig, const std::vector<Collection> &cols);
bool LoadLibraryCache(const std::string &path, const std::string &sig, std::vector<Collection> &cols, bool ignoreSig = false);  // ignoreSig: 서명 무시 (롬 삭제 때 목록 정리용)
