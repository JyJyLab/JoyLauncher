// 게임 이름 검색
#include "textsearch.h"

#include <cstddef>
#include <cstdint>

namespace {

// 한글 초성 19개 호환 자모 표
constexpr char32_t kChoseong[19] = {
    0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142, 0x3143,
    0x3145, 0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E
};

// 잘못된 UTF-8 바이트는 건너뛰고 코드 포인트 배열로 디코딩
std::vector<char32_t> DecodeUtf8(const std::string &s) {
    std::vector<char32_t> out;
    out.reserve(s.size());
    const size_t n = s.size();
    size_t i = 0;

    while (i < n) {
        const uint8_t b0 = static_cast<uint8_t>(s[i]);
        if (b0 < 0x80) {
            out.push_back(b0);
            ++i;
            continue;
        }
        if (b0 >= 0xC2 && b0 <= 0xDF && i + 1 < n) {
            const uint8_t b1 = static_cast<uint8_t>(s[i + 1]);
            if ((b1 & 0xC0) == 0x80) {
                out.push_back((static_cast<char32_t>(b0 & 0x1F) << 6) | (b1 & 0x3F));
                i += 2;
                continue;
            }
        } else if (b0 >= 0xE0 && b0 <= 0xEF && i + 2 < n) {
            const uint8_t b1 = static_cast<uint8_t>(s[i + 1]);
            const uint8_t b2 = static_cast<uint8_t>(s[i + 2]);
            if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 &&
                !(b0 == 0xE0 && b1 < 0xA0) && !(b0 == 0xED && b1 > 0x9F)) {
                out.push_back((static_cast<char32_t>(b0 & 0x0F) << 12) |
                              (static_cast<char32_t>(b1 & 0x3F) << 6) | (b2 & 0x3F));
                i += 3;
                continue;
            }
        } else if (b0 >= 0xF0 && b0 <= 0xF4 && i + 3 < n) {
            const uint8_t b1 = static_cast<uint8_t>(s[i + 1]);
            const uint8_t b2 = static_cast<uint8_t>(s[i + 2]);
            const uint8_t b3 = static_cast<uint8_t>(s[i + 3]);
            if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80 &&
                !(b0 == 0xF0 && b1 < 0x90) && !(b0 == 0xF4 && b1 > 0x8F)) {
                out.push_back((static_cast<char32_t>(b0 & 0x07) << 18) |
                              (static_cast<char32_t>(b1 & 0x3F) << 12) |
                              (static_cast<char32_t>(b2 & 0x3F) << 6) | (b3 & 0x3F));
                i += 4;
                continue;
            }
        }
        ++i;
    }
    return out;
}

bool IsIgnoredChar(char32_t c) {
    // 장음 U+30FC 는 유지
    if (c == 0x30FC) return false;
    // ASCII 공백·제어·부호 제거 (영소문자·숫자만 유지)
    if (c < 0x80) {
        return !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z'));
    }
    // 공백·중점·대시/인용부호·CJK 부호(U+301C 포함)·카타카나 중점·전각 부호
    if (c == 0x00A0 || c == 0x00B7) return true;
    if (c >= 0x2000 && c <= 0x200F) return true;
    if (c >= 0x2010 && c <= 0x2027) return true;
    if (c >= 0x3000 && c <= 0x303F) return true;
    if (c == 0x30FB) return true;
    if (c >= 0xFF5F && c <= 0xFF65) return true;
    if (c >= 0xFFE0 && c <= 0xFFEE) return true;
    return false;
}

bool IsChoseongJamo(char32_t c) {
    for (char32_t j : kChoseong) {
        if (c == j) return true;
    }
    return false;
}

bool CharMatch(char32_t titleChar, char32_t queryChar) {
    if (titleChar == queryChar) return true;
    if (IsChoseongJamo(queryChar) && titleChar >= 0xAC00 && titleChar <= 0xD7A3) {
        return kChoseong[(titleChar - 0xAC00) / 588] == queryChar;
    }
    return false;
}

