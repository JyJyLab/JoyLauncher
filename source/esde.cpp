#include "esde.h"

#include <map>

namespace {
// ES-DE 기종 이름, 한글 이름, 영어 이름 (테마 빌더가 보여 주는 순서)
const std::vector<EsdeSystem> kSystems = {
    {"default", "기본(전체)", "Default"}, {"favorites", "즐겨찾기", "Favorites"}, {"hbfav", "앱 즐겨찾기", "App Favorites"},
    {"arcade", "아케이드", "Arcade"}, {"arcade_action", "액션-아케이드", "Arcade (action)"},
    {"arcade_casual", "캐주얼-아케이드", "Arcade (casual)"}, {"arcade_fighting", "대전-아케이드", "Arcade (fighting)"},
    {"arcade_flying", "비행-아케이드", "Arcade (flying)"}, {"arcade_shooting", "슈팅-아케이드", "Arcade (shooting)"},
    {"neogeo", "네오지오", "Neo Geo"}, {"neogeocd", "네오지오 CD", "Neo Geo CD"}, {"cps1", "CPS1", "CPS1"}, {"cps2", "CPS2", "CPS2"},
    {"cps3", "CPS3", "CPS3"}, {"naomi", "나오미", "NAOMI"}, {"model2", "모델2", "Model 2"}, {"model3", "모델3", "Model 3"},
    {"nes", "패미컴", "Famicom / NES"}, {"fds", "디스크 시스템", "Famicom Disk System"}, {"snes", "슈퍼패미컴", "Super Famicom / SNES"},
    {"satellaview", "새틀라뷰", "Satellaview"}, {"n64", "닌텐도 64", "Nintendo 64"}, {"gc", "게임큐브", "GameCube"},
    {"gb", "게임보이", "Game Boy"}, {"gbc", "게임보이 컬러", "Game Boy Color"}, {"gba", "게임보이 어드밴스", "Game Boy Advance"},
    {"nds", "닌텐도 DS", "Nintendo DS"}, {"virtualboy", "버추얼보이", "Virtual Boy"}, {"gameandwatch", "게임&워치", "Game & Watch"},
    {"pokemini", "포켓몬 미니", "Pokémon Mini"}, {"mastersystem", "마스터 시스템", "Master System"},
    {"megadrive", "메가드라이브", "Mega Drive"}, {"sega32x", "메가드라이브 32X", "32X"}, {"segacd", "메가 CD", "Mega-CD"},
    {"gamegear", "게임기어", "Game Gear"}, {"sg-1000", "SG-1000", "SG-1000"}, {"saturn", "새턴", "Saturn"}, {"dreamcast", "드림캐스트", "Dreamcast"},
    {"pcengine", "PC 엔진", "PC Engine"}, {"pcenginecd", "PC 엔진 CD", "PC Engine CD"}, {"supergrafx", "슈퍼그래픽스", "SuperGrafx"},
    {"pcfx", "PC-FX", "PC-FX"}, {"psx", "플레이스테이션", "PlayStation"}, {"ps2", "플레이스테이션 2", "PlayStation 2"},
    {"psp", "PSP", "PSP"}, {"wswan", "원더스완", "WonderSwan"}, {"wswanc", "원더스완 컬러", "WonderSwan Color"},
    {"ngp", "네오지오 포켓", "Neo Geo Pocket"}, {"ngpc", "네오지오 포켓 컬러", "Neo Geo Pocket Color"}, {"msx1", "MSX", "MSX"},
    {"msx2", "MSX2", "MSX2"}, {"pc98", "PC-98", "PC-98"}, {"x68000", "X68000", "X68000"}, {"dos", "DOS", "DOS"}, {"pc", "PC", "PC"},
    {"atari2600", "아타리 2600", "Atari 2600"}, {"atari7800", "아타리 7800", "Atari 7800"}, {"atarilynx", "아타리 링크스", "Atari Lynx"},
    {"atarijaguar", "재규어", "Atari Jaguar"}, {"3do", "3DO", "3DO"}, {"cdimono1", "CD-i", "CD-i"}, {"colecovision", "콜레코비전", "ColecoVision"},
    {"intellivision", "인텔리비전", "Intellivision"}, {"vectrex", "벡트렉스", "Vectrex"}, {"amiga", "아미가", "Amiga"},
    {"c64", "코모도어 64", "Commodore 64"}, {"zxspectrum", "ZX 스펙트럼", "ZX Spectrum"}, {"amstradcpc", "암스트래드 CPC", "Amstrad CPC"},
    {"pico8", "PICO-8", "PICO-8"}, {"openbor", "OpenBOR", "OpenBOR"}, {"ports", "포트", "Ports"}, {"switch", "스위치", "Switch"},
    // 안드로이드판에서 더한 기종 (그림 이름은 ES-DE 와 같음)
    {"n3ds", "닌텐도 3DS", "Nintendo 3DS"}, {"wii", "Wii", "Wii"}, {"wiiu", "Wii U", "Wii U"}, {"ps3", "플레이스테이션 3", "PlayStation 3"},
    {"ps4", "플레이스테이션 4", "PlayStation 4"}, {"psvita", "PS 비타", "PS Vita"}, {"xbox", "엑스박스", "Xbox"},
    {"xbox360", "엑스박스 360", "Xbox 360"}, {"windows", "윈도우", "Windows"}, {"androidapps", "안드로이드 앱", "Android Apps"},
    {"androidgames", "안드로이드 게임", "Android Games"},
};

// 소문자 별칭 -> ES-DE 이름
const std::map<std::string, std::string> kAlias = {
    // 응애팩·페가수스 폴더 / 기본테마 그림 이름
    {"fc", "nes"}, {"famicom", "nes"}, {"fc hack", "nes"}, {"sfc", "snes"}, {"superfamicom", "snes"}, {"supernintendo", "snes"},
    {"sfc hack", "snes"}, {"sfc-msu1", "snes"}, {"md", "megadrive"}, {"genesis", "megadrive"}, {"md hack", "megadrive"},
    {"md-32x", "sega32x"}, {"32x", "sega32x"}, {"sega-32x", "sega32x"}, {"md-cd", "segacd"}, {"sega-cd", "segacd"}, {"megacd", "segacd"},
    {"sms", "mastersystem"}, {"sega-ms", "mastersystem"}, {"mark3", "mastersystem"}, {"gg", "gamegear"}, {"pce", "pcengine"},
    {"tg16", "pcengine"}, {"turbografx16", "pcengine"}, {"pce-cd", "pcenginecd"}, {"pcecd", "pcenginecd"}, {"tg-cd", "pcenginecd"},
    {"pc-fx", "pcfx"}, {"ps1", "psx"}, {"ps", "psx"}, {"playstation", "psx"}, {"play station", "psx"}, {"ws", "wswan"},
    {"wonderswan", "wswan"}, {"wsc", "wswanc"}, {"wonderswancolor", "wswanc"}, {"neogeopocket", "ngp"}, {"neogeopocketcolor", "ngpc"},
    {"msx", "msx1"}, {"pc-98", "pc98"}, {"msdos", "dos"}, {"poke mini", "pokemini"}, {"gameboy", "gb"}, {"gameboycolor", "gbc"},
    {"gameboyadvance", "gba"}, {"ss", "saturn"}, {"dc", "dreamcast"}, {"ngc", "gc"}, {"gamecube", "gc"}, {"vb", "virtualboy"},
    {"game watch", "gameandwatch"}, {"gw", "gameandwatch"}, {"lynx", "atarilynx"}, {"atari", "atari2600"}, {"cd-i", "cdimono1"},
    {"cdi", "cdimono1"}, {"pico-8", "pico8"}, {"neogeo-cd", "neogeocd"}, {"fba", "arcade"}, {"fbneo", "arcade"}, {"mame", "arcade"},
    {"mame2003plus", "arcade"}, {"mame2010", "arcade"}, {"fbalpha2012", "arcade"}, {"all", "default"}, {"main", "default"},
    {"3ds", "n3ds"}, {"nintendo3ds", "n3ds"}, {"ns", "switch"}, {"nsw", "switch"}, {"nintendoswitch", "switch"}, {"vita", "psvita"},
    {"ps vita", "psvita"}, {"wii u", "wiiu"}, {"x360", "xbox360"}, {"xbox 360", "xbox360"}, {"playstation2", "ps2"},
    {"playstation 2", "ps2"}, {"playstation3", "ps3"}, {"playstation 3", "ps3"}, {"playstation4", "ps4"}, {"playstation 4", "ps4"},
    {"win", "windows"},
    // 응애팩 카테고리 / 런처가 붙이는 이름 (한글)
    {"액션-아케이드", "arcade_action"}, {"캐주얼-아케이드", "arcade_casual"}, {"대전-아케이드", "arcade_fighting"},
    {"비행-아케이드", "arcade_flying"}, {"슈팅-아케이드", "arcade_shooting"}, {"아케이드", "arcade"}, {"아케이드 (fbneo)", "arcade"},
    {"아케이드 (mame)", "arcade"}, {"아케이드 (fba2012)", "arcade"}, {"전체게임", "default"}, {"모든게임", "default"},
    {"즐겨찾기", "favorites"}, {"홈브루 즐겨찾기", "hbfav"}, {"앱 즐겨찾기", "hbfav"}, {"appfav", "hbfav"}, {"패미컴", "nes"}, {"패미컴 디스크 시스템", "fds"}, {"디스크 시스템", "fds"},
    {"슈퍼패미컴", "snes"}, {"게임보이", "gb"}, {"게임보이 컬러", "gbc"}, {"게임보이 어드밴스", "gba"}, {"닌텐도 ds", "nds"},
    {"메가드라이브", "megadrive"}, {"메가드라이브 32x", "sega32x"}, {"메가 cd", "segacd"}, {"마스터시스템", "mastersystem"},
    {"마스터 시스템", "mastersystem"}, {"게임기어", "gamegear"}, {"pc엔진", "pcengine"}, {"pc 엔진", "pcengine"},
    {"pc 엔진 cd", "pcenginecd"}, {"원더스완", "wswan"}, {"원더스완 컬러", "wswanc"}, {"네오지오", "neogeo"},
    {"네오지오 포켓", "ngp"}, {"네오지오 포켓 컬러", "ngpc"}, {"플레이스테이션", "psx"}, {"새턴", "saturn"}, {"드림캐스트", "dreamcast"},
    {"버추얼보이", "virtualboy"}, {"포켓몬 미니", "pokemini"}, {"아타리 링크스", "atarilynx"},
};
}  // namespace

