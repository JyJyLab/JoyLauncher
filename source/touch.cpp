// 터치 손짓: 누르기 · 길게 누르기 · 밀어 넘기기(손을 떼면 미끄러지다 멈춤) · 엇갈린 방향으로 밀기
#include "touch.h"

#include <algorithm>
#include <cmath>

namespace {
const float kSlop = 16;           // 이만큼 움직이기 전까지는 누르기로 봄
const float kFlick = 110;         // 엇갈린 방향으로 이만큼 밀면 이전·다음
const Uint32 kLongMs = 550;
const float kFriction = 325;      // 미끄러짐이 줄어드는 시간 (ms)
const float kMinVel = 0.06f;      // 이보다 느리면(점/ms) 멈춤
const float kMaxVel = 6.0f;
const int kGrow = 12;             // 도움말 버튼은 작아서 둘레까지 눌리게

struct Zone { bool item; int id; SDL_Rect rc; };
std::vector<Zone> gZones;
TouchList gList;
bool gHaveList = false;
bool gLayer = false, gOutside = true;
SDL_Rect gPanel = {0, 0, 0, 0};
std::vector<TouchAction> gOut;

enum class St { Idle, Pressed, Drag, Cross, Dead };  // Dead: 손을 뗄 때까지 아무 일도 안 함
St gSt = St::Idle;
SDL_FingerID gId = 0;
float gX0 = 0, gY0 = 0, gX = 0, gY = 0;
Uint32 gT0 = 0;
bool gCaught = false;             // 미끄러지는 목록을 눌러 멈춘 터치: 누르기로 치지 않음

// 넘기기
bool gScroll = false, gFling = false;
std::string gKey;
bool gCursor = false;             // 목록 대신 고른 줄을 움직이는 중 (TouchList::cursorRows)
float gPos = 0, gStart = 0, gVel = 0;  // 줄 단위 위치, 점/ms 속도
Uint32 gLastT = 0;
bool gHold = false;               // 넘긴 자리·누른 자리에 목록을 둠
std::string gHoldKey;
float gHoldPos = 0;
struct Sample { Uint32 t; float p; };
std::vector<Sample> gSamples;     // 최근 움직임 (속도 재기)

bool In(const SDL_Rect &r, float x, float y, int grow) {
    return x >= r.x - grow && x < r.x + r.w + grow && y >= r.y - grow && y < r.y + r.h + grow;
}
// 그 자리의 것. 나중에 그린 것(위에 있는 것)부터. 버튼은 정확히 맞은 것이 없으면 둘레까지
const Zone *Hit(float x, float y) {
    for (size_t i = gZones.size(); i-- > 0;)
        if (!gZones[i].item && In(gZones[i].rc, x, y, 0)) return &gZones[i];
    const Zone *best = nullptr;
    float bestD = 0;
    for (const Zone &z : gZones) {
        if (z.item || !In(z.rc, x, y, kGrow)) continue;
        float d = fabsf(x - (z.rc.x + z.rc.w / 2.0f)) - z.rc.w / 2.0f;
        if (!best || d < bestD) { best = &z; bestD = d; }
    }
    if (best) return best;
    for (size_t i = gZones.size(); i-- > 0;)
        if (gZones[i].item && In(gZones[i].rc, x, y, 0)) return &gZones[i];
    return nullptr;
}
int LastLine() { return gList.n > 0 ? (gList.n - 1) / std::max(1, gList.perLine) : 0; }
void Hold(float pos) {
    gHold = true;
    gHoldKey = gList.key;
    gHoldPos = pos;
}
void StopScroll() {
    if (gScroll && !gCursor && gHaveList && gList.key == gKey) Hold(std::max(0.0f, std::min(roundf(gPos), (float)LastLine())));
    gScroll = gFling = false;
    gSamples.clear();
}
// 넘긴 위치의 줄로 고른 칸을 옮김 (같은 열 그대로)
void Follow() {
    if (!gHaveList || !gList.sel || gList.n <= 0) return;
    int per = std::max(1, gList.perLine);
    int line = std::max(0, std::min((int)lroundf(gPos), LastLine()));
    int idx = std::min(line * per + std::max(0, *gList.sel) % per, gList.n - 1);
    if (gCursor) {  // 고른 줄이 보이는 범위를 벗어날 때만 그만큼 목록을 밈
        int rows = gList.cursorRows, top = (int)lroundf(gHoldPos) - rows / 2, t = top;
        t = std::max(line - rows + 1, std::min(t, line));
        t = std::max(0, std::min(t, std::max(0, LastLine() + 1 - rows)));
        gHoldPos = (float)(t + rows / 2);
    }
    if (idx == *gList.sel) return;
    TouchAction a{TouchAction::Select};
    a.index = idx;
    a.sel = gList.sel;
    gOut.push_back(a);
}
}  // namespace

