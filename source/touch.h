// 터치 조작 (2.0.1): 목록을 손가락으로 밀어 넘기고, 눌러서 고르고 실행한다. 컨트롤러가 연결되어 있어도 늘 동작하며
// 화면 컨트롤러(overlay)와 별개다 — 화면 컨트롤러가 보이면 그 버튼 위의 터치만 그쪽이 먼저 가져간다.
//
// 그리는 쪽(main.cpp)이 프레임마다 누를 수 있는 자리(목록 칸·도움말의 버튼)를 알려 주고, 여기서 손짓을 알아내 할 일(TouchAction)로 바꾼다.
// 좌표는 모두 화면 좌표 (테마 캔버스, 기본 1280x720).
#pragma once
#include <SDL.h>

#include <string>
#include <vector>

// 밀어 넘길 수 있는 목록 하나 (그릴 때마다 알려 줌)
struct TouchList {
    std::string key;      // 목록 이름 (바뀌면 넘기던 것을 멈춤)
    bool horizontal = false;
    float linePx = 0;     // 한 줄(세로 목록) 또는 한 열(가로 목록)의 간격
    int perLine = 1;      // 한 줄에 든 칸 수
    int n = 0;
    float center = 0;     // 지금 화면 가운데에 온 줄 위치 (소수)
    int *sel = nullptr;   // 고른 칸 번호
    int tap = 1;          // 칸을 눌렀을 때: 0 바로 실행 / 1 고르기, 고른 것을 다시 누르면 실행 / 2 고르기만
    int cursorRows = 0;   // 0 = 밀면 목록이 움직임. 보이는 줄 수를 적으면 목록은 그대로 두고 고른 줄(선택 막대)이 손가락 방향으로 움직이며,
                          // 보이는 범위 끝에 닿았을 때만 목록이 한 줄씩 밀림 (게임 화면의 글자 목록)
    bool main = false;    // 카테고리·게임 화면의 목록 (길게 누르기·옆으로 밀기)
};

struct TouchAction {
    enum Type {
        Button,     // button 누름 (0 선택 · 1 취소 · 2 X · 3 Y …, A·B 바꾸기를 이미 반영한 뜻)
        Select,     // *sel = index
        Activate,   // *sel = index 로 고르고 실행 (A)
        LongPress,  // index 칸(-1 = 빈 곳)을 길게 누름
        Flick,      // 목록과 엇갈린 방향으로 밂: dir +1 = 다음, -1 = 이전
    } type;
    int button = -1;
    int index = -1;
    int dir = 0;
    int *sel = nullptr;
};

// ---- 그릴 때
void TouchFrameBegin();                    // 한 화면을 그리기 시작: 지난 자리를 비움
// 창이 화면을 덮음: 아래에 그린 자리를 모두 버림. outsideCloses: 창 밖을 누르면 취소(B)
void TouchLayer(const SDL_Rect &panel, bool outsideCloses = true);
void TouchAddButton(int button, const SDL_Rect &rc);
void TouchAddItem(int index, const SDL_Rect &rc);
void TouchSetList(const TouchList &l);
// 손가락으로 넘기는 중(또는 미끄러지는 중)이면 true + 화면 가운데에 와야 할 줄 위치
bool TouchScrolling(const std::string &key, float &center);
// 넘기기를 마쳤거나 칸을 눌러 고른 뒤: 목록을 그 자리에 둠 (고른 줄을 가운데로 옮기면 같은 자리를 다시 눌러 실행할 수 없음).
// 터치가 아닌 입력이 오면(TouchCancel) 풀림
bool TouchHeld(const std::string &key, float &center);

// ---- 입력 (한 손가락만 봄)
void TouchDown(SDL_FingerID id, float x, float y, Uint32 now);
void TouchMove(SDL_FingerID id, float x, float y, Uint32 now);
void TouchUp(SDL_FingerID id, Uint32 now);
void TouchCancel();                        // 누르던 것·넘기던 것을 그만둠 (다른 입력·앱 전환)
void TouchReset();                         // 처음 상태로 (앱 전환·입력 버리기: 손을 뗀 사건이 오지 않을 수 있음)
bool TouchBusy();                          // 누르고 있거나 미끄러지는 중
void TouchUpdate(Uint32 now);              // 프레임마다: 미끄러짐·길게 누르기
std::vector<TouchAction> TouchTake();      // 쌓인 할 일