bool ContainsToken(const std::vector<char32_t> &hay, const std::vector<char32_t> &tok) {
    if (tok.empty() || tok.size() > hay.size()) return false;
    const size_t limit = hay.size() - tok.size();
    for (size_t i = 0; i <= limit; ++i) {
        bool ok = true;
        for (size_t j = 0; j < tok.size(); ++j) {
            if (!CharMatch(hay[i + j], tok[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

bool IsAsciiSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

} // namespace

std::vector<char32_t> SearchKey(const std::string &utf8) {
    const std::vector<char32_t> raw = DecodeUtf8(utf8);
    std::vector<char32_t> out;
    out.reserve(raw.size());

    const size_t n = raw.size();
    for (size_t i = 0; i < n;) {
        char32_t c = raw[i];
        size_t adv = 1;

        // NFD 한글 자모(초성+중성[+종성])를 완성형 음절로 합성
        if (c >= 0x1100 && c <= 0x1112) {
            if (i + 1 < n && raw[i + 1] >= 0x1161 && raw[i + 1] <= 0x1175) {
                const char32_t l = c - 0x1100;
                const char32_t v = raw[i + 1] - 0x1161;
                char32_t t = 0;
                adv = 2;
                if (i + 2 < n && raw[i + 2] >= 0x11A8 && raw[i + 2] <= 0x11C2) {
                    t = raw[i + 2] - 0x11A7;
                    adv = 3;
                }
                c = 0xAC00 + (l * 21 + v) * 28 + t;
            } else {
                // 단독 조합 초성은 호환 자모로 변환
                c = kChoseong[c - 0x1100];
            }
        } else if (c >= 0xAC00 && c <= 0xD7A3 && ((c - 0xAC00) % 28 == 0) &&
                   i + 1 < n && raw[i + 1] >= 0x11A8 && raw[i + 1] <= 0x11C2) {
            c += (raw[i + 1] - 0x11A7);
            adv = 2;
        }
        i += adv;

        // 전각 ASCII -> 반각
        if (c >= 0xFF01 && c <= 0xFF5E) {
            c -= 0xFEE0;
        }
        // 영문 대문자 -> 소문자
        if (c >= 'A' && c <= 'Z') {
            c += ('a' - 'A');
        }
        // 카타카나 -> 히라가나 통일
        if (c >= 0x30A1 && c <= 0x30F6) {
            c -= 0x60;
        }

        if (!IsIgnoredChar(c)) {
            out.push_back(c);
        }
    }
    return out;
}

bool SearchMatch(const std::string &title, const std::string &query) {
    const std::vector<char32_t> titleKey = SearchKey(title);
    bool hasToken = false;

    // 공백(ASCII 공백 및 전각 공백 U+3000) 기준으로 낱말 분리
    const size_t n = query.size();
    size_t i = 0;
    while (i < n) {
        while (i < n) {
            if (IsAsciiSpace(query[i])) {
                ++i;
            } else if (i + 2 < n &&
                       static_cast<uint8_t>(query[i]) == 0xE3 &&
                       static_cast<uint8_t>(query[i + 1]) == 0x80 &&
                       static_cast<uint8_t>(query[i + 2]) == 0x80) {
                i += 3;
            } else {
                break;
            }
        }
        const size_t start = i;
        while (i < n) {
            if (IsAsciiSpace(query[i])) break;
            if (i + 2 < n &&
                static_cast<uint8_t>(query[i]) == 0xE3 &&
                static_cast<uint8_t>(query[i + 1]) == 0x80 &&
                static_cast<uint8_t>(query[i + 2]) == 0x80) {
                break;
            }
            ++i;
        }
        if (i == start) continue;

        const std::vector<char32_t> tok = SearchKey(query.substr(start, i - start));
        if (tok.empty()) continue;
        hasToken = true;

        if (!ContainsToken(titleKey, tok)) return false;
    }

    return hasToken;
}
