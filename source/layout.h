// 테마 화면 구성 (layout.txt): 카테고리·게임 목록 화면을 요소(그림·글자·목록 등)의 모음으로 표현한다.
// 기본 구성(내장)을 먼저 읽고, 테마 폴더의 layout.txt 가 있으면 그 위에 덮어쓴다.
#pragma once
#include <map>
#include <string>
#include <vector>

struct LColor {
    std::string name;  // 색 이름 (text, dim, accent, selected, selection, bar, 또는 테마가 정한 이름). "" = 직접 값
    unsigned char r = 255, g = 255, b = 255, a = 255;
};

enum class ElemType { Rect, Image, Text, List, Preview, Media, Info, Battery, Pager, Reflect };

struct Elem {
    std::string name;
    // 확장 (v1.1): 조건부 표시 — visible_if 를 채운 결과가 비었거나 "0" 이면 숨김, hidden_if 는 반대
    std::string visibleIf, hiddenIf;
    // 목록 칸·줄 안 요소 ([화면.<목록>.<이름>]): rect 는 칸 기준. state 0 항상 / 1 선택된 칸만 / 2 선택 안 된 칸만
    std::vector<Elem> children;
    int state = 0;
    bool hasSelColor = false;  // 칸 안 글자: 선택된 칸에서 selected_color 사용
    ElemType type = ElemType::Rect;
    bool visible = true;
    int z = 20;
    int x = 0, y = 0, w = 0, h = 0;
    bool hasRect = false;
    int anchor = 0;  // 화면 폭이 1280 이 아닐 때 (v1.3.6 안드로이드): 0 scale(비례) / 1 left / 2 right / 3 center / 4 stretch / 5 fixed(그대로)
    LColor color;

    // text
    std::string text;      // {자리표} 포함 가능
    bool bold = false;
    int size = 22;
    int align = 0;         // 0 왼쪽 / 1 가운데 / 2 오른쪽
    int valign = 0;        // 0 위 / 1 가운데 / 2 아래 (h 가 있을 때)
    bool wrap = false;     // 여러 줄 (w 폭으로 줄바꿈, h 높이로 자름)
    bool scroll = true;    // 넘치면 흐르게
    bool logo = false;     // 카테고리 로고가 있으면 글자 대신 로고
    int lx = 0, ly = 0, lw = 0, lh = 0;

    // image
    std::string file;      // 테마 폴더 기준 파일
    std::string source;    // background / logo / icon / boxart / screenshot
    std::string folder;    // source=icon 일 때 찾을 폴더 (기본 icons)
    std::string fallback;  // source 그림이 없을 때 쓸 파일
    int fit = 0;           // 0 contain / 1 cover / 2 stretch
    int alpha = 255;
    int dim = -1;          // 그림 위에 덮는 검은 막 0~255 (-1: 배경은 theme.txt 의 dim, 그 밖은 0)
    bool hasTint = false;  // 그림에 색 입히기 (흰 로고를 다른 색으로 등)
    LColor tint;
    int motion = 0;        // 그림이 바뀔 때 (v2.0.1): 0 none / 1 left / 2 right / 3 up / 4 down 쪽 화면 밖으로 숨었다가 새 그림으로 나옴
    int motionMs = 320;    // 숨는 시간 = 나오는 시간

    // reflect (v2.0.1): rect = 바닥 자리, 윗변 = 거울선. 먼저 그린(z 가 낮은) 화면을 뒤집어 비춤. 진하기 = alpha
    int blur = 2;          // 0 또렷 ~ 3 가장 흐림

