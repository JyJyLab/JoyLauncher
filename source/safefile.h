// 기록 파일을 끊겨도 깨지지 않게 쓰기 (v2.0.0): <파일>.tmp 에 다 쓴 뒤 <파일>.new 로 이름을 바꾸고, 원본을 지운 다음 .new 를 원본 이름으로.
// 어느 순간에 전원이 끊겨도 원본이나 .new 중 하나는 온전히 남는다. (스위치의 FAT 이름 바꾸기는 있는 파일을 덮어쓰지 못함)
#pragma once
#include <string>

// data 전체를 path 에 쓴다. 실패하면 false (원본은 그대로). 내용이 이미 같으면 쓰지 않고 true
bool SafeWrite(const std::string &path, const std::string &data);
// 파일 전체를 읽는다 (없거나 읽기 오류면 false)
bool ReadWhole(const std::string &path, std::string &out);
// dir 바로 아래에서 쓰다 끊긴 흔적을 정리한다: *.new = 완성본이므로 원본 자리로, *.tmp = 덜 쓴 것이므로 지움. 되살린 파일 수를 돌려줌.
// 아는 파일(.txt·.cache·.ini)의 흔적만 건드린다
int SafeRecover(const std::string &dir);
