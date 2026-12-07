#!/usr/bin/env python3
"""스위치속스위치테마(SwitchInSwitch·SwitchInSwitchDark) 화면비별 구성 만들기 (안드로이드판 v1.7).
layout.txt(1280x720)를 그대로 두고, 같은 폴더에 layout_4x3.txt(960x720)·layout_1x1.txt(720x720)를 만든다.
[names]·[strings]·색 등은 layout.txt 그대로 복사하고, 아래 표의 요소 좌표·속성만 바꾼다 (원작자 테마를 고칠 때 다시 실행).
Usage: make_sis_layouts.py <themes 폴더>   (예: themes)"""
import os, re, sys

GEN = 'make_sis_layouts.py'
ROW1 = lambda n: ''.join('{num=%d?1:}' % i for i in range(1, n + 1))  # 맨 윗줄 칸 번호 조건

def variants():
    v = {}
    # ---------------------------------------------------------------- 4:3 (960x720): 가운데 기준 -160, 오른쪽 기준 -320
    v['layout_4x3.txt'] = ('4:3 화면(가로/세로 1.25~1.45, 예: 960x720·1024x768) 구성. 좌표 기준 960x720', {
        'categories.profile': {'rect': '126,41,500,44'},
        'categories.clock': {'rect': '566,43,180,40'},
        'categories.wifi': {'rect': '758,52,28,22'},
        'categories.battery': {'rect': '702,53,200,20'},
        'categories.list': {'rect': '0,193,960,259', 'visible_items': '7', 'edge_margin': '64'},
        'categories.btn1': {'rect': '268,504,100,100'},
        'categories.btn2': {'rect': '376,504,100,100'},
        'categories.btn3': {'rect': '484,504,100,100'},
        'categories.btn4': {'rect': '592,504,100,100'},
        'categories.footline': {'rect': '30,652,900,1'},
        'categories.hint': {'rect': '905,673,0,0', 'size': '18'},
        'games.name': {'rect': '131,30,520,44'},
        'games.lr': {'rect': '915,30,0,44'},
        'games.empty_fav_icon': {'rect': '448,250,64,64'},
        'games.empty_recent_icon': {'rect': '448,250,64,64'},
        'games.empty_title': {'rect': '0,334,960,36'},
        'games.empty_sub': {'rect': '0,378,960,28'},
        'games.sort': {'rect': '915,127,0,26'},
        # 6열 → 5열 (칸 폭 약 168, 원래 174)
        'games.list': {'rect': '40,167,880,452', 'columns': '5'},
        'games.list.balloon_dn': {'rect': '-41,178,250,62', 'visible_if': ROW1(5)},
        'games.list.bt_dn': {'rect': '-29,188,226,48', 'visible_if': ROW1(5)},
        'games.list.balloon_up': {'rect': '-41,-70,250,62', 'hidden_if': ROW1(5)},
        'games.list.bt_up': {'rect': '-29,-70,226,48', 'hidden_if': ROW1(5)},
        'games.list.noart_icon': {'rect': '38,44,40,21'},
        'games.list.noart_title': {'rect': '38,74,92,66'},
        'games.fade': {'rect': '0,592,960,128'},
        'games.footline': {'rect': '30,645,900,1'},
        'games.hint': {'rect': '905,673,0,0', 'size': '18'},
    })
    # ---------------------------------------------------------------- 1:1 (720x720)
    v['layout_1x1.txt'] = ('정사각 화면(가로/세로 0.8~1.25, 예: RG Rotate 720x720) 구성. 좌표 기준 720x720', {
        'categories.avatar': {'rect': '32,35,48,48'},
        'categories.profile': {'rect': '92,39,330,48', 'size': '22'},
        'categories.clock': {'rect': '386,43,150,40', 'size': '22'},
        'categories.wifi': {'rect': '546,52,28,22'},
        'categories.battery': {'rect': '462,53,200,20'},
        # 홈 카드 259 → 240 (가운데 칸 + 양옆이 보이게)
        'categories.list': {'rect': '0,180,720,240', 'item_size': '240,240', 'spacing': '252', 'visible_items': '5', 'edge_margin': '40'},
        'categories.list.name': {'rect': '-100,-50,440,40', 'size': '22'},
        'categories.btn1': {'rect': '178,480,88,88'},
        'categories.btn2': {'rect': '272,480,88,88'},
        'categories.btn3': {'rect': '366,480,88,88'},
        'categories.btn4': {'rect': '460,480,88,88'},
        'categories.footline': {'rect': '24,652,672,1'},
        'categories.console': {'rect': '32,677,50,26'},
        'categories.hint': {'rect': '692,675,0,0', 'size': '16'},
        'games.allsoft': {'rect': '32,32,40,40'},
        'games.name': {'rect': '86,30,420,44', 'size': '24'},
        'games.lr': {'rect': '692,30,0,44', 'size': '17'},
        'games.viewpill': {'rect': '34,122,150,34'},
        'games.viewpill_text': {'rect': '34,122,150,34'},
        'games.empty_fav_icon': {'rect': '328,250,64,64'},
        'games.empty_recent_icon': {'rect': '328,250,64,64'},
        'games.empty_title': {'rect': '0,334,720,36', 'size': '20'},
        'games.empty_sub': {'rect': '0,378,720,28', 'size': '15'},
        'games.sort': {'rect': '686,127,0,26'},
        # 4열 (칸 폭 약 156): 말풍선은 220 폭으로 (오른쪽 끝 칸에서도 화면 안)
        'games.list': {'rect': '34,167,652,452', 'columns': '4'},
        'games.list.balloon_dn': {'rect': '-32,178,220,62', 'visible_if': ROW1(4)},
        'games.list.bt_dn': {'rect': '-22,188,200,48', 'size': '18', 'visible_if': ROW1(4)},
        'games.list.balloon_up': {'rect': '-32,-70,220,62', 'hidden_if': ROW1(4)},
        'games.list.bt_up': {'rect': '-22,-70,200,48', 'size': '18', 'hidden_if': ROW1(4)},
        'games.list.noart_icon': {'rect': '36,44,40,21'},
        'games.list.noart_title': {'rect': '36,74,84,66', 'size': '14'},
        'games.fade': {'rect': '0,592,720,128'},
        'games.footline': {'rect': '24,645,672,1'},
        'games.console': {'rect': '32,677,50,26'},
        'games.hint': {'rect': '692,675,0,0', 'size': '16'},
    })
    return v

