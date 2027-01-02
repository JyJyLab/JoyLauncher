// 롬 폴더가 바뀌었는지 뒤에서 확인 (v2.0.0): 시작할 때 저장된 목록을 먼저 보여 주고, 폴더 확인(수 초)은 따로 도는 스레드에서 한다
#pragma once
#include <string>
#include <vector>

enum class LibWatch { None, Running, Same, Changed };
// expected = 저장된 목록의 폴더 서명. 앞서 돌던 확인은 멈추고 새로 시작
void LibWatchStart(const std::vector<std::string> &roots, const std::string &expected);
LibWatch LibWatchPoll();
int LibWatchMs();     // 확인에 걸린 시간 (끝난 뒤)
void LibWatchStop();  // 취소하고 스레드가 끝날 때까지 기다림. 상태는 None
// 확인이 돌고 있었으면 멈추고 true (스레드가 읽는 에뮬레이터 표를 고치기 전에). 고친 뒤 LibWatchResume 으로 같은 조건으로 다시 시작
bool LibWatchPause();
void LibWatchResume();