// 띄어쓰기·-·_·. 를 뺀 이름 ("게임보이어드밴스" = "게임보이 어드밴스", "닌텐도DS" = "닌텐도 ds")
static std::string Squash(const std::string &s) {
    std::string o;
    for (char c : s)
        if (c != ' ' && c != '-' && c != '_' && c != '.') o += c;
    return o;
}

const char *EsdeSystemName(const std::string &lowerName) {
    auto it = kAlias.find(lowerName);
    if (it != kAlias.end()) return it->second.c_str();
    static const std::map<std::string, std::string> squashed = [] {
        std::map<std::string, std::string> m;
        for (const auto &kv : kAlias) m.emplace(Squash(kv.first), kv.second);
        return m;
    }();
    auto sq = squashed.find(Squash(lowerName));
    if (sq != squashed.end()) return sq->second.c_str();
    for (const auto &s : kSystems)
        if (lowerName == s.id) return s.id;
    return "";
}

const std::vector<EsdeSystem> &EsdeSystems() { return kSystems; }

const EsdeInfo *EsdeSystemInfo(const std::string &id) {
    // 연도 = 처음 나온 해 (일본에서 먼저 나온 기종은 일본 기준)
    static const std::vector<EsdeInfo> kInfo = {
        {"neogeo", "SNK", "SNK", "1990", "NEO GEO"},
        {"neogeocd", "SNK", "SNK", "1994", "NEO GEO CD"},
        {"cps1", "캡콤", "Capcom", "1988", "CP SYSTEM"},
        {"cps2", "캡콤", "Capcom", "1993", "CP SYSTEM II"},
        {"cps3", "캡콤", "Capcom", "1996", "CP SYSTEM III"},
        {"naomi", "세가", "Sega", "1998", "SEGA NAOMI"},
        {"model2", "세가", "Sega", "1993", "SEGA MODEL 2"},
        {"model3", "세가", "Sega", "1996", "SEGA MODEL 3"},
        {"nes", "닌텐도", "Nintendo", "1983", "FAMILY COMPUTER"},
        {"fds", "닌텐도", "Nintendo", "1986", "FAMICOM DISK SYSTEM"},
        {"snes", "닌텐도", "Nintendo", "1990", "SUPER FAMICOM"},
        {"satellaview", "닌텐도", "Nintendo", "1995", "SATELLAVIEW"},
        {"n64", "닌텐도", "Nintendo", "1996", "NINTENDO 64"},
        {"gc", "닌텐도", "Nintendo", "2001", "NINTENDO GAMECUBE"},
        {"gb", "닌텐도", "Nintendo", "1989", "GAME BOY"},
        {"gbc", "닌텐도", "Nintendo", "1998", "GAME BOY COLOR"},
        {"gba", "닌텐도", "Nintendo", "2001", "GAME BOY ADVANCE"},
        {"nds", "닌텐도", "Nintendo", "2004", "NINTENDO DS"},
        {"n3ds", "닌텐도", "Nintendo", "2011", "NINTENDO 3DS"},
        {"switch", "닌텐도", "Nintendo", "2017", "NINTENDO SWITCH"},
        {"virtualboy", "닌텐도", "Nintendo", "1995", "VIRTUAL BOY"},
        {"gameandwatch", "닌텐도", "Nintendo", "1980", "GAME & WATCH"},
        {"pokemini", "닌텐도", "Nintendo", "2001", "POKEMON MINI"},
        {"mastersystem", "세가", "Sega", "1985", "SEGA MASTER SYSTEM"},
        {"megadrive", "세가", "Sega", "1988", "MEGA DRIVE"},
        {"sega32x", "세가", "Sega", "1994", "SUPER 32X"},
        {"segacd", "세가", "Sega", "1991", "MEGA-CD"},
        {"gamegear", "세가", "Sega", "1990", "GAME GEAR"},
        {"sg-1000", "세가", "Sega", "1983", "SG-1000"},
        {"saturn", "세가", "Sega", "1994", "SEGA SATURN"},
        {"dreamcast", "세가", "Sega", "1998", "DREAMCAST"},
        {"pcengine", "NEC", "NEC", "1987", "PC ENGINE"},
        {"pcenginecd", "NEC", "NEC", "1988", "PC ENGINE CD-ROM²"},
        {"supergrafx", "NEC", "NEC", "1989", "PC ENGINE SUPERGRAFX"},
        {"pcfx", "NEC", "NEC", "1994", "PC-FX"},
        {"pc98", "NEC", "NEC", "1982", "PC-9800 SERIES"},
        {"psx", "소니", "Sony", "1994", "PLAYSTATION"},
        {"ps2", "소니", "Sony", "2000", "PLAYSTATION 2"},
        {"psp", "소니", "Sony", "2004", "PLAYSTATION PORTABLE"},
        {"wswan", "반다이", "Bandai", "1999", "WONDERSWAN"},
        {"wswanc", "반다이", "Bandai", "2000", "WONDERSWAN COLOR"},
        {"ngp", "SNK", "SNK", "1998", "NEO GEO POCKET"},
        {"ngpc", "SNK", "SNK", "1999", "NEO GEO POCKET COLOR"},
        {"msx1", "아스키", "ASCII", "1983", "MSX"},
        {"msx2", "아스키", "ASCII", "1985", "MSX2"},
        {"x68000", "샤프", "Sharp", "1987", "X68000"},
        {"dos", "마이크로소프트", "Microsoft", "1981", "MS-DOS"},
        {"atari2600", "아타리", "Atari", "1977", "ATARI 2600"},
        {"atari7800", "아타리", "Atari", "1986", "ATARI 7800"},
        {"atarilynx", "아타리", "Atari", "1989", "ATARI LYNX"},
        {"atarijaguar", "아타리", "Atari", "1993", "ATARI JAGUAR"},
        {"3do", "파나소닉", "Panasonic", "1993", "3DO INTERACTIVE MULTIPLAYER"},
        {"cdimono1", "필립스", "Philips", "1991", "COMPACT DISC INTERACTIVE"},
        {"colecovision", "콜레코", "Coleco", "1982", "COLECOVISION"},
        {"intellivision", "마텔", "Mattel", "1979", "INTELLIVISION"},
        {"vectrex", "GCE", "GCE", "1982", "VECTREX"},
        {"amiga", "코모도어", "Commodore", "1985", "AMIGA"},
        {"c64", "코모도어", "Commodore", "1982", "COMMODORE 64"},
        {"zxspectrum", "싱클레어", "Sinclair", "1982", "ZX SPECTRUM"},
        {"amstradcpc", "암스트래드", "Amstrad", "1984", "AMSTRAD CPC"},
        {"pico8", "렉살로플", "Lexaloffle", "2015", "PICO-8"},
    };
    for (const EsdeInfo &i : kInfo)
        if (id == i.id) return &i;
    return nullptr;
}

