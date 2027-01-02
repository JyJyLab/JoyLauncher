// 세이브 백업·복원 (v2.0.0): RetroArch 와 개별 에뮬의 세이브(·상태 저장)를 저장소의 /JoyLauncher/backup/<날짜_시각>/ 에 복사해 두고 되돌린다.
#pragma once
#include <functional>
#include <string>
#include <vector>

struct SaveSource {
    std::string id;      // 백업 폴더 안의 폴더 이름 (영문·숫자·_ 만, 서로 다름)
    std::string label;   // 화면 이름 ("RetroArch 세이브" 등)
    std::string path;    // 실제 폴더 (끝에 / 없음)
    bool state = false;  // 상태 저장(스테이트) 폴더인지
};
struct BackupInfo {
    std::string dir;     // 백업 폴더 전체 경로
    std::string name;    // 폴더 이름 (2026-12-24_153012)
    int files = 0;
    long long bytes = 0;
    bool states = false; // 상태 저장까지 들어 있는지
    bool autoMade = false;  // 복원 직전에 런처가 만든 것
};
struct BackupResult { bool ok = false, canceled = false; int files = 0, failed = 0; long long bytes = 0; std::string error, dir; };
// files = 처리한 수, failed = 읽지 못해 빠진 파일·폴더 수(백업은 나머지로 완료 = ok). error: "empty" 대상 없음 · "space" 공간 부족 · "copy" 쓰기 실패 · "broken" 백업 손상
// done/total = 바이트. false 를 돌려주면 중지
using BackupProgress = std::function<bool(long long done, long long total, const std::string &file)>;

// retroarch.cfg 의 값 (따옴표 뺀 것, 없으면 "")
std::string CfgValue(const std::string &cfgPath, const std::string &key);
std::vector<std::string> RetroArchConfigs(const std::string &volume);
// volumes = 저장소들 (내장 먼저, SD 카드). 이름이 알려진 에뮬레이터 세이브 폴더 중 실제로 있고 파일이 든 것만,
// 같은 경로·다른 항목의 하위 폴더는 한 번만
std::vector<SaveSource> FindSaveSources(const std::vector<std::string> &volumes, bool states);
// sources 를 root/<stamp>/ 에 복사. 덜 끝난 폴더는 <stamp>.part 이름이며 다 끝난 뒤 이름을 바꾼다. 취소·실패하면 .part 를 지움
BackupResult CreateBackup(const std::string &root, const std::string &stamp, const std::vector<SaveSource> &sources, bool autoMade,
                          const BackupProgress &progress);
std::vector<BackupInfo> ListBackups(const std::string &root);  // 최신이 앞. manifest.txt 가 온전한 것만
// 백업의 파일을 원래 폴더로 복사한다 (있는 파일은 바꿔 쓰고, 백업에 없는 파일은 그대로 둠)
BackupResult RestoreBackup(const BackupInfo &b, const BackupProgress &progress);
bool DeleteBackup(const std::string &root, const BackupInfo &b);
// 수동·자동 백업을 각각 최신 keep 개만 남기고 지운다. 지운 수를 돌려줌
int PruneBackups(const std::string &root, int keep, const std::vector<std::string> &keepDirs = {});
// 덜 끝난 <이름>.part 폴더 정리 (시작할 때)
void CleanBackups(const std::string &root);
