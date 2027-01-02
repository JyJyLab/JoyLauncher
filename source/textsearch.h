// 게임 이름 검색 (v2.0.0)
#pragma once
#include <string>
#include <vector>

// 비교용 글자열: UTF-8 을 코드 포인트로 풀고, 영문은 소문자로, 전각 영숫자는 반각으로, 공백과 문장 부호(ASCII 부호, ・·：～「」『』、。 등)는 뺀다
std::vector<char32_t> SearchKey(const std::string &utf8);
// 검색말을 공백으로 나눈 낱말이 모두 title 안에 있으면 true (순서 무관, 부분 일치).
// 낱말이 한글 초성(ㄱ~ㅎ 호환 자모)만으로 되어 있으면 제목의 한글 음절 초성과도 맞춰 본다 ("ㅅㅍㅁㄹㅇ" -> "슈퍼 마리오").
// 낱말에 초성과 다른 글자가 섞여 있으면 초성 자리만 초성 비교. 비교할 글자가 하나도 없는 검색말은 false
bool SearchMatch(const std::string &title, const std::string &query);