const char *EsdeArtFallback(const std::string &id) {
    // ES-DE 에는 같은 기계의 지역판이 따로 있다 (megadrivejp, snesna …): 그림은 본래 기종 것으로
    static const std::map<std::string, std::string> kBase = {
        {"famicom", "nes"}, {"sfc", "snes"}, {"snesna", "snes"}, {"sufami", "snes"}, {"sgb", "gb"}, {"genesis", "megadrive"},
        {"megadrivejp", "megadrive"}, {"megacd", "segacd"}, {"megacdjp", "segacd"}, {"sega32xjp", "sega32x"},
        {"sega32xna", "sega32x"}, {"mark3", "mastersystem"}, {"saturnjp", "saturn"}, {"tg16", "pcengine"},
        {"tg-cd", "pcenginecd"}, {"neogeocdjp", "neogeocd"}, {"wonderswan", "wswan"}, {"wonderswancolor", "wswanc"},
        {"msx", "msx1"}, {"msxturbor", "msx2"}, {"naomi2", "naomi"}, {"naomigd", "naomi"}, {"atomiswave", "naomi"},
        {"mame", "arcade"}, {"fbneo", "arcade"}, {"fba", "arcade"}, {"cps", "arcade"}, {"cps1", "arcade"}, {"cps2", "arcade"},
        {"cps3", "arcade"}, {"neogeo", "arcade"}, {"consolearcade", "arcade"}, {"stv", "arcade"}, {"model2", "arcade"},
        {"model3", "arcade"}, {"naomi", "arcade"}, {"triforce", "arcade"}, {"n64dd", "n64"}, {"amiga600", "amiga"},
        {"amiga1200", "amiga"}, {"amigacd32", "amiga"}, {"androidgames", "androidapps"}, {"android", "androidapps"},
    };
    auto it = kBase.find(id);
    return it == kBase.end() ? "" : it->second.c_str();
}
