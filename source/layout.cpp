#include "layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>

// 내장 기본 구성: 테마가 없을 때(그리고 layout.txt 가 없는 테마)의 화면 그대로.
// 화면 크기는 1280x720, rect = 왼쪽, 위, 폭, 높이.
static const char *kDefault = R"LAYOUT(
[categories.background]
type=image
source=background
rect=0,0,1280,720
fit=cover
z=0

[categories.topbar]
type=rect
rect=0,0,1280,76
color=bar
z=10

[categories.bottombar]
type=rect
rect=0,668,1280,52
color=bar
z=10

[categories.list]
type=list
style=text
rect=28,92,720,546
row_height=42
size=27
color=dim
selected_color=text
selection=selection
text_offset=12,8
count=on
count_color=dim
count_size=22
count_offset=18,12
z=30

[categories.preview]
type=preview
rect=800,96,440,510
columns=2
rows=2
gap=10,10
z=30

[categories.title]
type=text
text={app}
font=bold
size=34
color=accent
rect=320,18,640,0
align=center
z=50

[categories.applet]
type=text
text={applet}
size=22
color=#eb3c3c
rect=100,26,0,0
z=50

[categories.battery]
type=battery
rect=1056,28,200,20
color=text
z=50

[categories.hint]
type=text
text={hint}
size=22
color=text
rect=640,680,0,0
align=center
scroll=off
z=50

[games.background]
type=image
source=background
rect=0,0,1280,720
fit=cover
z=0

[games.topbar]
type=rect
rect=0,0,1280,76
color=bar
z=10

[games.bottombar]
type=rect
rect=0,668,1280,52
color=bar
z=10

[games.list]
type=list
style=text
rect=28,92,720,546
row_height=42
size=27
color=dim
selected_color=text
selection=selection
text_offset=12,8
z=30

[games.media]
type=media
rect=800,92,440,300
z=30

[games.info]
type=info
rect=800,404,440,256
color=dim
title_color=text
title_size=27
size=22
desc_size=20
z=30

[games.title]
type=text
text={category}
logo=on
logo_rect=420,8,440,60
font=bold
size=34
color=accent
rect=320,18,640,0
align=center
z=50

[games.applet]
type=text
text={applet}
size=22
color=#eb3c3c
rect=100,26,0,0
z=50

[games.prev]
type=text
text=◀ L
size=22
color=dim
rect=30,26,0,0
z=50

[games.battery]
type=battery
rect=1056,28,200,20
color=text
z=50

[games.pager]
type=pager
size=22
color=dim
z=51

[games.view]
type=text
text=[ZL/ZR] {view_label}
hidden_if=applet
size=22
color=accent
rect=150,26,0,0
z=50

[games.counter]
type=text
text={index} / {count}
size=22
color=dim
rect=40,680,0,0
z=50

[games.hint]
type=text
text={hint}
size=22
color=text
rect=640,680,0,0
align=center
scroll=off
z=50
)LAYOUT";

// 정사각 화면(가로/세로 0.8~1.25)용 내장 구성: 720x720. 요소 이름은 kDefault 와 같다
static const char *kDefaultSquare = R"LAYOUT(
[categories.background]
type=image
source=background
rect=0,0,720,720
fit=cover
z=0

[categories.topbar]
type=rect
rect=0,0,720,64
color=bar
z=10

[categories.bottombar]
type=rect
rect=0,672,720,48
color=bar
z=10

[categories.list]
type=list
style=text
rect=24,76,672,336
row_height=42
size=26
color=dim
selected_color=text
selection=selection
text_offset=12,8
count=on
count_color=dim
count_size=21
count_offset=18,12
z=30

[categories.preview]
type=preview
rect=24,424,672,236
columns=4
rows=1
gap=10,10
z=30

[categories.title]
type=text
text={app}
font=bold
size=30
color=accent
rect=160,14,400,0
align=center
z=50

[categories.applet]
type=text
text={applet}
size=20
color=#eb3c3c
rect=24,22,0,0
z=50

[categories.battery]
type=battery
rect=576,22,120,20
color=text
z=50

[categories.hint]
type=text
text={hint}
size=18
color=text
rect=360,684,0,0
align=center
scroll=off
z=50

[games.background]
type=image
source=background
rect=0,0,720,720
fit=cover
z=0

[games.topbar]
type=rect
rect=0,0,720,72
color=bar
z=10

[games.bottombar]
type=rect
rect=0,672,720,48
color=bar
z=10

[games.list]
type=list
style=text
rect=24,84,672,294
row_height=42
size=25
color=dim
selected_color=text
selection=selection
text_offset=12,8
z=30

[games.media]
type=media
rect=24,384,330,276
z=30

[games.info]
type=info
rect=370,384,326,276
color=dim
title_color=text
title_size=24
size=19
desc_size=17
z=30

[games.title]
type=text
text={category}
logo=on
logo_rect=220,4,280,38
font=bold
size=26
color=accent
rect=160,6,400,0
align=center
z=50

[games.applet]
type=text
text={applet}
size=16
color=#eb3c3c
rect=200,46,0,0
z=50

[games.prev]
type=text
text=◀ L
size=16
color=dim
rect=24,46,0,0
z=50

[games.battery]
type=battery
rect=576,14,120,20
color=text
z=50

[games.pager]
type=pager
size=16
color=dim
rect=548,46,148,0
z=51

