// JoyRomName — 조이런처 보조 프로그램 (BACKLOG #53)
// 스위치 파일 시스템은 한글 파일·폴더 이름을 읽지 못한다(_ 로 바뀜). 롬 폴더의 한글 이름을 로마자로 바꾸고
// 목록 파일(gamelist.xml·metadata.pegasus.txt)·m3u·cue·조이런처 데이터의 경로를 함께 고친다.
// 게임 표시 이름(<name>, game:)은 한글 그대로 둔다.
//
// 사용: joyromname <폴더>            미리보기 (바꿀 목록만 보여 줌)
//       joyromname <폴더> --apply    적용 (되돌리기 기록 <폴더>/joyromname_undo_<시각>.txt)
//       joyromname --undo <기록 파일> 되돌리기
// 윈도우: 폴더를 JoyRomName.exe 위에 끌어 놓으면 미리보기 후 적용할지 묻는다.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;
static const char *kVersion = "1.0.0";

// ---------------------------------------------------------------- UTF-8
static std::string U8(const fs::path &p) {
    auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
static fs::path P(const std::string &s) { return fs::u8path(s); }

static std::vector<char32_t> Decode(const std::string &s) {
    std::vector<char32_t> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        char32_t cp;
        int n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; n = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; n = 3; }
        else { cp = c & 0x07; n = 4; }
        for (int k = 1; k < n && i + k < s.size(); k++) cp = (cp << 6) | (s[i + k] & 0x3F);
        out.push_back(cp);
        i += n;
    }
    return out;
}
static void Encode(char32_t cp, std::string &o) {
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
}
static bool IsHangul(char32_t c) {
    return (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F);
}
static bool HasHangul(const std::string &s) {
    for (char32_t c : Decode(s)) if (IsHangul(c)) return true;
    return false;
}

// ---------------------------------------------------------------- 로마자 (국어의 로마자 표기법, 음운 변화 일부 반영)
static const char *kCho[] = {"g", "kk", "n", "d", "tt", "r", "m", "b", "pp", "s", "ss", "", "j", "jj", "ch", "k", "t", "p", "h"};
static const char *kJung[] = {"a", "ae", "ya", "yae", "eo", "e", "yeo", "ye", "o", "wa", "wae", "oe", "yo",
                              "u", "wo", "we", "wi", "yu", "eu", "ui", "i"};
static const char *kJong[] = {"", "k", "k", "k", "n", "n", "n", "t", "l", "k", "m", "l", "l", "l", "p", "l",
                              "m", "p", "p", "t", "t", "ng", "t", "t", "k", "t", "p", "t"};
// 받침 + 다음 초성 ㅇ: 받침을 다음 음절로 넘겨 읽음 (예: 한국어 -> hangugeo)
static const char *kJongLink[] = {"", "g", "kk", "ks", "n", "nj", "nh", "d", "r", "lg", "lm", "lb", "ls", "lt", "lp", "lh",
                                  "m", "b", "bs", "s", "ss", "ng", "j", "ch", "k", "t", "p", "h"};
// 호환 자모 (ㄱ, ㅏ 등 낱자)
static std::string CompatJamo(char32_t c) {
    static const char *t[] = {"g", "kk", "gs", "n", "nj", "nh", "d", "tt", "r", "lg", "lm", "lb", "ls", "lt", "lp", "lh",
                              "m", "b", "pp", "bs", "s", "ss", "", "j", "jj", "ch", "k", "t", "p", "h",
                              "a", "ae", "ya", "yae", "eo", "e", "yeo", "ye", "o", "wa", "wae", "oe", "yo", "u", "wo", "we", "wi", "yu", "eu", "ui", "i"};
    int i = (int)c - 0x3131;
    return i >= 0 && i < (int)(sizeof(t) / sizeof(t[0])) ? t[i] : "";
}