void TouchFrameBegin() {
    gZones.clear();
    gHaveList = gLayer = false;
    gOutside = true;
}
void TouchLayer(const SDL_Rect &panel, bool outsideCloses) {
    gZones.clear();
    gHaveList = false;
    gLayer = true;
    gPanel = panel;
    gOutside = outsideCloses;
}
void TouchAddButton(int button, const SDL_Rect &rc) {
    if (button >= 0 && rc.w > 0 && rc.h > 0) gZones.push_back({false, button, rc});
}
void TouchAddItem(int index, const SDL_Rect &rc) {
    if (rc.w > 0 && rc.h > 0) gZones.push_back({true, index, rc});
}
void TouchSetList(const TouchList &l) {
    gList = l;
    gHaveList = l.linePx > 0 && l.n > 0;
}
bool TouchScrolling(const std::string &key, float &center) {
    if (!gScroll || gCursor || key != gKey) return false;
    center = gPos;
    return true;
}

bool TouchHeld(const std::string &key, float &center) {
    if (!gHold || (gScroll && !gCursor) || key != gHoldKey) return false;
    center = gHoldPos;
    return true;
}

void TouchDown(SDL_FingerID id, float x, float y, Uint32 now) {
    // 두 번째 손가락은 무시. 같은 손가락이 다시 눌렸거나, 그만둔 터치가 오래 남아 있으면 뗀 사건을 놓친 것
    if (gSt != St::Idle && id != gId && !(gSt == St::Dead && now - gT0 > 3000)) return;
    gCaught = gFling;
    StopScroll();
    gSt = St::Pressed;
    gId = id;
    gX0 = gX = x;
    gY0 = gY = y;
    gT0 = now;
}

void TouchMove(SDL_FingerID id, float x, float y, Uint32 now) {
    if (gSt == St::Idle || id != gId) return;
    gX = x;
    gY = y;
    float dx = x - gX0, dy = y - gY0;
    if (gSt == St::Pressed) {
        if (std::max(fabsf(dx), fabsf(dy)) < kSlop) return;
        bool alongX = fabsf(dx) > fabsf(dy);
        if (!gHaveList) { gSt = St::Dead; return; }
        if (alongX != gList.horizontal) { gSt = gList.main ? St::Cross : St::Dead; return; }
        gSt = St::Drag;
        gKey = gList.key;
        gCursor = gList.cursorRows > 0 && gList.sel;
        if (gCursor) {
            float c;
            Hold(TouchHeld(gList.key, c) ? c : gList.center);
            gStart = (float)(*gList.sel / std::max(1, gList.perLine));
        } else {
            gStart = gList.center;
        }
        gPos = gStart;
        gScroll = true;
        gFling = false;
        gSamples.clear();
        gX0 = x;  // 여기서부터 잼 (문턱만큼 튀지 않게)
        gY0 = y;
        dx = dy = 0;
    }
    if (gSt != St::Drag) return;
    if (!gHaveList || gList.key != gKey) { StopScroll(); gSt = St::Dead; return; }
    float d = gList.horizontal ? dx : dy;
    gPos = std::max(-0.45f, std::min(gStart + (gCursor ? d : -d) / gList.linePx, LastLine() + 0.45f));
    gSamples.push_back({now, gList.horizontal ? x : y});
    while (gSamples.size() > 2 && now - gSamples.front().t > 100) gSamples.erase(gSamples.begin());
    Follow();
}