[games.view]
type=text
text=[ZL/ZR] {view_label}
hidden_if=applet
size=16
color=accent
rect=90,46,0,0
z=50

[games.counter]
type=text
text={index} / {count}
size=17
color=dim
rect=24,684,0,0
z=50

[games.hint]
type=text
text={hint}
size=16
color=text
rect=390,686,0,0
align=center
scroll=off
z=50
)LAYOUT";

const char *LayoutDefaultText() { return kDefault; }

const Elem *Screen::Find(const std::string &name) const {
    for (const auto &e : elems)
        if (e.name == name) return &e;
    return nullptr;
}

const Elem *Screen::List() const {
    for (const auto &e : elems)
        if (e.type == ElemType::List && e.visible) return &e;
    return nullptr;
}

namespace {

std::string Lower(std::string s) {
    for (auto &c : s)
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    return s;
}

std::string Trim(const std::string &s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool ParseInt(const std::string &s, int &out) {
    std::string t = Trim(s);
    if (t.empty()) return false;
    char *end = nullptr;
    long v = strtol(t.c_str(), &end, 10);
    if (*end) return false;
    out = (int)std::max(-100000L, std::min(100000L, v));
    return true;
}

// "a,b,c" -> 정수들. 개수가 n 이 아니면 false
bool ParseInts(const std::string &s, int *out, int n) {
    std::stringstream ss(s);
    std::string part;
    int i = 0;
    while (std::getline(ss, part, ',')) {
        if (i >= n || !ParseInt(part, out[i])) return false;
        i++;
    }
    return i == n;
}

bool ParseBool(const std::string &s, bool &out) {
    std::string t = Lower(Trim(s));
    if (t == "on" || t == "true" || t == "yes" || t == "1") { out = true; return true; }
    if (t == "off" || t == "false" || t == "no" || t == "0") { out = false; return true; }
    return false;
}

int Hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// #rgb, #rrggbb, #rrggbbaa, "r,g,b[,a]", 또는 색 이름
bool ParseColor(const std::string &s, LColor &out) {
    std::string t = Trim(s);
    if (t.empty()) return false;
    if (t[0] == '#') {
        std::string h = t.substr(1);
        for (char c : h)
            if (Hex(c) < 0) return false;
        int v[4] = {0, 0, 0, 255};
        if (h.size() == 3) {
            for (int i = 0; i < 3; i++) v[i] = Hex(h[i]) * 17;
        } else if (h.size() == 6 || h.size() == 8) {
            for (size_t i = 0; i < h.size() / 2; i++) v[i] = Hex(h[i * 2]) * 16 + Hex(h[i * 2 + 1]);
        } else {
            return false;
        }
        out.name.clear();
        out.r = v[0]; out.g = v[1]; out.b = v[2]; out.a = v[3];
        return true;
    }
    if (t.find(',') != std::string::npos) {
        int v[4] = {0, 0, 0, 255};
        if (!ParseInts(t, v, 4) && !ParseInts(t, v, 3)) return false;
        for (int &x : v) x = std::max(0, std::min(255, x));
        out.name.clear();
        out.r = v[0]; out.g = v[1]; out.b = v[2]; out.a = v[3];
        return true;
    }
    for (char c : t)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    out.name = Lower(t);
    return true;
}

bool ParseChoice(const std::string &s, std::initializer_list<const char *> names, int &out) {
    std::string t = Lower(Trim(s));
    int i = 0;
    for (const char *n : names) {
        if (t == n) { out = i; return true; }
        i++;
    }
    return false;
}

Elem NewElem(const std::string &name) {
    Elem e;
    e.name = name;
    e.color.name = "text";
    e.selColor.name = "text";
    e.selection.name = "selection";
    e.countColor.name = "dim";
    e.sbColor.name = "scrollbar";  // 테마에 color.scrollbar 가 없으면 dim 색
    e.titleColor.name = "text";
    return e;
}

// 요소 속성 하나. 모르는 키·잘못된 값이면 false (why 에 이유)
bool SetProp(Elem &e, const std::string &key, const std::string &val, bool isNew, std::string &why) {
    auto bad = [&](const char *msg) { why = msg; return false; };
    int v4[4];
    bool b;
    if (key == "type") {
        int t;
        if (!ParseChoice(val, {"rect", "image", "text", "list", "preview", "media", "info", "battery", "pager", "reflect"}, t))
            return bad("type: rect / image / text / list / preview / media / info / battery / pager / reflect");
        e.type = (ElemType)t;
        if (isNew && (e.type == ElemType::List || e.type == ElemType::Info || e.type == ElemType::Pager)) e.color.name = "dim";
        if (isNew && e.type == ElemType::Reflect) e.alpha = 80;
        if (isNew && e.type == ElemType::Image) e.align = e.valign = 1;  // 그림은 칸 가운데가 기본
        return true;
    }
    if (key == "anchor") return ParseChoice(val, {"scale", "left", "right", "center", "stretch", "fixed"}, e.anchor) || bad("scale / left / right / center / stretch / fixed");
    if (key == "visible") { if (!ParseBool(val, b)) return bad("on / off"); e.visible = b; return true; }
    if (key == "visible_if") { e.visibleIf = val; return true; }
    if (key == "hidden_if") { e.hiddenIf = val; return true; }
    if (key == "state") return ParseChoice(val, {"all", "selected", "normal"}, e.state) || bad("all / selected / normal");
    if (key == "z") return ParseInt(val, e.z) || bad("number");
    if (key == "rect") {
        if (!ParseInts(val, v4, 4)) return bad("rect = x,y,w,h");
        e.x = v4[0]; e.y = v4[1]; e.w = v4[2]; e.h = v4[3]; e.hasRect = true;
        return true;
    }
    if (key == "x") { e.hasRect = true; return ParseInt(val, e.x) || bad("number"); }
    if (key == "y") { e.hasRect = true; return ParseInt(val, e.y) || bad("number"); }
    if (key == "w") { e.hasRect = true; return ParseInt(val, e.w) || bad("number"); }
    if (key == "h") { e.hasRect = true; return ParseInt(val, e.h) || bad("number"); }
    if (key == "color") return ParseColor(val, e.color) || bad("color");
    // text
    if (key == "text") { e.text = val; return true; }
    if (key == "font") {
        int f;
        if (!ParseChoice(val, {"regular", "bold"}, f)) return bad("regular / bold");
        e.bold = f == 1;
        return true;
    }
    if (key == "size") return (ParseInt(val, e.size) && e.size >= 6 && e.size <= 200) || bad("6~200");
    if (key == "align") return ParseChoice(val, {"left", "center", "right"}, e.align) || bad("left / center / right");
    if (key == "valign") return ParseChoice(val, {"top", "center", "bottom"}, e.valign) || bad("top / center / bottom");
    if (key == "wrap") { if (!ParseBool(val, b)) return bad("on / off"); e.wrap = b; return true; }
    if (key == "scroll") { if (!ParseBool(val, b)) return bad("on / off"); e.scroll = b; return true; }
    if (key == "logo") { if (!ParseBool(val, b)) return bad("on / off"); e.logo = b; return true; }
    if (key == "logo_rect") {
        if (!ParseInts(val, v4, 4)) return bad("logo_rect = x,y,w,h");
        e.lx = v4[0]; e.ly = v4[1]; e.lw = v4[2]; e.lh = v4[3];
        return true;
    }
    // image
    if (key == "file") { e.file = val; return true; }
    if (key == "source") {
        int s;
        if (!ParseChoice(val, {"background", "logo", "icon", "boxart", "screenshot"}, s))
            return bad("background / logo / icon / boxart / screenshot");
        e.source = Lower(Trim(val));
        return true;
    }
    if (key == "folder") { e.folder = val; return true; }
    if (key == "fallback") { e.fallback = val; return true; }
    if (key == "fit") return ParseChoice(val, {"contain", "cover", "stretch"}, e.fit) || bad("contain / cover / stretch");
    if (key == "alpha") return (ParseInt(val, e.alpha) && e.alpha >= 0 && e.alpha <= 255) || bad("0~255");
    if (key == "dim") return (ParseInt(val, e.dim) && e.dim >= 0 && e.dim <= 255) || bad("0~255");
    if (key == "tint") { if (!ParseColor(val, e.tint)) return bad("color"); e.hasTint = true; return true; }
    if (key == "motion") return ParseChoice(val, {"none", "left", "right", "up", "down"}, e.motion) || bad("none / left / right / up / down");
    if (key == "motion_ms") return (ParseInt(val, e.motionMs) && e.motionMs >= 0 && e.motionMs <= 3000) || bad("0~3000");
    if (key == "blur") return (ParseInt(val, e.blur) && e.blur >= 0 && e.blur <= 3) || bad("0~3");
    // list
    if (key == "flow") return ParseChoice(val, {"rows", "columns"}, e.flow) || bad("rows / columns");
    if (key == "image_fit") return ParseChoice(val, {"contain", "cover"}, e.imageFit) || bad("contain / cover");
    if (key == "style") return ParseChoice(val, {"text", "grid", "carousel"}, e.style) || bad("text / grid / carousel");
    if (key == "direction") return ParseChoice(val, {"horizontal", "vertical"}, e.direction) || bad("horizontal / vertical");
    if (key == "edge_fit") return ParseChoice(val, {"align", "shrink"}, e.edgeFit) || bad("align / shrink");
    if (key == "edge_fade") {
        int v = 0;
        if (!ParseChoice(val, {"auto", "off"}, v)) return bad("auto / off");
        e.noEdgeFade = v == 1;
        return true;
    }
    if (key == "edge_margin") return (ParseInt(val, e.edgeMargin) && e.edgeMargin >= 0 && e.edgeMargin <= 400) || bad("0~400");
    if (key == "scroll_mode") return ParseChoice(val, {"center", "edge"}, e.scrollMode) || bad("center / edge");
    if (key == "visible_items") return (ParseInt(val, e.visibleItems) && e.visibleItems >= 1 && e.visibleItems <= 31) || bad("1~31");
    if (key == "center_scale" || key == "side_scale") {
        char *end = nullptr;
        double d = strtod(val.c_str(), &end);
        if (end == val.c_str() || *end || d < 0.1 || d > 4.0) return bad("0.1~4.0");
        (key == "center_scale" ? e.centerScale : e.sideScale) = (float)d;
        return true;
    }
    if (key == "side_alpha") return (ParseInt(val, e.sideAlpha) && e.sideAlpha >= 0 && e.sideAlpha <= 255) || bad("0~255");
    if (key == "spacing") return ParseInt(val, e.spacing) || bad("number");
    if (key == "item_size") {
        if (ParseInts(val, v4, 2)) { e.itemW = v4[0]; e.itemH = v4[1]; return true; }
        return bad("item_size = w,h");
    }
    if (key == "shadow") { bool b; if (!ParseBool(val, b)) return bad("on / off"); e.shadow = b; return true; }
    if (key == "shadow_radius") return (ParseInt(val, e.shadowRadius) && e.shadowRadius >= 0 && e.shadowRadius <= 60) || bad("0~60");
    if (key == "shadow_inset") {
        int v[2] = {0, 0};
        int n = sscanf(val.c_str(), "%d,%d", &v[0], &v[1]);
        if (n < 1 || v[0] < 0 || v[1] < 0 || v[0] > 100 || v[1] > 100) return bad("x 또는 x,y (0~100)");
        e.shadowInX = v[0];
        e.shadowInY = n > 1 ? v[1] : v[0];
        return true;
    }
    if (key == "ease") return ParseChoice(val, {"smooth", "spring"}, e.ease) || bad("smooth / spring");
    if (key == "anim_ms") return (ParseInt(val, e.animMs) && e.animMs >= 0 && e.animMs <= 3000) || bad("0~3000");
    if (key == "row_height") {
        char *end = nullptr;
        double d = strtod(val.c_str(), &end);
        if (end == val.c_str() || *end || d < 8 || d > 720) return bad("8~720");
        e.rowH = (float)d;
        return true;
    }
    if (key == "columns") return (ParseInt(val, e.columns) && e.columns >= 1 && e.columns <= 40) || bad("1~40");
    if (key == "rows") return (ParseInt(val, e.rows) && e.rows >= 0 && e.rows <= 60) || bad("0~60");
    if (key == "peek") {
        char *end = nullptr;
        double d = strtod(val.c_str(), &end);
        if (end == val.c_str() || *end || d < 0 || d > 0.95) return bad("0~0.95");
        e.peek = (float)d;
        return true;
    }
    if (key == "gap") {
        if (ParseInts(val, v4, 2)) { e.gapX = v4[0]; e.gapY = v4[1]; return true; }
        if (ParseInt(val, v4[0])) { e.gapX = e.gapY = v4[0]; return true; }
        return bad("gap = x,y");
    }
    if (key == "selected_color") { if (!ParseColor(val, e.selColor)) return bad("color"); e.hasSelColor = true; return true; }
    if (key == "selection") return ParseColor(val, e.selection) || bad("color");
    if (key == "text_offset") {
        if (ParseInts(val, v4, 2)) { e.textX = v4[0]; e.textY = v4[1]; return true; }
        if (ParseInt(val, v4[0])) { e.textX = v4[0]; e.textY = -1; return true; }
        return bad("text_offset = x,y");
    }
    if (key == "count") { if (!ParseBool(val, b)) return bad("on / off"); e.count = b; return true; }
    if (key == "count_color") return ParseColor(val, e.countColor) || bad("color");
    if (key == "count_size") return (ParseInt(val, e.countSize) && e.countSize >= 6 && e.countSize <= 200) || bad("6~200");
    if (key == "count_offset") {
        if (ParseInts(val, v4, 2)) { e.countX = v4[0]; e.countY = v4[1]; return true; }
        if (ParseInt(val, v4[0])) { e.countX = v4[0]; e.countY = -1; return true; }
        return bad("count_offset = x,y");
    }
    if (key == "scrollbar") return ParseChoice(val, {"auto", "on", "off"}, e.scrollbar) || bad("auto / on / off");
    if (key == "scrollbar_color") return ParseColor(val, e.sbColor) || bad("color");
    if (key == "scrollbar_width") return (ParseInt(val, e.sbW) && e.sbW >= 1 && e.sbW <= 30) || bad("1~30");
    if (key == "scrollbar_offset") {
        if (ParseInts(val, v4, 2)) { e.sbX = v4[0]; e.sbY = v4[1]; return true; }
        if (ParseInt(val, v4[0])) { e.sbX = v4[0]; e.sbY = 0; return true; }
        return bad("scrollbar_offset = x,y");
    }
    if (key == "card") { e.card = val; return true; }
    if (key == "card_color") { if (!ParseColor(val, e.cardColor)) return bad("color"); e.hasCardColor = true; return true; }
    if (key == "selector") { e.selector = val; return true; }
    if (key == "card_grow") return ParseInt(val, e.cardGrow) || bad("number");
    if (key == "selector_grow") return ParseInt(val, e.selectorGrow) || bad("number");
    if (key == "selected_scale") {
        char *end = nullptr;
        double d = strtod(val.c_str(), &end);
        if (end == val.c_str() || *end || d < 0.5 || d > 2.0) return bad("0.5~2.0");
        e.selScale = (float)d;
        return true;
    }
    if (key == "image") {
        int s;
        if (!ParseChoice(val, {"icon", "boxart", "logo", "screenshot", "none"}, s)) return bad("icon / boxart / logo / screenshot / none");
        e.image = Lower(Trim(val));
        return true;
    }
    if (key == "padding") {
        if (ParseInts(val, v4, 4)) { for (int i = 0; i < 4; i++) e.pad[i] = v4[i]; return true; }
        if (ParseInt(val, v4[0])) { for (int i = 0; i < 4; i++) e.pad[i] = v4[0]; return true; }
        return bad("padding = left,top,right,bottom");
    }
    if (key == "label") return ParseChoice(val, {"auto", "on", "off"}, e.label) || bad("auto / on / off");
    if (key == "label_height") return (ParseInt(val, e.labelH) && e.labelH >= 0) || bad("number");
    // info / media
    if (key == "title_color") return ParseColor(val, e.titleColor) || bad("color");
    if (key == "title_size") return (ParseInt(val, e.titleSize) && e.titleSize >= 6 && e.titleSize <= 200) || bad("6~200");
    if (key == "desc_size") return (ParseInt(val, e.descSize) && e.descSize >= 6 && e.descSize <= 200) || bad("6~200");
    if (key == "overlay") { if (!ParseBool(val, b)) return bad("on / off"); e.overlay = b; return true; }
    why = "unknown key";
    return false;
}

// "screen.name" 또는 "screen.list.child" 의 요소 찾기 (없으면 nullptr)
Elem *FindElem(Layout &l, const std::string &section) {
    size_t dot = section.find('.');
    if (dot == std::string::npos) return nullptr;
    std::string sc = section.substr(0, dot), name = section.substr(dot + 1);
    Screen *screen = sc == "categories" ? &l.categories : sc == "games" ? &l.games : nullptr;
    if (!screen) return nullptr;
    size_t d2 = name.find('.');
    std::string parent = name.substr(0, d2);
    Elem *pe = nullptr;
    for (auto &e : screen->elems)
        if (e.name == parent) pe = &e;
    if (!pe || d2 == std::string::npos) return pe;
    std::string child = name.substr(d2 + 1);
    for (auto &e : pe->children)
        if (e.name == child) return &e;
    return nullptr;
}

void Parse(Layout &l, std::istream &in, bool builtin) {
    std::string line, section;
    bool inElem = false;               // 요소 구역 안인지
    std::set<std::string> fresh;       // 이번에 새로 생긴 요소 ("screen.name") 중 type 을 아직 안 받은 것
    std::set<std::string> created;     // 이번에 새로 생긴 요소
    bool skip = false;
    int no = 0;
    auto problem = [&](const std::string &msg) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%d: ", no);
        l.problems.push_back(buf + msg);
    };
    while (std::getline(in, line)) {
        no++;
        if (no == 1 && line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
            (unsigned char)line[2] == 0xBF)
            line = line.substr(3);
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') {
            size_t close = line.find(']');
            section = Lower(Trim(line.substr(1, close == std::string::npos ? std::string::npos : close - 1)));
            inElem = false;
            skip = false;
            if (section == "theme" || section == "names" || section == "strings" || section == "strings.en") continue;
            size_t dot = section.find('.');
            std::string sc = section.substr(0, dot), name = dot == std::string::npos ? "" : section.substr(dot + 1);
            Screen *screen = sc == "categories" ? &l.categories : sc == "games" ? &l.games : nullptr;
            if (!screen || name.empty() || name.back() == '.') {
                problem("[" + section + "]: [theme], [names], [strings], [categories.<name>], [games.<name>], [games.list.<name>]");
                skip = true;
                continue;
            }
            if (FindElem(l, section)) { inElem = true; continue; }
            size_t d2 = name.find('.');
            if (d2 == std::string::npos) {
                screen->elems.push_back(NewElem(name));
            } else {
                Elem *parent = FindElem(l, sc + "." + name.substr(0, d2));
                if (!parent || name.find('.', d2 + 1) != std::string::npos) {
                    problem("[" + section + "]: " + (parent ? "칸 안 요소는 한 단계까지" : "앞 이름의 목록 요소가 없음"));
                    skip = true;
                    continue;
                }
                Elem ch = NewElem(name.substr(d2 + 1));
                ch.type = ElemType::Text;  // 칸 안 요소의 기본 종류는 글자
                ch.z = 50;
                parent->children.push_back(ch);
            }
            fresh.insert(section);
            created.insert(section);
            inElem = true;
            continue;
        }
        if (skip) continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) { problem("'=' 가 없음: " + line); continue; }
        std::string key = Lower(Trim(line.substr(0, eq))), val = line.substr(eq + 1);
        // 줄 끝 설명: 공백 뒤의 # 또는 ; (값 맨 앞의 # 은 색)
        val = Trim(val);
        for (size_t i = 1; i < val.size(); i++)
            if ((val[i] == '#' || val[i] == ';') && (val[i - 1] == ' ' || val[i - 1] == '\t')) {
                val.erase(i);
                break;
            }
        val = Trim(val);
        if (section == "theme") {
            if (key == "font") l.font = val;
            else if (key == "font_bold") l.fontBold = val;
            else if (key == "requires") l.minVersion = val;
            else if (key == "anim_ms" || key == "bg_fade_ms" || key == "transition_ms") {
                int v;
                if (!ParseInt(val, v) || v < 0 || v > 3000) problem(key + ": 0~3000");
                else (key == "anim_ms" ? l.animMs : key == "bg_fade_ms" ? l.bgFadeMs : l.transitionMs) = v;
            } else if (key == "anim_ease") {
                if (!ParseChoice(val, {"smooth", "spring"}, l.ease)) problem("anim_ease: smooth / spring");
            } else if (key == "image_outline") {
                if (!ParseChoice(val, {"off", "black", "white"}, l.imgOutline)) problem("image_outline: off / black / white");
            } else if (key == "contrast") {
                int v;
                if (!ParseChoice(val, {"auto", "off"}, v)) problem("contrast: auto / off");
                else l.contrast = v == 0;
            } else if (key == "transition") {
                if (!ParseChoice(val, {"none", "fade", "slide", "rise"}, l.transition)) problem("transition: none / fade / slide / rise");
            }
            else if (key == "button_icons") {
                bool b;
                if (!ParseBool(val, b)) problem("button_icons: on / off");
                else l.buttonIcons = b;
            }
            else if (key == "menu_radius" || key == "menu_border_width") {
                int v, mx = key == "menu_radius" ? 40 : 8;
                if (!ParseInt(val, v) || v < 0 || v > mx) problem(key + ": 0~" + std::to_string(mx));
                else (key == "menu_radius" ? l.menuRadius : l.menuBorderW) = v;
            }
            else if (key == "auto_fit") {
                bool b;
                if (!ParseBool(val, b)) problem("auto_fit: on / off");
                else l.autoFit = b;
            }
            else if (key == "canvas") {
                int w = 0, h = 0;
                char sep = 0;
                if (sscanf(val.c_str(), "%d %c %d", &w, &sep, &h) != 3 || (sep != 'x' && sep != 'X' && sep != ',') || w < 320 || w > 2560 ||
                    h < 320 || h > 2560)
                    problem("canvas: <w>x<h> (320~2560)");
                else { l.canvasW = w; l.canvasH = h; }
            }
            else if (key == "background_color") {
                if (ParseColor(val, l.clear) && l.clear.name.empty()) l.hasClear = true;
                else problem("background_color: #rrggbb");
            } else if (key.rfind("color.", 0) == 0 && key.size() > 6) {
                LColor c;
                if (ParseColor(val, c) && c.name.empty()) l.colors[key.substr(6)] = c;
                else problem(key + ": #rrggbb / #rrggbbaa");
            } else {
                problem("[theme] " + key + ": unknown key");
            }
            continue;
        }
        if (section == "names") {
            if (!key.empty() && !val.empty()) l.names[key] = val;
            continue;
        }
        if (section == "strings" || section == "strings.en") {
            // 원래 문구는 대소문자·공백 그대로 (키 줄의 앞뒤 공백만 뺌)
            std::string rawKey = Trim(line.substr(0, eq));
            if (!rawKey.empty()) (section == "strings" ? l.strings : l.stringsEn)[rawKey] = val;
            continue;
        }
        Elem *ep = inElem ? FindElem(l, section) : nullptr;
        if (!ep) { problem("section 밖의 줄: " + line); continue; }
        if (!builtin) l.elemCustom = true;
        std::string why;
        if (key == "type") fresh.erase(section);
        if (!SetProp(*ep, key, val, created.count(section) > 0, why)) problem("[" + section + "] " + key + "=" + val + " (" + why + ")");
    }
    // type 이 없는 새 요소는 버린다 (칸 안 요소는 글자가 기본이라 그대로)
    for (const auto &sec : fresh) {
        size_t dot = sec.find('.');
        std::string name = sec.substr(dot + 1);
        if (name.find('.') != std::string::npos) continue;
        Screen &s = sec.compare(0, dot, "categories") == 0 ? l.categories : l.games;
        s.elems.erase(std::remove_if(s.elems.begin(), s.elems.end(), [&](const Elem &e) { return e.name == name; }), s.elems.end());
        l.problems.push_back("[" + sec + "]: type 이 없음");
    }
    auto byZ = [](const Elem &a, const Elem &b) { return a.z < b.z; };
    for (Screen *s : {&l.categories, &l.games}) {
        std::stable_sort(s->elems.begin(), s->elems.end(), byZ);
        for (auto &e : s->elems) std::stable_sort(e.children.begin(), e.children.end(), byZ);
    }
    // 요소를 바꾼 테마가 [games.view] 글을 정하지 않았으면 예전처럼 전체 보기에서는 비움 (늘 보이면 테마 글자와 겹칠 수 있음)
    if (!builtin && l.elemCustom)
        for (auto &e : l.games.elems)
            if (e.name == "view" && e.text == "[ZL/ZR] {view_label}") { e.text = "{view_name}"; e.hiddenIf.clear(); }
    if (builtin) l.problems.clear();
}

}  // namespace

