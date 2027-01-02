// 게임 하나에 딸린 파일 찾기
#include "romfiles.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

static std::string LowerAscii(std::string s) {
    for (auto &c : s)
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    return s;
}

// 롬 파일과 짝 파일(cue -> bin, m3u -> 디스크, gdi -> 트랙, ccd -> img·sub, mds -> mdf). 롬 폴더 안의 파일만 (.. 경로 제외)
void CollectRomFiles(const std::string &file, int depth, std::vector<std::string> &out) {
    if (std::find(out.begin(), out.end(), file) != out.end()) return;
    out.push_back(file);
    if (depth <= 0) return;
    size_t sl = file.find_last_of('/');
    std::string dir = sl == std::string::npos ? "" : file.substr(0, sl);
    size_t dot = file.find_last_of('.');
    std::string ext = dot == std::string::npos || dot < sl ? "" : LowerAscii(file.substr(dot + 1));
    std::string stem = dot == std::string::npos || dot < sl ? file : file.substr(0, dot);
    auto add = [&](std::string rel) {
        while (!rel.empty() && (rel.back() == '\r' || rel.back() == ' ' || rel.back() == '\t')) rel.pop_back();
        size_t a = rel.find_first_not_of(" \t");
        if (a == std::string::npos) return;
        rel = rel.substr(a);
        if (rel.size() >= 2 && rel.front() == '"' && rel.back() == '"') rel = rel.substr(1, rel.size() - 2);
        for (char &c : rel) if (c == '\\') c = '/';
        if (rel.empty() || rel[0] == '/' || rel.find("..") != std::string::npos) return;
        std::string p = dir + "/" + rel;
        struct stat st;
        if (stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode)) CollectRomFiles(p, depth - 1, out);
    };
    std::ifstream in(file);
    std::string line;
    if (ext == "cue") {
        while (std::getline(in, line)) {
            size_t f = line.find("FILE");
            if (f == std::string::npos) continue;
            size_t q1 = line.find('"', f), q2 = q1 == std::string::npos ? q1 : line.find('"', q1 + 1);
            if (q2 != std::string::npos) add(line.substr(q1 + 1, q2 - q1 - 1));
        }
    } else if (ext == "m3u") {
        while (std::getline(in, line))
            if (!line.empty() && line[0] != '#') add(line);
    } else if (ext == "gdi") {
        bool first = true;
        while (std::getline(in, line)) {
            if (first) { first = false; continue; }  // 첫 줄 = 트랙 수
            // 번호 LBA 형식 섹터크기 "파일 이름" 오프셋
            std::istringstream ss(line);
            std::string tok, name;
            for (int i = 0; i < 4 && ss >> tok; i++) {}
            std::getline(ss, name);
            size_t a = name.find_first_not_of(' ');
            if (a == std::string::npos) continue;
            name = name.substr(a);
            if (name[0] == '"') { size_t q = name.find('"', 1); name = q == std::string::npos ? "" : name.substr(1, q - 1); }
            else name = name.substr(0, name.find(' '));
            add(name);
        }
    } else if (ext == "ccd") {
        for (const char *e : {".img", ".sub"}) add(stem.substr(sl + 1) + e);
    } else if (ext == "mds") {
        add(stem.substr(sl + 1) + ".mdf");
    }
}

// 이 게임만 쓰는 그림·영상인지: 파일 이름이 롬 이름과 같거나 롬 이름 폴더 안 (media/<롬>/boxart.png 등)
bool OwnMedia(const std::string &media, const std::string &rom) {
    auto stemOf = [](const std::string &p) {
        size_t sl = p.find_last_of('/');
        std::string n = sl == std::string::npos ? p : p.substr(sl + 1);
        size_t dot = n.find_last_of('.');
        return LowerAscii(dot == std::string::npos ? n : n.substr(0, dot));
    };
    if (media.empty()) return false;
    std::string rs = stemOf(rom);
    if (rs.empty()) return false;  // 이름 없는 롬(.xxx): 무엇이든 맞아 버리므로 그림은 지우지 않음
    if (stemOf(media) == rs) return true;
    size_t sl = media.find_last_of('/');
    if (sl == std::string::npos) return false;
    std::string parent = media.substr(0, sl);
    size_t ps = parent.find_last_of('/');
    return LowerAscii(ps == std::string::npos ? parent : parent.substr(ps + 1)) == rs;
}
