// 기록 파일 안전 저장
#include "safefile.h"

#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <unistd.h>
#endif
#include <vector>

namespace {

constexpr size_t kBufSize = 256 * 1024;

bool PathExists(const std::string &path) {
    struct stat st {};
    return stat(path.c_str(), &st) == 0;
}

bool EndsWith(const std::string &s, const char *suf, size_t sufLen) {
    return s.size() >= sufLen && s.compare(s.size() - sufLen, sufLen, suf) == 0;
}

// .txt / .cache / .ini 확장자를 가진 비어있지 않은 파일명인지 확인
bool IsKnownBaseName(const std::string &name) {
    return (name.size() > 4 && EndsWith(name, ".txt", 4)) ||
           (name.size() > 6 && EndsWith(name, ".cache", 6)) ||
           (name.size() > 4 && EndsWith(name, ".ini", 4));
}

std::string JoinPath(const std::string &dir, const std::string &name) {
    if (dir.empty()) return name;
    if (dir.back() == '/') return dir + name;
    return dir + "/" + name;
}

} // namespace

bool ReadWhole(const std::string &path, std::string &out) {
    out.clear();
    if (path.empty()) return false;

    struct stat st {};
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;

    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) return false;

    if (st.st_size > 0) out.reserve(static_cast<size_t>(st.st_size));
    std::vector<char> buf(kBufSize);
    bool err = false;

    for (;;) {
        size_t n = std::fread(buf.data(), 1, buf.size(), f);
        if (n > 0) out.append(buf.data(), n);
        if (n < buf.size()) {
            if (std::ferror(f)) err = true;
            break;
        }
    }

    if (std::fclose(f) != 0) err = true;
    if (err) {
        out.clear();
        return false;
    }
    return true;
}

bool SafeWrite(const std::string &path, const std::string &data) {
    if (path.empty()) return false;

    const std::string tmpPath = path + ".tmp";
    const std::string newPath = path + ".new";

    // 이전 중단으로 남은 .new 처리
    if (PathExists(newPath)) {
        if (!PathExists(path)) {
            if (std::rename(newPath.c_str(), path.c_str()) != 0) return false;
        } else {
            if (std::remove(newPath.c_str()) != 0) return false;
        }
    }

    // 기존 파일 내용이 이미 같으면 쓰지 않음
    struct stat curSt {};
    if (stat(path.c_str(), &curSt) == 0 && S_ISREG(curSt.st_mode) &&
        curSt.st_size >= 0 && static_cast<size_t>(curSt.st_size) == data.size()) {
        std::string cur;
        if (ReadWhole(path, cur) && cur == data) return true;
    }

    // 이전 .tmp 잔여물 정리
    std::remove(tmpPath.c_str());

    FILE *f = std::fopen(tmpPath.c_str(), "wb");
    if (!f) return false;

    bool ok = true;
    if (!data.empty()) {
        if (std::fwrite(data.data(), 1, data.size(), f) != data.size()) ok = false;
    }
    if (ok && std::fflush(f) != 0) ok = false;
#ifndef _WIN32
    if (ok && fsync(fileno(f)) != 0) ok = false;  // SD 카드에 실제로 쓰인 뒤에 이름을 바꿈
#endif
    if (std::fclose(f) != 0) ok = false;

    if (!ok) {
        std::remove(tmpPath.c_str());
        return false;
    }

    // 기록 크기 검증
    struct stat tmpSt {};
    if (stat(tmpPath.c_str(), &tmpSt) != 0 || !S_ISREG(tmpSt.st_mode) ||
        tmpSt.st_size < 0 || static_cast<size_t>(tmpSt.st_size) != data.size()) {
        std::remove(tmpPath.c_str());
        return false;
    }

    // .tmp -> .new
    if (std::rename(tmpPath.c_str(), newPath.c_str()) != 0) {
        std::remove(tmpPath.c_str());
        return false;
    }

    // 원본 삭제 (스위치 FAT rename 은 대상 존재 시 실패)
    if (PathExists(path)) {
        if (std::remove(path.c_str()) != 0) {
            std::remove(newPath.c_str());
            return false;
        }
    }

    // .new -> 원본 (실패 시 복구용 .new 유지)
    if (std::rename(newPath.c_str(), path.c_str()) != 0) {
        return false;
    }
    return true;
}

int SafeRecover(const std::string &dir) {
    if (dir.empty()) return 0;

    DIR *d = opendir(dir.c_str());
    if (!d) return 0;

    std::vector<std::string> entries;
    while (struct dirent *ent = readdir(d)) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        entries.push_back(std::move(name));
    }
    closedir(d);

    int recovered = 0;
    for (const std::string &name : entries) {
        const std::string full = JoinPath(dir, name);
        struct stat st {};
        if (stat(full.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;

        if (name.size() > 4 && EndsWith(name, ".tmp", 4)) {
            std::string base = name.substr(0, name.size() - 4);
            if (IsKnownBaseName(base)) {
                std::remove(full.c_str());
            }
        } else if (name.size() > 4 && EndsWith(name, ".new", 4)) {
            std::string base = name.substr(0, name.size() - 4);
            if (IsKnownBaseName(base)) {
                std::string orig = JoinPath(dir, base);
                if (PathExists(orig) && st.st_size == 0) {  // 빈 새 파일로 멀쩡한 원본을 바꾸지 않음
                    std::remove(full.c_str());
                    continue;
                }
                if (PathExists(orig)) {
                    if (std::remove(orig.c_str()) != 0) continue;
                }
                if (std::rename(full.c_str(), orig.c_str()) == 0) {
                    ++recovered;
                }
            }
        }
    }
    return recovered;
}