void LayoutDefault(Layout &l, bool square) {
    l = Layout();
    std::istringstream in(square ? kDefaultSquare : kDefault);
    Parse(l, in, true);
}

// 가로 좌표 하나: 1280 폭 기준 x·w 를 폭 W 로 (anchor 에 따라)
static void FitX(int anchor, float fx, int dW, int &x, int &w) {
    switch (anchor) {
    case 1: break;                          // left
    case 2: x += dW; break;                 // right
    case 3: x += dW / 2; break;             // center
    case 4: if (w > 0) w += dW; break;      // stretch
    case 5: break;                          // fixed
    default:                                // scale
        x = (int)lroundf(x * fx);
        w = (int)lroundf(w * fx);
    }
}

// 칸 안 요소: 칸 폭의 비율(cx)로
static void FitChildren(Elem &e, float cx) {
    for (auto &ch : e.children) {
        if (ch.anchor == 5 || ch.anchor == 1) continue;
        ch.x = (int)lroundf(ch.x * cx);
        if (ch.w != 0) ch.w = (int)lroundf(ch.w * cx);
        ch.lx = (int)lroundf(ch.lx * cx);
        ch.lw = (int)lroundf(ch.lw * cx);
    }
}

static void FitElem(Elem &e, float fx, int dW) {
    if (e.anchor == 5) return;
    int ow = e.w;
    // w == 0 인 가운데·오른쪽 정렬 글자는 기준점이 x 라서 비례만 해도 맞음
    FitX(e.anchor, fx, dW, e.x, e.w);
    if (e.lw > 0) FitX(e.anchor, fx, dW, e.lx, e.lw);
    if (e.type != ElemType::List && e.type != ElemType::Preview) return;
    float ex = ow > 0 ? e.w / (float)ow : fx;  // 이 요소의 실제 가로 배율
    if (e.type == ElemType::List && e.style == 1 && e.columns > 1) {
        // 격자: 열 수를 줄여 칸 모양을 지킴 (5열 → 4:3 화면에서 4열)
        int oc = e.columns, nc = std::max(1, (int)lroundf(oc * ex));
        e.gapX = (int)lroundf(e.gapX * std::min(1.0f, ex));
        float pk = e.flow == 1 ? e.peek : 0;  // 옆으로 넘기는 격자는 오른쪽 엿보기만큼 칸이 좁음
        float oldCell = ow > 0 ? (ow - e.gapX * (oc - 1 + pk)) / (oc + pk) : 0, newCell = (e.w - e.gapX * (nc - 1 + pk)) / (nc + pk);
        e.columns = nc;
        if (e.itemW > 0) e.itemW = (int)lroundf(e.itemW * (oldCell > 0 ? newCell / oldCell : 1.0f));
        FitChildren(e, oldCell > 0 ? newCell / oldCell : 1.0f);
        e.pad[0] = (int)lroundf(e.pad[0] * (oldCell > 0 ? newCell / oldCell : 1.0f));
        e.pad[2] = (int)lroundf(e.pad[2] * (oldCell > 0 ? newCell / oldCell : 1.0f));
        return;
    }
    if (e.type == ElemType::List && e.style == 2) {
        // 캐러셀: 칸 크기(그림 비율)는 그대로, 칸 사이만 좁힘
        // 좁아질 때는 칸도 같은 비율로 줄임 (그림 비율 유지), 넓어질 때는 칸 크기 그대로
        float k = std::min(1.0f, ex);
        if (e.direction == 0 && e.spacing > 0) e.spacing = (int)lroundf(e.spacing * ex);
        if (e.itemW > 0) { e.itemW = (int)lroundf(e.itemW * k); e.itemH = (int)lroundf(e.itemH * k); FitChildren(e, k); }
        else FitChildren(e, ex);
        return;
    }
    e.gapX = (int)lroundf(e.gapX * ex);
    e.pad[0] = (int)lroundf(e.pad[0] * ex);
    e.pad[2] = (int)lroundf(e.pad[2] * ex);
    FitChildren(e, ex);
}