    // list
    int style = 0;         // 0 text / 1 grid / 2 carousel
    // 캐러셀 (v1.1): 가운데가 선택, 양옆으로 작아지고 흐려짐
    int direction = 0;     // 0 가로 / 1 세로
    int edgeFit = 0;       // edge: 0 align(칸 간격 그대로, 이동 방향 끝에 여백 두고 붙임) / 1 shrink(간격 줄여 보이는 칸 다 들어옴)
    bool noEdgeFade = false;  // edge_fade = off: 런처 옵션과 관계없이 가장자리 흐림 안 함 (테마 제작자가 강제)
    int edgeMargin = 32;   // edge: 양 끝 칸(확대 포함)과 자리 끝 사이 여백 — 칸 사이 거리를 줄여 맞춤
    int scrollMode = -1;   // -1 안 정함(캐러셀 = center, 격자 = 쪽 넘김) / 0 center(선택 늘 가운데) / 1 edge(끝에 닿으면 밀림, v1.5.2)
    int visibleItems = 5;
    float centerScale = 1.3f, sideScale = 0.8f;
    int sideAlpha = 160;
    int spacing = 0;       // 칸 중심 사이 거리 (0 = 칸 크기 + gap)
    int itemW = 0, itemH = 0;  // 칸 크기 (0 = 자리에서 계산)
    int animMs = -1;       // 움직임 시간 (-1 = [theme] anim_ms)
    int ease = -1;         // 움직임 곡선: -1 = [theme] anim_ease / 0 smooth(감속) / 1 spring(살짝 튕김) (v1.6.3)
    float rowH = 42;       // 줄 높이 (소수 가능: 줄무늬 그림에 맞출 때)
    int columns = 1, rows = 0;  // rows 0 = 높이에서 계산
    int gapX = 0, gapY = 0;
    int flow = 0;          // grid: 0 rows(가로로 채우고 위아래로 넘김) / 1 columns(세로로 채우고 옆으로 넘김, peek = 오른쪽 엿보기, v2.0.1)
    int imageFit = 0;      // grid·carousel 칸 그림: 0 contain / 1 cover(칸을 가득, 넘치면 자름, v2.0.1)
    float peek = 0;        // grid: 맨 아랫줄을 이 비율만큼 더 보여 줌 (커서는 안 감, v1.5.2)
    LColor selColor;       // 선택된 항목 글자
    LColor selection;      // 선택 막대 (또는 selector 그림이 없을 때 칸 바탕)
    int textX = 12, textY = -1;  // 줄 안 글자 위치 (-1: 세로 가운데)
    bool count = false;    // 카테고리 목록: 게임 수 표시
    LColor countColor;
    int countSize = 22;
    int countX = 18, countY = -1;
    // 스크롤바 (v1.3.4): 목록 오른쪽(캐러셀은 아래·오른쪽)에 지금 위치 표시
    int scrollbar = 0;     // 0 auto(넘칠 때만) / 1 on(항상) / 2 off
    LColor sbColor;        // 손잡이 색 (바탕은 같은 색 25%)
    int sbW = 4;           // 굵기
    int sbX = 0, sbY = 0;  // 기본 자리에서 옮기기
    std::string card;      // grid: 칸 바탕 그림
    bool hasCardColor = false;  // grid: 칸 바탕색 (그림 없이 색만 깔 때)
    LColor cardColor;
    std::string selector;  // 선택 표시 그림 (칸 위에 덮음. text 목록에서는 막대 대신)
    int cardGrow = 0, selectorGrow = 0;
    // 칸 그림자 (v1.6.3, better-ui «테두리 대신 그림자로 높이»): 겹친 투명 그림자 2단, 선택 칸은 더 높이 뜸. 칸 안쪽은 비움(반투명 카드가 어두워지지 않게)
    bool shadow = false;
    int shadowRadius = 12;
    int shadowInX = 0, shadowInY = 0;  // 칸 가장자리에서 그림자 모양까지 안쪽 거리 (그림 둘레 여백만큼)
    float selScale = 1.0f; // grid: 선택된 칸 확대
    std::string image;     // grid 칸 그림: icon / boxart / logo / screenshot / none ("" = 화면에 맞게)
    int pad[4] = {0, 0, 0, 0};  // grid 칸 안쪽 여백 (왼, 위, 오른, 아래)
    int label = 0;         // grid 이름표: 0 auto(그림 없을 때만) / 1 on / 2 off
    int labelH = 36;

    // info / media
    LColor titleColor;
    int titleSize = 27, descSize = 20;
    bool overlay = true;   // media: 화면 사진 위에 박스 사진 겹치기
};

struct Screen {
    std::vector<Elem> elems;  // z 순
    const Elem *Find(const std::string &name) const;
    const Elem *List() const;  // 화면의 목록 요소 (없으면 nullptr)
};