static std::string Romanize(const std::string &name) {
    std::vector<char32_t> cs = Decode(name);
    std::string out;
    bool prevHangul = false, wordStart = true;
    for (size_t i = 0; i < cs.size(); i++) {
        char32_t c = cs[i];
        if (c >= 0xAC00 && c <= 0xD7A3) {
            int s = (int)c - 0xAC00, cho = s / 588, jung = (s % 588) / 28, jong = s % 28;
            bool nextVowelStart = i + 1 < cs.size() && cs[i + 1] >= 0xAC00 && cs[i + 1] <= 0xD7A3 && ((int)cs[i + 1] - 0xAC00) / 588 == 11;
            std::string syl = std::string(kCho[cho]) + kJung[jung] + (jong && nextVowelStart ? kJongLink[jong] : kJong[jong]);
            // 앞 음절 받침이 넘어왔으면 이 음절의 ㅇ 초성은 소리 없음 (이미 kCho[11] = "")
            if (wordStart && !syl.empty()) syl[0] = (char)toupper((unsigned char)syl[0]);
            out += syl;
            prevHangul = true;
            wordStart = false;
        } else if (c >= 0x3131 && c <= 0x318E) {
            out += CompatJamo(c);
            prevHangul = true;
            wordStart = false;
        } else if (c >= 0x1100 && c <= 0x11FF) {
            prevHangul = true;  // 옛 자모: 생략
        } else {
            // 한글 바로 뒤 영숫자는 띄어서 읽기 좋게 (예: 한글패치2 -> Hangeulpaechi2 는 그대로 둠)
            Encode(c, out);
            wordStart = c == ' ' || c == '_' || c == '-' || c == '(' || c == '[' || c == '.';
            prevHangul = false;
        }
    }
    (void)prevHangul;
    // 윈도우·FAT 에 쓸 수 없는 글자 정리
    std::string clean;
    for (char ch : out) clean += strchr("<>:\"/\\|?*", ch) ? '_' : ch;
    while (!clean.empty() && (clean.back() == ' ' || clean.back() == '.')) clean.pop_back();
    return clean.empty() ? "_" : clean;
}

// ---------------------------------------------------------------- 계획
struct Rename { fs::path from, to; bool dir; };
struct TextEdit { fs::path file; std::string before, after; int changes = 0; };

