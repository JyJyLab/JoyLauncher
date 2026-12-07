#!/usr/bin/env python3
"""세로 화면(9:16) 구성 layout_9x16.txt 만들기 (안드로이드판 v1.7) — 벽골김씨테마·아카이브플레이테마.
각 테마의 layout_1x1.txt(720x720)를 바탕으로 좌표만 바꿔 720x1280 구성을 만든다 ([names]·[strings] 그대로).
런처는 layout_9x16.txt 가 있는 테마에서만 화면을 세로로 돌릴 수 있게 한다. 높이가 다른 폰(19.5:9 등)은 런처가 세로 좌표를 비례로 맞춤.
Usage: make_portrait_layouts.py <themes 폴더>"""
import os, sys
sys.path.insert(0, os.path.dirname(__file__))
import make_sis_layouts as M
M.GEN = 'make_portrait_layouts.py'

BYEOKGOL = ('세로 화면(9:16, 휴대폰 세로) 구성. 좌표 기준 720x1280', {
    'categories.background': {'rect': '0,0,720,1280', 'fit': 'cover'},
    'categories.battery': {'rect': '600,30,96,20'},
    'categories.title': {'rect': '160,34,400,0', 'size': '34'},
    'categories.count': {'rect': '160,80,400,0', 'size': '22'},
    'categories.position': {'rect': '24,36,0,0'},
    # 기종 카드 3열 x 4행
    'categories.list': {'rect': '40,140,640,1040', 'rows': '4', 'gap': '24,28', 'scroll_mode': 'edge'},
    'categories.hint': {'rect': '360,1228,0,0', 'size': '20'},
    'games.background': {'rect': '0,0,720,1280', 'fit': 'cover'},
    'games.battery': {'rect': '600,20,96,20'},
    'games.title': {'rect': '160,48,400,0', 'logo_rect': '170,16,380,80'},
    'games.prev': {'rect': '24,60,0,0'},
    'games.pager': {'rect': '516,60,180,0'},
    # 사진(영상) 화면 폭 16:9 → 정보 → 목록 판
    'games.media': {'rect': '24,116,672,378'},
    'games.info': {'rect': '24,506,672,170', 'title_size': '24', 'size': '18', 'desc_size': '17'},
    'games.panel': {'rect': '0,690,720,520'},
    'games.list': {'rect': '24,698,672,500', 'rows': '11', 'row_height': '44', 'size': '24'},
    'games.counter': {'rect': '24,1236,0,0', 'size': '17'},
    'games.hint': {'rect': '420,1238,0,0', 'size': '15'},
})

ARCHIVE = ('세로 화면(9:16, 휴대폰 세로) 구성. 좌표 기준 720x1280', {
    'categories.footline': {'rect': '24,1196,672,1'},
    'categories.hint': {'rect': '360,1222,0,0', 'size': '18'},
    'games.footline': {'rect': '24,1196,672,1'},
    'games.hint': {'rect': '360,1222,0,0', 'size': '17'},
    'categories.title': {'rect': '24,96,672,80', 'size': '58'},
    'categories.count': {'rect': '26,186,480,26'},
    'categories.position': {'rect': '546,188,150,24'},
    # 기종 사진 캐러셀: 세로 방향 (▲▼ 로 이동, 가운데 420)
    'categories.list': {'rect': '0,230,720,910', 'direction': 'vertical', 'item_size': '400,400', 'spacing': '330', 'visible_items': '3'},
    'strings': {'hint.categories': '[A] 열기  [B] 종료  [X] BGM  [Y] 옵션  ▲▼ 선택'},
    'strings.en': {'hint.categories': '[A] Open  [B] Exit  [X] BGM  [Y] Options  ▲▼ Select'},
    'games.title': {'rect': '24,70,672,62'},
    'games.total': {'rect': '530,138,166,24'},
    'games.midline': {'rect': '24,170,672,1'},
    # 화면 사진(영상) 폭 가득 16:9, 그 아래 제목·정보·박스
    'games.screen': {'rect': '24,186,672,378'},
    'games.selected_title': {'rect': '24,580,500,62', 'size': '24'},
    'games.metadata': {'rect': '24,648,500,24', 'size': '16'},
    'games.cover': {'rect': '556,580,140,140'},
    'games.position': {'rect': '24,690,200,24', 'align': 'left'},
    'games.tab_all': {'rect': '24,736,60,30', 'size': '20'},
    'games.underline_all': {'rect': '24,768,44,3'},
    'games.tab_fav': {'rect': '104,736,100,30', 'size': '20'},
    'games.underline_fav': {'rect': '104,768,80,3'},
    'games.tab_recent': {'rect': '224,736,110,30', 'size': '20'},
    'games.underline_recent': {'rect': '224,768,86,3'},
    'games.collection': {'rect': '360,744,336,20'},
    # 목록: 줄 높이 44 (손가락으로도 고르기 쉽게)
    'games.list': {'rect': '24,786,672,396', 'rows': '9', 'row_height': '44', 'size': '21'},
    'games.list.rule': {'rect': '0,43,672,1'},
    'games.list.number': {'rect': '12,0,40,44', 'size': '15'},
    'games.list.name': {'rect': '60,0,570,44', 'size': '21'},
    'games.list.favorite': {'rect': '640,0,26,44', 'size': '19'},
})

def main(themes):
    for t, (header, edits) in (('ByeokgolKim', BYEOKGOL), ('ArchivePlay', ARCHIVE)):
        src = open(os.path.join(themes, t, 'layout_1x1.txt'), encoding='utf-8', newline='').read()
        out = M.apply(src, header, edits)
        nl = '\r\n' if '\r\n' in out else '\n'
        lines = []
        for ln in out.split(nl):
            if ln.startswith('canvas ='): continue  # 캔버스를 정하면 높이 맞춤을 안 함 → 런처 기본(720x1280 + 높이 맞춤)
            if ln.startswith('#') and ('0.8~1.25' in ln or '720x720' in ln): continue  # 1:1 설명 줄
            lines.append(ln)
        out = nl.join(lines).replace('정사각 화면(1:1) 구성', '세로 화면(9:16) 구성')
        open(os.path.join(themes, t, 'layout_9x16.txt'), 'w', encoding='utf-8', newline='').write(out)
        print(t, 'layout_9x16.txt')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'themes')