struct Layout {
    Screen categories, games;
    std::map<std::string, LColor> colors;  // 테마가 정한 색
    std::string font, fontBold;            // 테마 폴더 기준 글꼴 파일
    std::map<std::string, std::string> names;  // [names]: 카테고리·롬 폴더 이름(소문자) -> 화면에 보일 이름
    bool hasClear = false;
    LColor clear;                          // 바탕색
    std::map<std::string, std::string> strings, stringsEn;  // [strings] / [strings.en]: 화면 문구 바꾸기 (원래 한국어 문구 또는 hint.* 키 -> 바꿀 말)
    std::string minVersion;
    // 화면 효과 (v1.1, 0 = 없음): 선택·스크롤 움직임, 배경 바뀜, 화면 전환
    int menuRadius = -1, menuBorderW = -1;  // [theme] menu_radius·menu_border_width: 메뉴 창 모서리·테두리 (-1 = 기본, v1.3)
    bool autoFit = true;       // [theme] auto_fit = off: 화면비가 달라도 1280x720 그대로 (위아래·좌우 띠)
    bool elemCustom = false;   // layout.txt 가 요소를 하나라도 바꿨는지 (아니면 정사각 화면에서 내장 1:1 구성을 씀)
    int canvasW = 0, canvasH = 0;  // [theme] canvas = 720x720: 화면 좌표 크기 (0 = 1280x720, 안드로이드판 v1.4)
    bool buttonIcons = true;  // [theme] button_icons: 도움말의 [A]·[B]… 를 버튼 그림으로 (off = 글자 그대로)
    int animMs = 0, bgFadeMs = 0, transition = 0, transitionMs = 220;  // transition: 0 none / 1 fade / 2 slide / 3 rise(8px 올라오며 나타남, v1.6.3)                 // [theme] requires = 최소 Joy Launcher 버전
    int ease = 0;              // [theme] anim_ease: 0 smooth / 1 spring (v1.6.3)
    int imgOutline = 0;        // [theme] image_outline = off / black / white: 박스아트·화면 그림 둘레 1px 10% 선 (v1.6.3)
    bool contrast = true;      // [theme] contrast = auto(기본)/off: 목록 글자가 선택 막대·칸 바탕색과 대비 4.5:1 미만이면 밝기 보정 (v1.6.3)
    bool custom = false;                   // 테마의 layout.txt 를 읽었는지
    std::vector<std::string> problems;     // 읽으면서 생긴 문제 ("줄 번호: 내용")
};

// 내장 기본 구성 (square: 정사각 화면용 720x720 구성)
void LayoutDefault(Layout &l, bool square = false);
// 1280 폭 기준 구성을 폭 w 에 맞춘다 (가로 좌표 비례, anchor, 격자 열 수). w == 1280 이면 그대로
void LayoutFitWidth(Layout &l, int w);
// 기본 구성 위에 path 의 layout.txt 를 덮어쓴다. 파일이 없으면 false (기본 그대로)
bool LayoutLoad(Layout &l, const std::string &path, bool square = false);
// 기본 구성 위에 글(layout.txt 내용)을 덮어쓴다 (테마 빌더 미리보기용)
void LayoutLoadText(Layout &l, const std::string &text, bool square = false);
// 내장 기본 구성의 원문 (설명서·시험용)
const char *LayoutDefaultText();
// 화면비(가로/세로)에 맞는 구성 읽기 (v1.3.6, 안드로이드):
//   정사각(0.8~1.25): base/layout_1x1.txt → 없으면 요소를 바꾸지 않은 테마는 내장 1:1 구성, 아니면 1280x720 그대로
//   가로형(1.25 이상): layout.txt 를 폭 720×화면비(900~1600)에 맞춤 (auto_fit = off 나 canvas 가 있으면 그대로)
//   4:3 근처(1.25~1.45): base/layout_4x3.txt 가 있으면 그것 (960x720 기준, v1.7)
//   세로형: base/layout_9x16.txt 가 있으면 그것 (720x1280 기준, 높이 맞춤, v1.7), 없으면 1280x720 그대로
// base: 테마 폴더 ("" = 테마 없음). l.canvasW/H 를 채움 (0 = 1280x720). file: 읽은 파일 이름 ("" = 없음)
void LayoutLoadFit(Layout &l, const std::string &base, float aspect, std::string &file);
// 같은 일을 파일 대신 글로 (테마 빌더): mainText = layout.txt 글, sqText = layout_1x1.txt 글 (nullptr = 파일 없음)
//   (v1.7) text4x3 = layout_4x3.txt 글 (화면비 1.25~1.45 에서 layout.txt 대신), text9x16 = layout_9x16.txt 글 (세로)
void LayoutLoadFitText(Layout &l, const std::string *mainText, const std::string *sqText, float aspect, std::string &file,
                       const std::string *text4x3 = nullptr, const std::string *text9x16 = nullptr);
// 세로 구성(720x1280 기준)을 높이 h 에 맞춘다 (세로 좌표 비례, 목록 줄·격자 행 수)
void LayoutFitHeight(Layout &l, int h);
// LayoutFitKey 값 판별: 세로 / 4:3 근처
bool LayoutFitPortrait(int key);
bool LayoutFit4x3(int key);
// 화면비가 바뀌어 다시 읽어야 하는지 비교용: -1 정사각 / -1100~-1700 세로형(-높이, v1.7) / 그 밖 = 캔버스 폭
int LayoutFitKey(float aspect);