def apply(text, header, edits):
    nl = '\r\n' if '\r\n' in text else '\n'
    lines = text.split(nl)
    out, sec, seen = [], None, {}
    def flush_missing():
        # 표에 있는데 원본 구역에 없던 키는 구역 끝에 덧붙임
        if sec in edits:
            for k, val in edits[sec].items():
                if k not in seen.get(sec, set()): out.append(f'{k} = {val}')
    first_comment = True
    for ln in lines:
        m = re.match(r'^\[([^\]]+)\]\s*$', ln)
        if m:
            flush_missing()
            # 앞 구역 끝의 빈 줄 뒤로 미루지 않음 (빈 줄 앞에 붙이려면 out 끝 빈 줄을 옮김)
            sec = m.group(1); seen.setdefault(sec, set()); out.append(ln); continue
        if first_comment and ln.startswith('#') and sec is None:
            out.append(ln.rstrip() + f' — {header}'); first_comment = False
            out.append(f'# tools/{GEN} 로 만든 파일 (안드로이드판 v1.7 부터 읽음, 스위치판·이전 버전은 무시)')
            continue
        km = re.match(r'^(\s*)([\w.]+)\s*=\s*(.*)$', ln)
        if km and sec in edits and km.group(2) in edits[sec]:
            k = km.group(2); seen[sec].add(k)
            out.append(f'{km.group(1)}{k} = {edits[sec][k]}'); continue
        out.append(ln)
    flush_missing()
    # 원본에 없는 구역은 끝에 새로 덧붙임 (새 요소)
    for s in edits:
        if s not in seen:
            out.append(''); out.append(f'[{s}]')
            out += [f'{k} = {v}' for k, v in edits[s].items()]
    return nl.join(out)

def main(themes):
    for t in ('SwitchInSwitch', 'SwitchInSwitchDark'):
        src = open(os.path.join(themes, t, 'layout.txt'), encoding='utf-8', newline='').read()
        for fn, (header, edits) in variants().items():
            open(os.path.join(themes, t, fn), 'w', encoding='utf-8', newline='').write(apply(src, header, edits))
            print(t, fn)

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'themes')
