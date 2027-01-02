// 게임 하나에 딸린 파일 찾기 (롬 삭제 #70 용, v2.0.0 에 main.cpp 에서 분리)
#pragma once
#include <string>
#include <vector>

// 롬 파일과 짝 파일(cue -> bin, m3u -> 디스크 …)을 out 에 더한다. 롬 폴더 안의 파일만
void CollectRomFiles(const std::string &file, int depth, std::vector<std::string> &out);
// 이 게임만 쓰는 그림·영상인지
bool OwnMedia(const std::string &media, const std::string &rom);