// base 폭으로 만든 구성을 폭 w 로 (layout.txt = 1280, layout_4x3.txt = 960)
static void FitWidthFrom(Layout &l, int base, int w) {
    if (w == base || w <= 0) return;
    float fx = w / (float)base;
    for (Screen *s : {&l.categories, &l.games})
        for (auto &e : s->elems) FitElem(e, fx, w - base);
}

void LayoutFitWidth(Layout &l, int w) { FitWidthFrom(l, 1280, w); }

// 세로 구성(layout_9x16.txt, 720x1280 기준)을 높이 h 로. 글자 크기·칸 크기·칸 안 요소는 그대로.
//   위 띠(아래 끝이 위 15% 안: 머리 줄·시계 등) = 위에 붙임 / 아래 띠(위 끝이 아래 15% 안: 도움말·바닥 줄) = 아래에 붙임 /
//   화면 전체(배경) = 늘림 / 그 사이(목록·사진 등) = 세로 좌표·높이 비례, 목록 줄 수·격자 행 수도 비례
void LayoutFitHeight(Layout &l, int h) {
    if (h == 1280 || h <= 0) return;
    const int top = 1280 * 15 / 100, bottom = 1280 - top, dH = h - 1280;
    float fy = h / 1280.0f;
    auto fitY = [&](int &y, int &hh) {
        if (y <= 8 && y + hh >= 1272) { hh += dH; return; }           // 화면 전체
        if (y + std::max(hh, 0) <= top) return;                      // 위 띠
        if (y >= bottom) { y += dH; return; }                        // 아래 띠
        y = (int)lroundf(y * fy);
        hh = (int)lroundf(hh * fy);
    };
    for (Screen *s : {&l.categories, &l.games})
        for (auto &e : s->elems) {
            if (e.anchor == 5) continue;
            int oh = e.h;
            fitY(e.y, e.h);
            if (e.lh > 0) fitY(e.ly, e.lh);
            if (e.type == ElemType::List && e.style != 2 && e.rows > 0 && oh > 0 && e.h != oh) {
                int or_ = e.rows;
                e.rows = std::max(1, (int)lroundf(e.rows * e.h / (float)oh));
                if (e.style == 1 && e.flow == 1) {  // 옆으로 넘기는 격자: 칸 높이가 행 수로 정해지므로 칸 안 요소(제목 띠 등)도 그 비율로
                    float oc = (oh - e.gapY * (or_ - 1)) / (float)or_, nc = (e.h - e.gapY * (e.rows - 1)) / (float)e.rows;
                    float cy = oc > 0 ? nc / oc : 1.0f;
                    for (auto &ch : e.children) {
                        if (ch.anchor == 5) continue;
                        int b = (int)lroundf((ch.y + std::max(ch.h, 0)) * cy);  // 아래 끝 기준으로 맞춤
                        ch.y = (int)lroundf(ch.y * cy);
                        if (ch.h > 0) ch.h = b - ch.y;
                        ch.ly = (int)lroundf(ch.ly * cy);
                        ch.lh = (int)lroundf(ch.lh * cy);
                    }
                }
            }
        }
}