void TouchUp(SDL_FingerID id, Uint32 now) {
    if (gSt == St::Idle || id != gId) return;
    St st = gSt;
    gSt = St::Idle;
    if (st == St::Drag) {
        gVel = 0;
        if (gSamples.size() >= 2 && now - gSamples.back().t < 60) {
            Uint32 dt = gSamples.back().t - gSamples.front().t;
            if (dt > 0) gVel = (gCursor ? 1 : -1) * (gSamples.back().p - gSamples.front().p) / dt;
        }
        gVel = std::max(-kMaxVel, std::min(gVel, kMaxVel));
        gFling = fabsf(gVel) > kMinVel * 3;
        gLastT = now;
        if (!gFling) StopScroll();
        return;
    }
    if (st == St::Cross) {
        float d = gList.horizontal ? gY - gY0 : gX - gX0;
        if (gHaveList && gList.main && fabsf(d) >= kFlick) {
            TouchAction a{TouchAction::Flick};
            a.dir = d < 0 ? 1 : -1;
            gOut.push_back(a);
        }
        return;
    }
    if (st != St::Pressed || gCaught) return;
    if (const Zone *z = Hit(gX0, gY0)) {
        TouchAction a{TouchAction::Button};
        if (z->item) {
            if (!gHaveList || !gList.sel) return;
            bool go = gList.tap == 0 || (gList.tap == 1 && *gList.sel == z->id);
            a.type = go ? TouchAction::Activate : TouchAction::Select;
            a.index = z->id;
            a.sel = gList.sel;
            float c;
            Hold(TouchHeld(gList.key, c) ? c : gList.center);
        } else {
            a.button = z->id;
        }
        gOut.push_back(a);
    } else if (gLayer && gOutside && !In(gPanel, gX0, gY0, 0)) {
        TouchAction a{TouchAction::Button};
        a.button = 1;
        gOut.push_back(a);
    }
}

void TouchCancel() {
    if (gSt != St::Idle) gSt = St::Dead;
    StopScroll();
    gHold = false;
}

void TouchReset() {
    TouchCancel();
    gSt = St::Idle;
    gOut.clear();
}

bool TouchBusy() { return gSt != St::Idle || gScroll; }

void TouchUpdate(Uint32 now) {
    if (gSt == St::Pressed && !gCaught && now - gT0 >= kLongMs && !gLayer) {
        gSt = St::Dead;
        const Zone *z = Hit(gX0, gY0);
        if (z && !z->item) return;  // 도움말 버튼 위에서는 길게 눌러도 아무 일 없음
        TouchAction a{TouchAction::LongPress};
        a.index = z ? z->id : -1;
        a.sel = gHaveList ? gList.sel : nullptr;
        float c;
        if (z && gHaveList) Hold(TouchHeld(gList.key, c) ? c : gList.center);
        gOut.push_back(a);
        return;
    }
    if (!gFling) return;
    if (!gHaveList || gList.key != gKey) { StopScroll(); return; }
    float dt = std::min((float)(now - gLastT), 50.0f);
    gLastT = now;
    gPos += gVel * dt / gList.linePx;
    gVel *= expf(-dt / kFriction);
    float last = (float)LastLine();
    bool end = gPos <= 0 || gPos >= last;
    gPos = std::max(0.0f, std::min(gPos, last));
    Follow();
    if (end || fabsf(gVel) < kMinVel) StopScroll();  // 가까운 줄에 맞춰 섬 (그리는 쪽이 부드럽게)
}

std::vector<TouchAction> TouchTake() {
    std::vector<TouchAction> v;
    v.swap(gOut);
    return v;
}
