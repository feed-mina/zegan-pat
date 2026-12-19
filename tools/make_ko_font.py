#!/usr/bin/env python3
"""K10 펫 한글 글꼴 만들기.

K10 기본 글꼴에는 한글이 없다. 그래서 한글을 미리 점 그림(1비트 비트맵)으로 바꿔
firmware/k10_pet/ko_font.h 에 넣는다. 메모리 카드 없이 프로그램 안에서 그린다.

  - 16 크기: GNU Unifont (SIL OFL 1.1 / GPL+글꼴 예외). 영어·숫자 + 자주 쓰는 한글 2350자 전부
           → 서버에서 오는 정류장·구간 이름도 보인다.
  - 24 크기: 문천이 정흑(WenQuanYi Zen Hei, GPL+글꼴 예외). 영어·숫자 + 프로그램 글에 쓴 한글만.

쓰는 법 (글을 바꾼 뒤 한 번):
    python3 tools/make_ko_font.py
필요한 것: Python 3, Pillow, 위 두 글꼴 (리눅스: fonts-unifont, fonts-wqy-zenhei)
"""
import re, sys, pathlib
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
FW = ROOT / 'firmware' / 'k10_pet'
OUT = FW / 'ko_font.h'
F16_PATH = '/usr/share/fonts/opentype/unifont/unifont.otf'
F24_PATH = '/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc'

def literals():
    """프로그램 파일의 "..." 글자들 (// 주석 안은 뺀다)."""
    chars = set()
    for p in sorted(FW.glob('*.h')) + sorted(FW.glob('*.ino')):
        if p.name in ('ko_font.h', 'secrets.h', 'secrets.example.h', 'config.h'):
            continue
        for line in p.read_text(encoding='utf-8').splitlines():
            buf, inside, esc, i = '', False, False, 0
            while i < len(line):
                c = line[i]
                if not inside and line.startswith('//', i):
                    break
                if inside:
                    if esc: esc = False
                    elif c == '\\': esc = True
                    elif c == '"': inside = False; chars.update(buf); buf = ''
                    else: buf += c
                elif c == '"':
                    inside = True
                i += 1
    return chars

def ks2350():
    out = []
    for cp in range(0xAC00, 0xD7A4):
        b = chr(cp).encode('cp949')   # 완성형 2350자 = cp949 의 B0A1~C8FE 구역
        if 0xB0 <= b[0] <= 0xC8 and 0xA1 <= b[1] <= 0xFE:
            out.append(cp)
    return out

def render(font, cps, cell_top, cell_h):
    glyphs = []
    for cp in cps:
        ch = chr(cp)
        adv = int(round(font.getlength(ch)))
        if adv <= 0:
            continue
        w = max(adv, 1)
        im = Image.new('1', (w, cell_h), 0)
        d = ImageDraw.Draw(im)
        d.fontmode = '1'
        d.text((0, -cell_top), ch, font=font, fill=1)
        bpr = (w + 7) // 8
        data = []
        for y in range(cell_h):
            row = 0
            for x in range(w):
                if im.getpixel((x, y)):
                    row |= 1 << (bpr * 8 - 1 - x)
            data += [(row >> (8 * (bpr - 1 - i))) & 0xFF for i in range(bpr)]
        glyphs.append((cp, w, data))
    return glyphs

def cell(font, cps):
    top, bot = 999, -999
    for cp in cps:
        bb = font.getbbox(chr(cp))
        if bb[2] > bb[0]:
            top, bot = min(top, bb[1]), max(bot, bb[3])
    return top, bot - top

def emit(name, glyphs, cell_h):
    lines = [f'static const uint8_t {name}_BITS[] = {{']
    offs, pos = [], 0
    row = []
    for cp, w, data in glyphs:
        offs.append(pos); pos += len(data)
        row += data
        while len(row) >= 24:
            lines.append('  ' + ','.join(str(b) for b in row[:24]) + ',')
            row = row[24:]
    if row:
        lines.append('  ' + ','.join(str(b) for b in row) + ',')
    lines.append('};')
    lines.append(f'static const KoGlyph {name}_GLYPHS[] = {{')
    for (cp, w, data), o in zip(glyphs, offs):
        lines.append(f'  {{0x{cp:04X}, {w}, {o}}},')
    lines.append('};')
    lines.append(f'static const KoFont {name} = {{ {cell_h}, {len(glyphs)}, {name}_GLYPHS, {name}_BITS }};')
    return '\n'.join(lines), pos

def main():
    lit = literals()
    extra = sorted(ord(c) for c in lit if ord(c) > 0x7E)
    ascii_cps = list(range(0x20, 0x7F))
    f16 = ImageFont.truetype(F16_PATH, 16)
    f24 = ImageFont.truetype(F24_PATH, 24)
    cps16 = sorted(set(ascii_cps + ks2350() + extra))
    cps24 = sorted(set(ascii_cps + extra))
    # 글꼴에 없는 글자는 빠진다 (네모로 보인다)
    t16, h16 = 0, 16
    t24, h24 = cell(f24, [ord(c) for c in 'Ag가힣|'])
    g16 = render(f16, cps16, t16, h16)
    g24 = render(f24, cps24, t24, h24)
    a, n16 = emit('KO_FONT16', g16, h16)
    b, n24 = emit('KO_FONT24', g24, h24)
    head = f'''// 자동으로 만든 파일 · 손으로 고치지 않는다 (tools/make_ko_font.py)
// 한글 점 글꼴. 16 크기 {len(g16)}자 ({n16} 바이트, GNU Unifont), 24 크기 {len(g24)}자 ({n24} 바이트, WenQuanYi Zen Hei)
// 글꼴 저작권: GNU Unifont (SIL Open Font License 1.1), WenQuanYi Zen Hei (GPL v2, 글꼴 포함 예외)
#pragma once
#include <stdint.h>

struct KoGlyph {{ uint16_t cp; uint8_t w; uint32_t off; }};
struct KoFont {{ uint8_t h; uint16_t n; const KoGlyph *glyphs; const uint8_t *bits; }};
'''
    OUT.write_text(head + '\n' + a + '\n\n' + b + '\n', encoding='utf-8')
    print(f'{OUT.name}: 16 → {len(g16)} glyphs {n16} B, 24 → {len(g24)} glyphs {n24} B (cell {h24})')

if __name__ == '__main__':
    main()