void LayoutLoadText(Layout &l, const std::string &text, bool square) {
    LayoutDefault(l, square);
    l.custom = true;
    std::istringstream in(text);
    Parse(l, in, false);
}

bool LayoutLoad(Layout &l, const std::string &path, bool square) {
    LayoutDefault(l, square);
    std::ifstream in(path);
    if (!in) return false;
    l.custom = true;
    Parse(l, in, false);
    return true;
}


int LayoutFitKey(float aspect) {
    if (aspect > 0.8f && aspect < 1.25f) return -1;
    // 세로: -(높이) — 폭 720 고정, 높이 720/화면비 (1100~1700). 화면비가 바뀌면 키도 바뀌어 다시 읽음
    if (aspect <= 0.8f) return -std::max(1100, std::min(1700, (int)lroundf(720 / std::max(0.3f, aspect))));
    return std::max(900, std::min(1600, (int)lroundf(720 * aspect)));
}

bool LayoutFitPortrait(int key) { return key <= -1000; }
bool LayoutFit4x3(int key) { return key >= 900 && key < 1044; }  // 가로/세로 1.25~1.45 (4:3 = 960)

void LayoutLoadFitText(Layout &l, const std::string *mainText, const std::string *sqText, float aspect, std::string &file,
                       const std::string *text4x3, const std::string *text9x16) {
    int key = LayoutFitKey(aspect);
    file = mainText ? "layout.txt" : "";
    // 세로 (안드로이드 v1.7): layout_9x16.txt 가 있는 테마만 세로 구성. 없으면 예전처럼 1280x720 (런처는 이런 테마에서 화면을 가로로 고정)
    if (LayoutFitPortrait(key)) {
        if (text9x16) {
            LayoutDefault(l, true);
            l.custom = true;
            std::istringstream in(*text9x16);
            Parse(l, in, false);
            file = "layout_9x16.txt";
            if (!l.canvasW) {
                l.canvasW = 720;
                l.canvasH = 1280;
                if (l.autoFit) { LayoutFitHeight(l, -key); l.canvasH = -key; }
            }
            return;
        }
        key = 0;
    }
    // 4:3 근처 (v1.7): layout_4x3.txt (960x720 기준, 내장 구성을 960 폭에 맞춘 위에 덮어씀)
    if (text4x3 && LayoutFit4x3(key)) {
        LayoutDefault(l);
        LayoutFitWidth(l, 960);
        l.custom = true;
        std::istringstream in(*text4x3);
        Parse(l, in, false);
        file = "layout_4x3.txt";
        if (!l.canvasW) {
            l.canvasW = 960;
            l.canvasH = 720;
            if (l.autoFit && key != 960) { FitWidthFrom(l, 960, key); l.canvasW = key; }
        }
        return;
    }
    if (key == -1) {
        if (sqText) {
            LayoutLoadText(l, *sqText, true);
            file = "layout_1x1.txt";
            if (!l.canvasW) l.canvasW = l.canvasH = 720;
            return;
        }
        // layout_1x1.txt 가 없는 테마: 요소를 바꾸지 않았으면 (글꼴·색만) 내장 1:1 구성 위에
        Layout t;
        if (mainText) LayoutLoadText(t, *mainText);
        else LayoutDefault(t);
        if (!mainText || (!t.elemCustom && t.autoFit && !t.canvasW)) {
            if (!mainText) LayoutDefault(l, true);
            else LayoutLoadText(l, *mainText, true);
            l.canvasW = l.canvasH = 720;
            return;
        }
        l = t;  // 1280x720 그대로 (위아래 띠)
        return;
    }
    if (!mainText) LayoutDefault(l);
    else LayoutLoadText(l, *mainText);
    if (key > 0 && !l.canvasW && l.autoFit && key != 1280) {
        LayoutFitWidth(l, key);
        l.canvasW = key;
        l.canvasH = 720;
    }
}

static bool ReadText(const std::string &p, std::string &out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

void LayoutLoadFit(Layout &l, const std::string &base, float aspect, std::string &file) {
    std::string mt, st, t43, t916;
    bool hm = !base.empty() && ReadText(base + "/layout.txt", mt), hs = !base.empty() && ReadText(base + "/layout_1x1.txt", st);
    bool h43 = !base.empty() && ReadText(base + "/layout_4x3.txt", t43), h916 = !base.empty() && ReadText(base + "/layout_9x16.txt", t916);
    LayoutLoadFitText(l, hm ? &mt : nullptr, hs ? &st : nullptr, aspect, file, h43 ? &t43 : nullptr, h916 ? &t916 : nullptr);
}