static std::string Lower(std::string s) {
    for (auto &c : s) c = (char)tolower((unsigned char)c);
    return s;
}
static std::string Ext(const fs::path &p) { return Lower(U8(p.extension())); }
static std::string ReadFile(const fs::path &p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
static bool WriteFile(const fs::path &p, const std::string &s) {
    std::ofstream o(p, std::ios::binary | std::ios::trunc);
    o << s;
    return (bool)o;
}

struct Plan {
    fs::path root;
    std::vector<Rename> renames;                // 깊은 것부터 (적용 순서)
    std::map<std::string, std::string> pathMap; // 바꾼 뒤 기준 전체 경로 문자열 매핑 (옛 경로 -> 새 경로)
    std::vector<TextEdit> edits;
    std::vector<std::string> warnings;
};

static void Collect(Plan &plan) {
    // 깊은 것부터 모아야 상위 폴더 이름을 바꾸기 전에 하위 항목을 처리할 수 있다
    std::vector<fs::path> items;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(plan.root, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        std::string n = U8(it->path().filename());
        if (n.rfind("joyromname_undo_", 0) == 0) continue;
        if (HasHangul(n)) items.push_back(it->path());
    }
    std::sort(items.begin(), items.end(), [](const fs::path &a, const fs::path &b) {
        auto da = std::distance(a.begin(), a.end()), db = std::distance(b.begin(), b.end());
        return da != db ? da > db : a < b;
    });
    std::set<std::string> taken;  // 같은 폴더 안 새 이름 충돌 확인 (소문자)
    for (const auto &p : items) {
        fs::path parent = p.parent_path();
        std::string base = Romanize(U8(p.filename()));
        std::string stem = U8(P(base).stem()), ext = U8(P(base).extension());
        bool dir = fs::is_directory(p);
        if (dir) { stem = base; ext.clear(); }
        std::string cand = base;
        for (int k = 2;; k++) {
            fs::path np = parent / P(cand);
            std::string key = Lower(U8(np));
            if (!taken.count(key) && !fs::exists(np)) { taken.insert(key); break; }
            cand = stem + "_" + std::to_string(k) + ext;
            if (k == 2) plan.warnings.push_back("이름 겹침: " + U8(p.filename()) + " -> " + cand);
        }
        plan.renames.push_back({p, parent / P(cand), dir});
    }
    // 최종 경로 매핑: 상위 폴더 이름이 바뀐 것까지 반영한 "옛 전체 경로 -> 새 전체 경로"
    std::map<std::string, std::string> one;  // 한 단계 매핑 (옛 경로 -> 같은 부모의 새 경로)
    for (const auto &r : plan.renames) one[U8(r.from)] = U8(r.to);
    auto finalPath = [&](const std::string &old) {  // 앞에서부터 각 단계의 새 이름을 이어 붙임
        fs::path cur, acc;
        for (const auto &part : P(old)) {
            cur /= part;
            auto it = one.find(U8(cur));
            acc = it != one.end() ? acc / P(it->second).filename() : acc / part;
        }
        return U8(acc);
    };
    for (const auto &r : plan.renames) plan.pathMap[U8(r.from)] = finalPath(U8(r.from));
}

// 목록 파일 안의 상대·절대 경로 값을 고친다. base: 그 파일이 있는 폴더
static std::string FixPathValue(const Plan &plan, const fs::path &base, const std::string &val, int &n) {
    if (val.empty()) return val;
    std::string v = val;
    bool dot = v.rfind("./", 0) == 0;
    fs::path full = P(v).is_absolute() ? P(v) : base / P(dot ? v.substr(2) : v);
    full = full.lexically_normal();
    // 가장 긴 바뀐 앞부분을 찾는다
    std::string fs_ = U8(full);
    std::string bestOld, bestNew;
    for (const auto &kv : plan.pathMap)
        if ((fs_ == kv.first || fs_.rfind(kv.first + "/", 0) == 0 || fs_.rfind(kv.first + "\\", 0) == 0) && kv.first.size() > bestOld.size()) {
            bestOld = kv.first;
            bestNew = kv.second;
        }
    if (bestOld.empty()) return val;
    std::string nf = bestNew + fs_.substr(bestOld.size());
    n++;
    if (P(v).is_absolute()) return nf;
    // 목록 파일이 있는 폴더도 이름이 바뀔 수 있으니 바뀐 뒤 위치 기준으로 상대 경로를 만든다
    std::string b = U8(base), nb = b;
    size_t bl = 0;
    for (const auto &kv : plan.pathMap)
        if ((b == kv.first || b.rfind(kv.first + "/", 0) == 0 || b.rfind(kv.first + "\\", 0) == 0) && kv.first.size() > bl) {
            bl = kv.first.size();
            nb = kv.second + b.substr(kv.first.size());
        }
    std::string rel = U8(P(nf).lexically_relative(P(nb)));
    for (auto &c : rel) if (c == '\\') c = '/';
    return dot ? "./" + rel : rel;
}

static std::string XmlUnescape(std::string s) {
    const std::pair<const char *, const char *> t[] = {{"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}};
    for (const auto &kv : t) for (size_t p; (p = s.find(kv.first)) != std::string::npos;) s.replace(p, strlen(kv.first), kv.second);
    return s;
}
static std::string XmlEscape(const std::string &s) {
    std::string o;
    for (char c : s) o += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : std::string(1, c);
    return o;
}

static void PlanText(Plan &plan, const fs::path &file) {
    std::string ext = Ext(file), name = Lower(U8(file.filename()));
    std::string txt = ReadFile(file), out;
    fs::path base = file.parent_path();
    int n = 0;
    if (ext == ".xml") {
        // 경로 태그 값만 (<name>·<desc> 는 그대로)
        static const char *tags[] = {"path", "image", "thumbnail", "marquee", "video", "manual", "fanart", "boxback", "titleshot", "map"};
        out = txt;
        for (const char *t : tags) {
            std::string open = std::string("<") + t + ">", close = std::string("</") + t + ">";
            size_t pos = 0;
            while ((pos = out.find(open, pos)) != std::string::npos) {
                size_t a = pos + open.size(), b = out.find(close, a);
                if (b == std::string::npos) break;
                std::string v = XmlUnescape(out.substr(a, b - a));
                std::string nv = FixPathValue(plan, base, v, n);
                if (nv != v) out.replace(a, b - a, XmlEscape(nv));
                pos = a;
            }
        }
    } else if (name == "metadata.pegasus.txt" || ext == ".m3u" || ext == ".cue") {
        std::istringstream in(txt);
        std::string line;
        bool crlf = txt.find("\r\n") != std::string::npos;
        bool first = true;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string nl = line;
            if (ext == ".m3u") {
                if (!line.empty() && line[0] != '#') nl = FixPathValue(plan, base, line, n);
            } else if (ext == ".cue") {
                size_t q1 = line.find('"'), q2 = q1 == std::string::npos ? q1 : line.find('"', q1 + 1);
                if (Lower(line).find("file") != std::string::npos && q2 != std::string::npos)
                    nl = line.substr(0, q1 + 1) + FixPathValue(plan, base, line.substr(q1 + 1, q2 - q1 - 1), n) + line.substr(q2);
            } else {
                // pegasus: file: / files: / assets.*: 키와 그 아래 들여쓴 줄
                static std::string lastKey;
                size_t colon = line.find(':');
                bool indented = !line.empty() && (line[0] == ' ' || line[0] == '\t');
                std::string key = !indented && colon != std::string::npos ? Lower(line.substr(0, colon)) : "";
                if (!indented) lastKey = key;
                bool pathKey = lastKey == "file" || lastKey == "files" || lastKey.rfind("assets.", 0) == 0 || lastKey == "x-image";
                if (pathKey) {
                    if (indented) {
                        size_t s = line.find_first_not_of(" \t");
                        nl = line.substr(0, s) + FixPathValue(plan, base, line.substr(s), n);
                    } else {
                        size_t s = line.find_first_not_of(" \t", colon + 1);
                        if (s != std::string::npos) nl = line.substr(0, s) + FixPathValue(plan, base, line.substr(s), n);
                    }
                }
            }
            if (!first) out += crlf ? "\r\n" : "\n";
            out += nl;
            first = false;
        }
        if (!txt.empty() && txt.back() == '\n') out += crlf ? "\r\n" : "\n";
    } else {
        return;
    }
    if (n > 0 && out != txt) plan.edits.push_back({file, txt, out, n});
}

// 조이런처 데이터(/JoyLauncher/*.txt): SD 기준 절대 경로 "/roms/..." 를 바꾼다. sdRoot: SD 최상위
static void PlanJoyData(Plan &plan, const fs::path &sdRoot) {
    fs::path jd = sdRoot / "JoyLauncher";
    if (!fs::is_directory(jd)) return;
    std::vector<std::pair<std::string, std::string>> rep;  // SD 경로 (옛 -> 새)
    for (const auto &kv : plan.pathMap) {
        std::string o = U8(P(kv.first).lexically_relative(sdRoot)), nw = U8(P(kv.second).lexically_relative(sdRoot));
        for (auto &c : o) if (c == '\\') c = '/';
        for (auto &c : nw) if (c == '\\') c = '/';
        if (o.rfind("..", 0) == 0) continue;
        rep.push_back({"/" + o, "/" + nw});
    }
    std::sort(rep.begin(), rep.end(), [](const auto &a, const auto &b) { return a.first.size() > b.first.size(); });
    for (const auto &e : fs::directory_iterator(jd)) {
        if (!e.is_regular_file() || Ext(e.path()) != ".txt") continue;
        std::string txt = ReadFile(e.path()), out = txt;
        int n = 0;
        for (const auto &r : rep)
            for (size_t p = 0; (p = out.find(r.first, p)) != std::string::npos;) {
                char nx = p + r.first.size() < out.size() ? out[p + r.first.size()] : '\n';
                if (nx == '/' || nx == '\n' || nx == '\r' || nx == '\t' || nx == '"' || nx == '|') {
                    out.replace(p, r.first.size(), r.second);
                    p += r.second.size();
                    n++;
                } else p += r.first.size();
            }
        if (n) plan.edits.push_back({e.path(), txt, out, n});
    }
}

static fs::path FindSdRoot(const fs::path &root) {
    for (fs::path p = root; !p.empty(); p = p.parent_path()) {
        if (fs::is_directory(p / "JoyLauncher") || fs::is_directory(p / "switch")) return p;
        if (p == p.parent_path()) break;
    }
    return {};
}

static Plan MakePlan(const fs::path &root) {
    Plan plan;
    plan.root = fs::absolute(root).lexically_normal();
    Collect(plan);
    if (plan.renames.empty()) return plan;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(plan.root, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file()) continue;
        std::string e = Ext(it->path()), n = Lower(U8(it->path().filename()));
        if (n == "gamelist.xml" || n == "metadata.pegasus.txt" || e == ".m3u" || e == ".cue") PlanText(plan, it->path());
    }
    fs::path sd = FindSdRoot(plan.root);
    if (!sd.empty()) PlanJoyData(plan, sd);
    return plan;
}

// ---------------------------------------------------------------- 출력·적용·되돌리기
static std::string Rel(const Plan &plan, const fs::path &p) { return U8(p.lexically_relative(plan.root)); }

static void Show(const Plan &plan) {
    printf("\n폴더: %s\n", U8(plan.root).c_str());
    if (plan.renames.empty()) { printf("한글 이름 파일·폴더 없음 — 바꿀 것이 없습니다.\n"); return; }
    printf("\n[이름 바꾸기 %d개]\n", (int)plan.renames.size());
    for (const auto &r : plan.renames)
        printf("  %s%s\n      -> %s\n", r.dir ? "(폴더) " : "", Rel(plan, r.from).c_str(), U8(r.to.filename()).c_str());
    printf("\n[경로 고치기 %d개 파일]\n", (int)plan.edits.size());
    for (const auto &e : plan.edits) printf("  %s  (%d곳)\n", U8(e.file).c_str(), e.changes);
    for (const auto &w : plan.warnings) printf("  주의: %s\n", w.c_str());
    printf("\n게임 표시 이름(목록 파일의 <name>·game:)은 한글 그대로 둡니다.\n");
}

static fs::path TextPathAfter(const Plan &plan, const fs::path &f) {
    std::string s = U8(f), best, bestNew;
    for (const auto &kv : plan.pathMap)
        if (s.rfind(kv.first + "/", 0) == 0 || s.rfind(kv.first + "\\", 0) == 0)
            if (kv.first.size() > best.size()) { best = kv.first; bestNew = kv.second; }
    return best.empty() ? f : P(bestNew + s.substr(best.size()));
}

static int Apply(const Plan &plan) {
    char stamp[32];
    time_t now = time(nullptr);
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", localtime(&now));
    fs::path log = plan.root / P(std::string("joyromname_undo_") + stamp + ".txt");
    fs::path bak = plan.root / P(std::string("joyromname_backup_") + stamp);
    std::ofstream L(log, std::ios::binary);
    L << "# JoyRomName 되돌리기 기록 " << kVersion << "\n";
    // 1) 목록 파일: 원본 백업 후 새 내용 (이름 바꾸기 전에 쓰고, 기록에는 바꾼 뒤 위치를 남긴다)
    int i = 0;
    for (const auto &e : plan.edits) {
        fs::create_directories(bak);
        fs::path b = bak / P(std::to_string(i++) + ".bak");
        WriteFile(b, e.before);
        if (!WriteFile(e.file, e.after)) { fprintf(stderr, "쓰기 실패: %s\n", U8(e.file).c_str()); return 1; }
        L << "T\t" << U8(TextPathAfter(plan, e.file)) << "\t" << U8(b) << "\n";
    }
    // 2) 이름 바꾸기 (깊은 것부터)
    int ok = 0;
    for (const auto &r : plan.renames) {
        std::error_code ec;
        fs::rename(r.from, r.to, ec);
        if (ec) { fprintf(stderr, "이름 바꾸기 실패: %s (%s)\n", U8(r.from).c_str(), ec.message().c_str()); continue; }
        L << "R\t" << U8(r.from) << "\t" << U8(r.to) << "\n";
        ok++;
    }
    L.flush();
    // 조이런처 목록 캐시는 지워서 다시 읽게 함
    fs::path sd = FindSdRoot(plan.root);
    if (!sd.empty()) {
        std::error_code ec;
        fs::path cache = sd / "JoyLauncher" / "library.cache";
        if (fs::exists(cache)) { fs::rename(cache, bak / "library.cache", ec); if (!ec) L << "C\t" << U8(cache) << "\t" << U8(bak / "library.cache") << "\n"; }
    }
    printf("\n완료: 이름 %d/%d개, 목록 파일 %d개\n되돌리기: joyromname --undo \"%s\"\n", ok, (int)plan.renames.size(), (int)plan.edits.size(), U8(log).c_str());
    return ok == (int)plan.renames.size() ? 0 : 2;
}

static int Undo(const fs::path &log) {
    std::ifstream in(log, std::ios::binary);
    if (!in) { fprintf(stderr, "기록 파일을 열 수 없습니다: %s\n", U8(log).c_str()); return 1; }
    std::vector<std::vector<std::string>> rows;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        std::stringstream ss(line);
        std::string x;
        while (std::getline(ss, x, '\t')) f.push_back(x);
        if (f.size() == 3) rows.push_back(f);
    }
    int bad = 0;
    // 이름은 거꾸로(얕은 것부터) 되돌린 뒤 목록 파일·캐시를 되돌린다
    for (auto it = rows.rbegin(); it != rows.rend(); ++it)
        if ((*it)[0] == "R") {
            std::error_code ec;
            fs::rename(P((*it)[2]), P((*it)[1]), ec);
            if (ec) { bad++; fprintf(stderr, "실패: %s\n", (*it)[2].c_str()); }
        }
    for (const auto &r : rows) {
        if (r[0] == "T") {
            // 기록의 위치는 바꾼 뒤 기준 → 이름을 되돌렸으니 원래 위치를 찾아 쓴다
            fs::path target = P(r[1]);
            for (const auto &q : rows)
                if (q[0] == "R" && (r[1].rfind(q[2] + "/", 0) == 0 || r[1].rfind(q[2] + "\\", 0) == 0)) target = P(q[1] + r[1].substr(q[2].size()));
            if (!WriteFile(target, ReadFile(P(r[2])))) { bad++; fprintf(stderr, "실패: %s\n", U8(target).c_str()); }
        } else if (r[0] == "C") {
            std::error_code ec;
            fs::rename(P(r[2]), P(r[1]), ec);
        }
    }
    printf("되돌리기 %s (실패 %d)\n", bad ? "일부 완료" : "완료", bad);
    return bad ? 2 : 0;
}

