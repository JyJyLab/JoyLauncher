// 세이브 백업·복원
#include "savebackup.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <dirent.h>
#include <map>
#include <set>
#include <sys/stat.h>

#ifndef _WIN32
#include <sys/statvfs.h>
#include <unistd.h>
#else
#include <direct.h>
#endif

namespace {

constexpr int kMaxDepth = 12;
constexpr int kMaxRemoveDepth = 24;  // 백업 폴더는 <이름>/<id>/ 만큼 더 깊다
constexpr size_t kCopyBufSize = 256 * 1024;
constexpr long long kSpaceMargin = 32LL * 1024 * 1024;
constexpr long long kProgressStep = 1024LL * 1024;

int MkDirOne(const char *p) {
#ifdef _WIN32
    return _mkdir(p);
#else
    return mkdir(p, 0777);
#endif
}

int RmDirOne(const char *p) {
#ifdef _WIN32
    return _rmdir(p);
#else
    return rmdir(p);
#endif
}

std::string TrimSpace(const std::string &s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string ToLowerAscii(const std::string &s) {
    std::string out = s;
    for (char &c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    return out;
}

std::string TrimTrailingSlash(std::string p) {
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    return p;
}

std::string NormalizeSlashes(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    bool prevSlash = false;
    for (char c : s) {
        if (c == '/') {
            if (!prevSlash) out.push_back('/');
            prevSlash = true;
        } else {
            out.push_back(c);
            prevSlash = false;
        }
    }
    return TrimTrailingSlash(std::move(out));
}

std::string JoinPath(const std::string &a, const std::string &b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    if (a.back() == '/') return a + b;
    return a + "/" + b;
}

std::string ParentDir(const std::string &p) {
    size_t pos = p.find_last_of('/');
    if (pos == std::string::npos) return "";
    if (pos == 0) return "/";
    return p.substr(0, pos);
}

bool EndsWith(const std::string &s, const char *suf, size_t len) {
    return s.size() >= len && s.compare(s.size() - len, len, suf) == 0;
}

bool HasBadChars(const std::string &s) {
    for (char c : s) {
        if (c == '\t' || c == '\n' || c == '\r') return true;
    }
    return false;
}

bool HasDotDot(const std::string &p) {
    size_t i = 0;
    const size_t n = p.size();
    while (i < n) {
        size_t j = i;
        while (j < n && p[j] != '/' && p[j] != '\\') ++j;
        if (j - i == 2 && p[i] == '.' && p[i + 1] == '.') return true;
        i = (j < n) ? j + 1 : n;
    }
    return false;
}

bool IsValidId(const std::string &id) {
    if (id.empty() || id == "." || id == ".." || HasBadChars(id)) return false;
    for (char c : id) {
        if (c == '/' || c == '\\') return false;
    }
    return true;
}

bool IsValidRelPath(const std::string &rel) {
    if (rel.empty() || HasBadChars(rel) || HasDotDot(rel)) return false;
    if (rel[0] == '/' || rel[0] == '\\') return false;
    if (rel.size() >= 2 && rel[1] == ':') return false;
    return true;
}

bool IsValidDestPath(const std::string &p) {
    if (p.empty() || p == "/" || HasBadChars(p) || HasDotDot(p)) return false;
#ifdef __SWITCH__
    if (p[0] != '/') return false;
#endif
    return true;
}

bool PathExists(const std::string &p) {
    struct stat st {};
    return stat(p.c_str(), &st) == 0;
}

bool IsDir(const std::string &p) {
    struct stat st {};
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool IsRegFile(const std::string &p, long long *sizeOut = nullptr) {
    struct stat st {};
    if (stat(p.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    if (sizeOut) *sizeOut = static_cast<long long>(st.st_size);
    return true;
}

bool MkDirs(const std::string &dir) {
    std::string p = TrimTrailingSlash(dir);
    if (p.empty()) return false;
    if (IsDir(p)) return true;

    for (size_t i = 1; i <= p.size(); ++i) {
        if (i == p.size() || p[i] == '/') {
            std::string sub = p.substr(0, i);
            if (sub.empty()) continue;
            if (sub.size() == 2 && sub[1] == ':') continue;
            if (!IsDir(sub)) {
                if (MkDirOne(sub.c_str()) != 0 && !IsDir(sub)) return false;
            }
        }
    }
    return IsDir(p);
}

bool RemoveTree(const std::string &dir, int depth = 0) {
    if (depth >= kMaxRemoveDepth) return false;
    DIR *d = opendir(dir.c_str());
    if (!d) return false;

    std::vector<std::string> names;
    while (struct dirent *ent = readdir(d)) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        names.push_back(std::move(name));
    }
    closedir(d);

    bool ok = true;
    for (const std::string &name : names) {
        const std::string full = JoinPath(dir, name);
        struct stat st {};
        if (stat(full.c_str(), &st) != 0) {
            ok = false;
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            if (!RemoveTree(full, depth + 1)) ok = false;
        } else {
            if (std::remove(full.c_str()) != 0) ok = false;
        }
    }
    if (RmDirOne(dir.c_str()) != 0) ok = false;
    return ok;
}

bool DirHasAnyFile(const std::string &dir, int depth = 0) {
    if (depth >= kMaxDepth) return false;
    DIR *d = opendir(dir.c_str());
    if (!d) return false;

    std::vector<std::string> subDirs;
    bool found = false;
    while (struct dirent *ent = readdir(d)) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        const std::string full = JoinPath(dir, name);
        struct stat st {};
        if (stat(full.c_str(), &st) != 0) continue;
        if (S_ISREG(st.st_mode)) {
            found = true;
            break;
        }
        if (S_ISDIR(st.st_mode) && depth + 1 < kMaxDepth) {
            subDirs.push_back(full);
        }
    }
    closedir(d);
    if (found) return true;

    for (const std::string &sub : subDirs) {
        if (DirHasAnyFile(sub, depth + 1)) return true;
    }
    return false;
}

bool FreeSpace(const std::string &path, long long &avail) {
#ifndef _WIN32
    std::string probe = TrimTrailingSlash(path);
    while (!probe.empty() && !PathExists(probe)) {
        std::string par = ParentDir(probe);
        if (par == probe) break;
        probe = par;
    }
    if (probe.empty()) probe = ".";

    struct statvfs st {};
    if (statvfs(probe.c_str(), &st) != 0) return false;
    const unsigned long long unit = st.f_frsize ? static_cast<unsigned long long>(st.f_frsize)
                                                : static_cast<unsigned long long>(st.f_bsize);
    const unsigned long long blocks = static_cast<unsigned long long>(st.f_bavail);
    if (unit == 0) return false;
    if (blocks > static_cast<unsigned long long>(LLONG_MAX) / unit) {
        avail = LLONG_MAX;
    } else {
        avail = static_cast<long long>(blocks * unit);
    }
    return true;
#else
    (void)path;
    (void)avail;
    return false;
#endif
}

bool ParseNonNegInt64(const std::string &s, long long &out) {
    if (s.empty()) return false;
    long long v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        const int d = c - '0';
        if (v > (LLONG_MAX - d) / 10) return false;
        v = v * 10 + d;
    }
    out = v;
    return true;
}

// 줄 단위 읽기 (스택 큰 배열 금지)
bool ReadLine(FILE *f, std::string &line, bool &ioErr) {
    line.clear();
    int ch = std::fgetc(f);
    if (ch == EOF) {
        if (std::ferror(f)) ioErr = true;
        return false;
    }
    while (ch != EOF && ch != '\n') {
        line.push_back(static_cast<char>(ch));
        ch = std::fgetc(f);
    }
    if (ch == EOF && std::ferror(f)) {
        ioErr = true;
        return false;
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

std::string SanitizeIdPart(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        out.push_back(alnum ? c : '_');
    }
    return out;
}

bool IsSubPath(const std::string &childLow, const std::string &parentLow) {
    if (childLow.size() <= parentLow.size()) return false;
    if (childLow.compare(0, parentLow.size(), parentLow) != 0) return false;
    return parentLow == "/" || childLow[parentLow.size()] == '/';
}

bool IsTooBroadPath(const std::string &path, const std::string &sdNorm) {
    const std::string pLow = ToLowerAscii(TrimTrailingSlash(path));
    if (pLow.empty() || pLow == "/" || pLow == "/retroarch") return true;
    if (!sdNorm.empty()) {
        const std::string sdLow = ToLowerAscii(sdNorm);
        if (pLow == sdLow || pLow == sdLow + "/retroarch") return true;
    }
    return false;
}

void AddSourceMerged(std::vector<SaveSource> &out, SaveSource cand) {
    const std::string cLow = ToLowerAscii(cand.path);

    for (auto &ex : out) {
        const std::string eLow = ToLowerAscii(ex.path);
        if (cLow == eLow || IsSubPath(cLow, eLow)) {
            if (ex.state != cand.state) ex.state = false;
            return;
        }
    }

    // 새 항목이 기존 항목의 상위이면 하위 항목 제거
    for (auto it = out.begin(); it != out.end();) {
        const std::string eLow = ToLowerAscii(it->path);
        if (IsSubPath(eLow, cLow)) {
            if (it->state != cand.state) cand.state = false;
            it = out.erase(it);
        } else {
            ++it;
        }
    }

    out.push_back(std::move(cand));
}

// SrcError = 원본을 읽지 못함(그 파일만 건너뜀), Error = 쓰기 실패
enum class CopyStatus { Ok, Error, SrcError, Canceled };

CopyStatus CopyFileChecked(const std::string &src, const std::string &dst, long long expectedSize,
                           std::vector<char> &buf, long long &doneBytes, long long totalBytes,
                           const std::string &progressName, const BackupProgress &progress) {
    if (progress && !progress(doneBytes, totalBytes, progressName)) {
        return CopyStatus::Canceled;
    }

    struct stat srcSt {};
    if (stat(src.c_str(), &srcSt) != 0 || !S_ISREG(srcSt.st_mode)) {
        return CopyStatus::SrcError;
    }

    FILE *in = std::fopen(src.c_str(), "rb");
    if (!in) return CopyStatus::SrcError;
    FILE *out = std::fopen(dst.c_str(), "wb");
    if (!out) {
        std::fclose(in);
        return CopyStatus::Error;
    }

    long long copied = 0;
    long long sinceProg = 0;
    CopyStatus st = CopyStatus::Ok;

    for (;;) {
        const size_t n = std::fread(buf.data(), 1, buf.size(), in);
        if (n > 0) {
            if (std::fwrite(buf.data(), 1, n, out) != n) {
                st = CopyStatus::Error;
                break;
            }
            copied += static_cast<long long>(n);
            doneBytes += static_cast<long long>(n);
            sinceProg += static_cast<long long>(n);
            if (sinceProg >= kProgressStep) {
                sinceProg %= kProgressStep;
                if (progress && !progress(doneBytes, totalBytes, progressName)) {
                    st = CopyStatus::Canceled;
                    break;
                }
            }
        }
        if (n < buf.size()) {
            if (std::ferror(in)) st = CopyStatus::SrcError;
            break;
        }
    }

    if (st == CopyStatus::Ok && std::fflush(out) != 0) st = CopyStatus::Error;
    if (std::fclose(out) != 0 && st == CopyStatus::Ok) st = CopyStatus::Error;
    if (std::fclose(in) != 0 && st == CopyStatus::Ok) st = CopyStatus::Error;

    if (st != CopyStatus::Ok) {
        std::remove(dst.c_str());
        return st;
    }

    long long actualSize = -1;
    if (!IsRegFile(dst, &actualSize) || actualSize != copied ||
        (expectedSize >= 0 && actualSize != expectedSize)) {
        std::remove(dst.c_str());
        return CopyStatus::Error;
    }
    return CopyStatus::Ok;
}

bool WriteTextChecked(const std::string &path, const std::string &data) {
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = true;
    if (!data.empty() && std::fwrite(data.data(), 1, data.size(), f) != data.size()) ok = false;
    if (ok && std::fflush(f) != 0) ok = false;
    if (std::fclose(f) != 0) ok = false;
    if (!ok) {
        std::remove(path.c_str());
        return false;
    }
    long long sz = -1;
    if (!IsRegFile(path, &sz) || sz < 0 || static_cast<size_t>(sz) != data.size()) {
        std::remove(path.c_str());
        return false;
    }
    return true;
}

struct CollectedFile {
    size_t srcIdx = 0;
    std::string relPath;
    std::string fullSrc;
    long long size = 0;
};

bool CollectFiles(const std::string &baseDir, const std::string &relPrefix, size_t srcIdx,
                  int depth, std::vector<CollectedFile> &files, long long &totalBytes, int &skipped) {
    if (depth >= kMaxDepth) {  // 너무 깊은 폴더: 빠졌다는 사실을 알림
        ++skipped;
        return true;
    }
    const std::string curDir = relPrefix.empty() ? baseDir : JoinPath(baseDir, relPrefix);
    DIR *d = opendir(curDir.c_str());
    if (!d) {
        ++skipped;
        return true;
    }

    std::vector<std::string> names;
    while (struct dirent *ent = readdir(d)) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        names.push_back(std::move(name));
    }
    closedir(d);

    std::sort(names.begin(), names.end());
    for (const std::string &name : names) {
        // 이름에 탭·줄바꿈이 있거나 열 수 없는 파일(스위치의 일부 한글 이름 등)은 건너뛰고 셈
        if (HasBadChars(name)) {
            ++skipped;
            continue;
        }

        const std::string rel = relPrefix.empty() ? name : (relPrefix + "/" + name);
        const std::string full = JoinPath(curDir, name);
        struct stat st {};
        if (stat(full.c_str(), &st) != 0) {
            ++skipped;
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            if (!CollectFiles(baseDir, rel, srcIdx, depth + 1, files, totalBytes, skipped)) return false;
        } else if (S_ISREG(st.st_mode)) {
            const long long sz = static_cast<long long>(st.st_size);
            if (sz < 0 || totalBytes > LLONG_MAX - sz) return false;
            files.push_back({srcIdx, rel, full, sz});
            totalBytes += sz;
        }
    }
    return true;
}

bool SplitTabsExact(const std::string &line, int expectedTabs, std::vector<std::string> &fields) {
    fields.clear();
    size_t start = 0;
    for (int t = 0; t < expectedTabs; ++t) {
        size_t pos = line.find('\t', start);
        if (pos == std::string::npos) return false;
        fields.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    if (line.find('\t', start) != std::string::npos) return false;
    fields.push_back(line.substr(start));
    return true;
}

bool ParseManifestHeaderOnly(const std::string &manifestPath, BackupInfo &info) {
    FILE *f = std::fopen(manifestPath.c_str(), "rb");
    if (!f) return false;

    std::string line;
    bool ioErr = false;
    if (!ReadLine(f, line, ioErr) || line != "JOYBACKUP 1") {
        std::fclose(f);
        return false;
    }

    bool hasAuto = false, hasStates = false, hasEnd = false;
    long long fCount = 0, fBytes = 0;
    long long endFiles = 0, endBytes = 0;
    std::vector<std::string> fields;
    bool valid = true;

    while (ReadLine(f, line, ioErr)) {
        if (hasEnd) {
            valid = false;
            break;
        }
        if (line == "auto\t0" || line == "auto\t1") {
            info.autoMade = (line.back() == '1');
            hasAuto = true;
        } else if (line == "states\t0" || line == "states\t1") {
            info.states = (line.back() == '1');
            hasStates = true;
        } else if (line.size() > 2 && line[0] == 'S' && line[1] == '\t') {
            if (!SplitTabsExact(line, 4, fields) || !IsValidId(fields[1]) ||
                (fields[2] != "0" && fields[2] != "1") || fields[3].empty()) {
                valid = false;
                break;
            }
        } else if (line.size() > 2 && line[0] == 'F' && line[1] == '\t') {
            long long sz = 0;
            if (!SplitTabsExact(line, 3, fields) || !IsValidId(fields[1]) ||
                !ParseNonNegInt64(fields[2], sz) || fields[3].empty() ||
                fBytes > LLONG_MAX - sz) {
                valid = false;
                break;
            }
            ++fCount;
            fBytes += sz;
        } else if (line.size() > 4 && line.compare(0, 4, "END\t") == 0) {
            if (!SplitTabsExact(line, 2, fields) ||
                !ParseNonNegInt64(fields[1], endFiles) ||
                !ParseNonNegInt64(fields[2], endBytes)) {
                valid = false;
                break;
            }
            hasEnd = true;
        } else {
            valid = false;
            break;
        }
    }

    if (std::fclose(f) != 0 || ioErr) return false;
    if (!valid || !hasAuto || !hasStates || !hasEnd) return false;
    if (fCount != endFiles || fBytes != endBytes || endFiles > INT_MAX) return false;

    info.files = static_cast<int>(endFiles);
    info.bytes = endBytes;
    return true;
}

struct RestoreEntry {
    std::string id;
    std::string destDir;
    std::string relPath;
    long long size = 0;
};

bool ParseManifestFull(const std::string &manifestPath, std::vector<RestoreEntry> &entries,
                       long long &totalBytes) {
    entries.clear();
    totalBytes = 0;

    FILE *f = std::fopen(manifestPath.c_str(), "rb");
    if (!f) return false;

    std::string line;
    bool ioErr = false;
    if (!ReadLine(f, line, ioErr) || line != "JOYBACKUP 1") {
        std::fclose(f);
        return false;
    }

    bool hasAuto = false, hasStates = false, hasEnd = false;
    long long endFiles = 0, endBytes = 0;
    std::map<std::string, std::string> idToDest;
    std::vector<std::string> fields;
    bool valid = true;

    while (ReadLine(f, line, ioErr)) {
        if (hasEnd) {
            valid = false;
            break;
        }
        if (line == "auto\t0" || line == "auto\t1") {
            hasAuto = true;
        } else if (line == "states\t0" || line == "states\t1") {
            hasStates = true;
        } else if (line.size() > 2 && line[0] == 'S' && line[1] == '\t') {
            if (!SplitTabsExact(line, 4, fields) || !IsValidId(fields[1]) ||
                (fields[2] != "0" && fields[2] != "1") || !IsValidDestPath(fields[3])) {
                valid = false;
                break;
            }
            if (!idToDest.emplace(fields[1], TrimTrailingSlash(fields[3])).second) {
                valid = false;
                break;
            }
        } else if (line.size() > 2 && line[0] == 'F' && line[1] == '\t') {
            long long sz = 0;
            if (!SplitTabsExact(line, 3, fields) || !IsValidId(fields[1]) ||
                !ParseNonNegInt64(fields[2], sz) || !IsValidRelPath(fields[3])) {
                valid = false;
                break;
            }
            auto it = idToDest.find(fields[1]);
            if (it == idToDest.end() || totalBytes > LLONG_MAX - sz) {
                valid = false;
                break;
            }
            entries.push_back({fields[1], it->second, fields[3], sz});
            totalBytes += sz;
        } else if (line.size() > 4 && line.compare(0, 4, "END\t") == 0) {
            if (!SplitTabsExact(line, 2, fields) ||
                !ParseNonNegInt64(fields[1], endFiles) ||
                !ParseNonNegInt64(fields[2], endBytes)) {
                valid = false;
                break;
            }
            hasEnd = true;
        } else {
            valid = false;
            break;
        }
    }

    if (std::fclose(f) != 0 || ioErr) return false;
    if (!valid || !hasAuto || !hasStates || !hasEnd) return false;
    if (static_cast<long long>(entries.size()) != endFiles || totalBytes != endBytes) return false;
    return true;
}

} // namespace

std::string CfgValue(const std::string &cfgPath, const std::string &key) {
    if (cfgPath.empty() || key.empty()) return "";
    FILE *f = std::fopen(cfgPath.c_str(), "rb");
    if (!f) return "";

    std::string line;
    std::string result;
    bool ioErr = false;
    while (ReadLine(f, line, ioErr)) {
        std::string trimmed = TrimSpace(line);
        if (trimmed.empty() || trimmed[0] == '#') continue;

        size_t eq = trimmed.find('=');
        if (eq == std::string::npos) continue;

        std::string k = TrimSpace(trimmed.substr(0, eq));
        if (k != key) continue;

        std::string v = TrimSpace(trimmed.substr(eq + 1));
        if (!v.empty() && v.front() == '"') {
            size_t q = v.find('"', 1);
            if (q != std::string::npos) {
                v = v.substr(1, q - 1);
            } else {
                v = v.substr(1);
            }
        }
        result = std::move(v);
    }

    std::fclose(f);
    return result;
}

std::vector<SaveSource> FindSaveSources(const std::string &sd, const std::vector<std::string> &emuDirs,
                                        bool states) {
    std::string sdNorm = TrimTrailingSlash(sd);
    if (sdNorm == "/") sdNorm.clear();

    std::vector<SaveSource> out;
    const std::string cfgPath = sdNorm + "/retroarch/retroarch.cfg";

    auto resolveRa = [&](const char *cfgKey, const char *defRel, const char *id,
                         const char *label, bool isState) {
        std::string v = TrimSpace(CfgValue(cfgPath, cfgKey));
        if (v.empty() || v == "default") {
            v = defRel;
        } else if (v.size() >= 2 && v[0] == ':' && v[1] == '/') {
            v = "/retroarch/" + v.substr(2);
        } else if (v.size() >= 6 && ToLowerAscii(v.substr(0, 6)) == "sdmc:/") {
            v = "/" + v.substr(6);
        }
        v = NormalizeSlashes(v);

        std::string full;
        if (sdNorm.empty()) {
            full = v;
        } else if (!v.empty() && v[0] == '/') {
            const std::string vLow = ToLowerAscii(v);
            const std::string sdLow = ToLowerAscii(sdNorm);
            if (vLow == sdLow || IsSubPath(vLow, sdLow)) {
                full = v;
            } else {
                full = sdNorm + v;
            }
        } else {
            full = JoinPath(sdNorm, v);
        }
        full = NormalizeSlashes(full);

        if (HasDotDot(full) || IsTooBroadPath(full, sdNorm)) return;
        if (!IsDir(full) || !DirHasAnyFile(full)) return;

        AddSourceMerged(out, {id, label, full, isState});
    };

    resolveRa("savefile_directory", "/retroarch/cores/savefiles", "ra_saves",
              "RetroArch savefiles", false);
    if (states) {
        resolveRa("savestate_directory", "/retroarch/cores/savestates", "ra_states",
                  "RetroArch savestates", true);
    }

    // 개별 에뮬 폴더 후보 수집 및 중복 제거
    std::vector<std::string> emus;
    std::set<std::string> seenEmu;
    auto pushEmu = [&](const std::string &raw) {
        std::string d = NormalizeSlashes(raw);
        if (d.empty() || d == "/") return;
        if (d[0] != '/') d = "/" + d;
        std::string low = ToLowerAscii(d);
        if (low == "/switch") return;
        if (seenEmu.insert(low).second) emus.push_back(std::move(d));
    };

    for (const std::string &d : emuDirs) pushEmu(d);
    pushEmu("/switch/ppsspp");
    pushEmu("/switch/ppsspp-nx");
    pushEmu("/switch/drastic");

    struct SubCand {
        const char *sub;
        bool state;
        const char *only;  // 이 에뮬 폴더에서만 (nullptr = 모두)
    };
    static constexpr SubCand kSubs[] = {
        {"PSP/SAVEDATA", false, nullptr},
        {"config/ppsspp/PSP/SAVEDATA", false, nullptr},
        {"PSP/PPSSPP_STATE", true, nullptr},
        {"config/ppsspp/PSP/PPSSPP_STATE", true, nullptr},
        {"backup", false, "drastic"},  // DraStic 의 세이브 폴더. 다른 앱의 backup 은 세이브가 아님
        {"savestates", true, nullptr},
        {"memcards", false, nullptr},
        {"sstates", true, nullptr},
        {"saves", false, nullptr},
        {"save", false, nullptr},
        {"states", true, nullptr},
    };

    for (const std::string &emu : emus) {
        size_t slash = emu.find_last_of('/');
        std::string emuName = (slash == std::string::npos) ? emu : emu.substr(slash + 1);
        if (emuName.empty()) continue;

        for (const SubCand &sc : kSubs) {
            if (sc.state && !states) continue;
            if (sc.only && ToLowerAscii(emuName) != sc.only) continue;
            std::string full = NormalizeSlashes(sdNorm + emu + "/" + sc.sub);
            if (HasDotDot(full) || IsTooBroadPath(full, sdNorm)) continue;
            if (!IsDir(full) || !DirHasAnyFile(full)) continue;

            std::string baseId = "emu_" + SanitizeIdPart(emuName) + "_" + SanitizeIdPart(sc.sub);
            std::string label = emuName + " " + sc.sub;
            AddSourceMerged(out, {std::move(baseId), std::move(label), std::move(full), sc.state});
        }
    }

    // 최종 id 중복 방지
    std::set<std::string> usedIds;
    for (auto &s : out) {
        std::string id = s.id;
        int n = 2;
        while (!usedIds.insert(id).second) {
            id = s.id + std::to_string(n++);
        }
        s.id = std::move(id);
    }

    return out;
}

BackupResult CreateBackup(const std::string &root, const std::string &stamp,
                          const std::vector<SaveSource> &sources, bool autoMade,
                          const BackupProgress &progress) {
    BackupResult res;
    const std::string rootNorm = TrimTrailingSlash(root);
    if (rootNorm.empty() || !IsValidId(stamp)) {
        res.error = "copy";
        return res;
    }
    if (!MkDirs(rootNorm)) {
        res.error = "copy";
        return res;
    }

    // 목록과 총 바이트 선 수집
    std::vector<CollectedFile> files;
    long long totalBytes = 0;
    bool hasStates = false;

    for (size_t i = 0; i < sources.size(); ++i) {
        const SaveSource &s = sources[i];
        if (!IsValidId(s.id) || s.path.empty() || HasBadChars(s.path)) {
            res.error = "copy";
            return res;
        }
        if (s.state) hasStates = true;
        const std::string srcLow = ToLowerAscii(TrimTrailingSlash(s.path)), rootLow = ToLowerAscii(rootNorm);
        if (srcLow == rootLow || IsSubPath(rootLow, srcLow)) {  // 백업 폴더를 품은 폴더는 백업하지 않음
            res.error = "copy";
            return res;
        }
        if (!IsDir(s.path)) continue;
        if (!CollectFiles(TrimTrailingSlash(s.path), "", i, 0, files, totalBytes, res.failed)) {
            res.error = "copy";
            return res;
        }
    }

    if (files.empty()) {
        res.error = "empty";
        return res;
    }

    // 여유 공간 확인 (총합 + 32MB)
    long long avail = 0;
    if (FreeSpace(rootNorm, avail)) {
        if (avail < kSpaceMargin || avail - kSpaceMargin < totalBytes) {
            res.error = "space";
            return res;
        }
    }

    // 같은 이름이 이미 있으면 _2, _3 ... 부여
    std::string finalName = stamp;
    int suffix = 2;
    while (PathExists(JoinPath(rootNorm, finalName)) ||
           PathExists(JoinPath(rootNorm, finalName + ".part"))) {
        finalName = stamp + "_" + std::to_string(suffix++);
    }

    const std::string finalDir = JoinPath(rootNorm, finalName);
    const std::string partDir = finalDir + ".part";
    if (!MkDirs(partDir)) {
        res.error = "copy";
        return res;
    }

    std::vector<char> buf(kCopyBufSize);
    long long doneBytes = 0;
    int copiedFiles = 0;
    long long copiedBytes = 0;
    std::vector<const CollectedFile *> copied;
    copied.reserve(files.size());

    for (const CollectedFile &fe : files) {
        const std::string &id = sources[fe.srcIdx].id;
        const std::string dstPath = JoinPath(JoinPath(partDir, id), fe.relPath);
        if (!MkDirs(ParentDir(dstPath))) {
            RemoveTree(partDir);
            res.error = "copy";
            return res;
        }

        const CopyStatus st = CopyFileChecked(fe.fullSrc, dstPath, fe.size, buf, doneBytes,
                                              totalBytes, id + "/" + fe.relPath, progress);
        if (st == CopyStatus::Canceled) {
            RemoveTree(partDir);
            res.canceled = true;
            return res;
        }
        if (st == CopyStatus::Error) {
            RemoveTree(partDir);
            res.error = "copy";
            return res;
        }
        if (st == CopyStatus::SrcError) {
            ++res.failed;
            continue;
        }
        ++copiedFiles;
        copiedBytes += fe.size;
        copied.push_back(&fe);
    }
    if (copied.empty()) {
        RemoveTree(partDir);
        res.error = "copy";
        return res;
    }

    // manifest.txt 마지막에 기록
    std::string manifest;
    manifest.reserve(files.size() * 64 + 256);
    manifest += "JOYBACKUP 1\n";
    manifest += autoMade ? "auto\t1\n" : "auto\t0\n";
    manifest += hasStates ? "states\t1\n" : "states\t0\n";

    for (const SaveSource &s : sources) {
        std::string safeLabel = s.label;
        for (char &c : safeLabel) {
            if (c == '\t' || c == '\n' || c == '\r') c = ' ';
        }
        manifest += "S\t";
        manifest += s.id;
        manifest += s.state ? "\t1\t" : "\t0\t";
        manifest += TrimTrailingSlash(s.path);
        manifest += "\t";
        manifest += safeLabel;
        manifest += "\n";
    }
    for (const CollectedFile *pf : copied) {
        const CollectedFile &fe = *pf;
        manifest += "F\t";
        manifest += sources[fe.srcIdx].id;
        manifest += "\t";
        manifest += std::to_string(fe.size);
        manifest += "\t";
        manifest += fe.relPath;
        manifest += "\n";
    }
    manifest += "END\t";
    manifest += std::to_string(copiedFiles);
    manifest += "\t";
    manifest += std::to_string(copiedBytes);
    manifest += "\n";

    if (!WriteTextChecked(JoinPath(partDir, "manifest.txt"), manifest)) {
        RemoveTree(partDir);
        res.error = "copy";
        return res;
    }

    if (std::rename(partDir.c_str(), finalDir.c_str()) != 0) {
        RemoveTree(partDir);
        res.error = "copy";
        return res;
    }

    res.ok = true;
    res.files = copiedFiles;
    res.bytes = copiedBytes;
    res.dir = finalDir;
    return res;
}

std::vector<BackupInfo> ListBackups(const std::string &root) {
    std::vector<BackupInfo> out;
    const std::string rootNorm = TrimTrailingSlash(root);
    if (rootNorm.empty()) return out;

    DIR *d = opendir(rootNorm.c_str());
    if (!d) return out;

    std::vector<std::string> names;
    while (struct dirent *ent = readdir(d)) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        if (name.size() >= 5 && EndsWith(name, ".part", 5)) continue;
        names.push_back(std::move(name));
    }
    closedir(d);

    for (const std::string &name : names) {
        const std::string dir = JoinPath(rootNorm, name);
        if (!IsDir(dir)) continue;

        BackupInfo info;
        info.dir = dir;
        info.name = name;
        if (ParseManifestHeaderOnly(JoinPath(dir, "manifest.txt"), info)) {
            out.push_back(std::move(info));
        }
    }

    std::sort(out.begin(), out.end(), [](const BackupInfo &a, const BackupInfo &b) {
        return a.name > b.name;
    });
    return out;
}

BackupResult RestoreBackup(const BackupInfo &b, const BackupProgress &progress) {
    BackupResult res;
    res.dir = b.dir;
    if (b.dir.empty()) {
        res.error = "broken";
        return res;
    }

    std::vector<RestoreEntry> entries;
    long long totalBytes = 0;
    if (!ParseManifestFull(JoinPath(b.dir, "manifest.txt"), entries, totalBytes)) {
        res.error = "broken";
        return res;
    }

    // 복원 전 모든 백업 파일 존재 및 크기 사전 검증
    long long grow = 0, largest = 0;  // 임시 파일로 쓴 뒤 바꾸므로: 늘어나는 양 + 가장 큰 파일 하나
    for (const RestoreEntry &e : entries) {
        long long cur = 0;
        IsRegFile(JoinPath(e.destDir, e.relPath), &cur);
        grow += std::max(0LL, e.size - cur);
        largest = std::max(largest, e.size);
        const std::string srcPath = JoinPath(JoinPath(b.dir, e.id), e.relPath);
        long long sz = -1;
        if (!IsRegFile(srcPath, &sz) || sz != e.size) {
            res.error = "broken";
            return res;
        }
    }

    // 여유 공간 확인
    const std::string spaceProbe = entries.empty() ? b.dir : entries[0].destDir;
    long long avail = 0;
    if (FreeSpace(spaceProbe, avail)) {
        if (avail < kSpaceMargin || avail - kSpaceMargin < grow + largest) {
            res.error = "space";
            return res;
        }
    }

    std::vector<char> buf(kCopyBufSize);
    long long doneBytes = 0;

    for (const RestoreEntry &e : entries) {
        const std::string srcPath = JoinPath(JoinPath(b.dir, e.id), e.relPath);
        const std::string dstPath = JoinPath(e.destDir, e.relPath);
        const std::string tmpPath = dstPath + ".joytmp";
        const long long beforeDone = doneBytes;

        if (!MkDirs(ParentDir(dstPath))) {
            ++res.failed;
            doneBytes = beforeDone + e.size;
            continue;
        }

        std::remove(tmpPath.c_str());
        const CopyStatus st = CopyFileChecked(srcPath, tmpPath, e.size, buf, doneBytes, totalBytes,
                                              e.id + "/" + e.relPath, progress);
        if (st == CopyStatus::Canceled) {
            std::remove(tmpPath.c_str());
            res.canceled = true;
            return res;
        }
        if (st != CopyStatus::Ok) {
            std::remove(tmpPath.c_str());
            ++res.failed;
            doneBytes = beforeDone + e.size;
            continue;
        }

        if (PathExists(dstPath)) {
            if (std::remove(dstPath.c_str()) != 0) {
                std::remove(tmpPath.c_str());
                ++res.failed;
                continue;
            }
        }
        if (std::rename(tmpPath.c_str(), dstPath.c_str()) != 0) {
            std::remove(tmpPath.c_str());
            ++res.failed;
            continue;
        }

        ++res.files;
        res.bytes += e.size;
    }

    if (res.failed > 0) {
        res.ok = false;
        res.error = "copy";
    } else {
        res.ok = true;
    }
    return res;
}

bool DeleteBackup(const std::string &root, const BackupInfo &b) {
    const std::string rootNorm = TrimTrailingSlash(root);
    if (rootNorm.empty() || b.name.empty()) return false;
    if (b.name[0] < '0' || b.name[0] > '9') return false;
    if (b.name.find('/') != std::string::npos || b.name.find('\\') != std::string::npos ||
        b.name.find("..") != std::string::npos) {
        return false;
    }
    if (b.dir != JoinPath(rootNorm, b.name)) return false;
    if (!IsDir(b.dir)) return false;
    return RemoveTree(b.dir, 0);
}

int PruneBackups(const std::string &root, int keep, const std::vector<std::string> &keepDirs) {
    if (keep < 0) return 0;
    const std::vector<BackupInfo> list = ListBackups(root);
    int manualSeen = 0;
    int autoSeen = 0;
    int deleted = 0;

    for (const BackupInfo &b : list) {
        int &seen = b.autoMade ? autoSeen : manualSeen;
        ++seen;
        // 시계가 뒤로 간 기기에서는 방금 만든 백업이 가장 오래된 것으로 보일 수 있음 → 지정한 것은 지우지 않음
        if (seen > keep && std::find(keepDirs.begin(), keepDirs.end(), b.dir) == keepDirs.end()) {
            if (DeleteBackup(root, b)) ++deleted;
        }
    }
    return deleted;
}

void CleanBackups(const std::string &root) {
    const std::string rootNorm = TrimTrailingSlash(root);
    if (rootNorm.empty()) return;

    DIR *d = opendir(rootNorm.c_str());
    if (!d) return;

    std::vector<std::string> targets;
    while (struct dirent *ent = readdir(d)) {
        std::string name = ent->d_name;
        if (name.size() <= 5) continue;
        if (name[0] < '0' || name[0] > '9') continue;
        if (!EndsWith(name, ".part", 5)) continue;
        if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos ||
            name.find("..") != std::string::npos) {
            continue;
        }
        targets.push_back(std::move(name));
    }
    closedir(d);

    for (const std::string &name : targets) {
        const std::string full = JoinPath(rootNorm, name);
        if (IsDir(full)) {
            RemoveTree(full, 0);
        }
    }
}