static int Run(const std::vector<std::string> &args, bool dropped) {
    printf("JoyRomName %s — 조이런처 롬 이름 정리 (한글 이름 -> 로마자, 목록 파일 경로 함께 수정)\n", kVersion);
    if (args.size() >= 2 && args[0] == "--undo") return Undo(P(args[1]));
    if (args.empty() || args[0] == "-h" || args[0] == "--help") {
        printf("\n사용: joyromname <롬 폴더 또는 SD 최상위> [--apply]\n      joyromname --undo <joyromname_undo_*.txt>\n");
#ifdef _WIN32
        printf("\n윈도우: 폴더를 JoyRomName.exe 위에 끌어 놓으세요.\n");
#endif
        return 0;
    }
    fs::path root = P(args[0]);
    if (!fs::is_directory(root)) { fprintf(stderr, "폴더가 아닙니다: %s\n", args[0].c_str()); return 1; }
    bool apply = std::find(args.begin(), args.end(), "--apply") != args.end();
    Plan plan = MakePlan(root);
    Show(plan);
    if (plan.renames.empty()) return 0;
    if (!apply && dropped) {
        printf("\n적용할까요? 바꾸기 전 목록 파일은 백업되고 되돌리기 기록이 남습니다. [y/N] ");
        fflush(stdout);
        std::string a;
        std::getline(std::cin, a);
        apply = a == "y" || a == "Y";
    }
    if (!apply) { printf("\n미리보기만 했습니다. 적용: --apply\n"); return 0; }
    return Apply(plan);
}

#ifdef _WIN32
static std::string W2U(const wchar_t *w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    return s;
}
int wmain(int argc, wchar_t **argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    std::vector<std::string> args;
    for (int i = 1; i < argc; i++) args.push_back(W2U(argv[i]));
    bool dropped = args.size() == 1 && args[0] != "--help" && args[0] != "-h";
    int r = Run(args, dropped);
    if (dropped || args.empty()) {  // 탐색기에서 실행: 창이 바로 닫히지 않게
        printf("\nEnter 를 누르면 닫힙니다.");
        fflush(stdout);
        std::string x;
        std::getline(std::cin, x);
    }
    return r;
}
#else
int main(int argc, char **argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    return Run(args, false);
}
#endif
