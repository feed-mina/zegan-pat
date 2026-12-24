#!/usr/bin/env python3
"""3D 인형 영상에서 배경을 빼고 게임 도트 그림으로 바꿔 firmware/k10_pet/doll_sprites.h 를 만든다.

  python3 tools/make_doll_sprites.py 영상.mp4 [미리보기.png]

필요한 것: ffmpeg, pip install opencv-python-headless numpy
영상은 2026-12-24 에 받은 10초 영상(1280x720, 분홍 배경)에 맞춰져 있다. 다른 영상을 쓰려면 SHOTS 의 시각과 X0, 색 기준을 다시 맞춘다.
눈·입·볼은 여기서 지우고, 프로그램(pet_doll.h)이 그때그때 그린다. 그래서 그림마다 얼굴 자리(가운데 x, y, 기울기)를 함께 적는다.
"""
import os, subprocess, sys, tempfile
import cv2
import numpy as np

CELL, W, H, X0 = 10, 56, 74, 120          # 도트 한 칸 = 영상 10점, 그림 56x74칸, 영상에서 자를 왼쪽 자리
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'firmware', 'k10_pet', 'doll_sprites.h')
# 0 투명 · 1 테두리 · 2~3 머리 · 4~7 옷(어두움→밝음) · 8 얼굴 · 9~10 분홍 · 11 빨강 · 12 흰색 · 13 눈 · 14 입 · 15 혀
PAL = ['000000', '4a2412', '53291f', '7d4230', 'c9791c', 'eba52b', 'ffcb3d', 'ffe27a', 'ffdf8c', 'ff9aa0', 'e8707c', 'e23b3b', 'ffffff', '24130f', '8c1f2a', 'ff7d86']
STEP = 3.75                                # 초당 30장으로 뽑은 영상에서 동작 그림 사이 간격 (0.125초)
SHOTS = [('LEAN', [(2, t) for t in (-13, -7, 0, 7, 13)]),
         ('WAVE', [(4 + round(j * STEP), 0) for j in range(8)]),
         ('JUMP', [(240 + round(j * STEP), 0) for j in range(8)]),
         ('SWAY', [(92 + round(j * STEP), 0) for j in range(8)])]


def ell(n):
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (n, n))


def cut_out(im):
    """노란 옷과 갈색 머리만 남긴다."""
    h, s, v = [c.astype(int) for c in cv2.split(cv2.cvtColor(cv2.GaussianBlur(im, (5, 5), 0), cv2.COLOR_BGR2HSV))]
    keep = ((h >= 11) & (h <= 32) & (s > 70) & (v > 70)) | ((v < 110) & (s > 40) & ((h < 20) | (h > 170)))
    m = cv2.morphologyEx(cv2.morphologyEx((keep * 255).astype(np.uint8), cv2.MORPH_OPEN, ell(19)), cv2.MORPH_CLOSE, ell(25))
    _, lab, st, _ = cv2.connectedComponentsWithStats(m)
    m = ((lab == 1 + st[1:, 4].argmax()) * 255).astype(np.uint8)
    edge, _ = cv2.findContours(m, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    cv2.drawContours(m, edge, -1, 255, -1)
    return m


def tilt_head(im, m, deg):
    """목 위만 deg 도 기울인다 (목에서는 부드럽게 이어지게)."""
    h, w = m.shape
    px, py = X0 + 26.5 * CELL, 445.0
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    s = np.clip((py + 25 - yy) / 70, 0, 1)
    a = -np.radians(deg) * s * s * (3 - 2 * s)
    dx, dy = xx - px, yy - py
    sx = (px + dx * np.cos(a) - dy * np.sin(a)).astype(np.float32)
    sy = (py + dx * np.sin(a) + dy * np.cos(a)).astype(np.float32)
    return cv2.remap(im, sx, sy, cv2.INTER_LINEAR), ((cv2.remap(m, sx, sy, cv2.INTER_LINEAR) > 127) * 255).astype(np.uint8)


def find_cheeks(im, m):
    h = cv2.cvtColor(cv2.GaussianBlur(im, (9, 9), 0), cv2.COLOR_BGR2HSV).astype(int)
    p = ((h[..., 0] < 9) | (h[..., 0] > 168)) & (h[..., 1] > 75) & (h[..., 1] < 175) & (h[..., 2] > 165) & (m > 0)
    n, _, st, c = cv2.connectedComponentsWithStats(cv2.morphologyEx(p.astype(np.uint8), cv2.MORPH_OPEN, ell(15)))
    rows = np.where(m.any(1))[0]
    top, tall = rows[0], rows[-1] - rows[0]
    b = sorted(((st[i, 4], *c[i]) for i in range(1, n) if st[i, 4] > 600 and top + .36 * tall < c[i][1] < top + .66 * tall), reverse=True)[:2]
    if len(b) != 2:
        raise SystemExit('볼 두 개를 못 찾았다')
    return sorted(b, key=lambda q: q[1])


def sprite(im, deg):
    m = cut_out(im)
    if deg:
        im, m = tilt_head(im, m, deg)
    hsv = cv2.cvtColor(cv2.medianBlur(cv2.bilateralFilter(cv2.medianBlur(im, 7), 9, 40, 9), 9), cv2.COLOR_BGR2HSV)
    g = np.zeros((H, W), np.uint8)
    for y in range(H - 2):
        for x in range(W - 2):
            box = np.s_[y * CELL:(y + 1) * CELL, X0 + x * CELL:X0 + (x + 1) * CELL]
            if m[box].size == 0 or m[box].mean() < 128:
                continue
            hh, ss, vv = np.median(hsv[box][m[box] > 0], 0)
            if vv < 112 and (hh < 16 or hh > 165): k = 2 if vv < 62 else 3
            elif (hh < 8 or hh > 168) and ss > 165: k = 11
            elif (hh < 10 or hh > 165) and ss > 70 and vv > 120: k = 9 if vv > 185 else 10
            elif ss < 55 and vv > 170: k = 12
            else: k = 7 if vv > 232 else 6 if vv > 196 else 5 if vv > 158 else 4
            g[y + 1, x + 1] = k
    # 얼굴 자리는 볼 두 개로 정한다. 영상 속 눈·입은 지운다
    (_, x1, y1), (_, x2, y2) = find_cheeks(im, m)
    cx, cy, tilt = ((x1 + x2) / 2 - X0) / CELL + 1, (y1 + y2) / 2 / CELL + 1, (y2 - y1) / (x2 - x1)
    yy, xx = np.mgrid[0:H, 0:W]
    u, v = xx - cx, yy - cy - (xx - cx) * tilt
    g[((u / 11.6) ** 2 + ((v + 1.6) / 8.2) ** 2 <= 1) & (g > 0) & ~((v < -5.6) & np.isin(g, (2, 3)))] = 8
    n, lab, st, _ = cv2.connectedComponentsWithStats(np.isin(g, (2, 3)).astype(np.uint8), connectivity=8)
    for j in range(1, n):
        if st[j, 4] < 14: g[lab == j] = 8                       # 눈썹 찌꺼기
    pink = ((u / 14.5) ** 2 + ((v + 1.5) / 10) ** 2 <= 1) & np.isin(g, (9, 10, 11)) & (u < 11.2)
    g[pink] = np.where(np.abs(u[pink]) > 11.4, 5, 8)
    g[(yy < int(cy - 14)) & (g == 11) & (xx < cx + 11)] = 10     # 귀 안쪽은 빨강이 아니라 진한 분홍
    for _ in range(2):                                           # 혼자 튀는 칸 지우기
        q = g.copy()
        for y in range(1, H - 1):
            for x in range(1, W - 1):
                near = [g[y - 1, x], g[y + 1, x], g[y, x - 1], g[y, x + 1]]
                if 4 <= g[y, x] <= 7 and g[y, x] not in near and all(near): q[y, x] = np.bincount(near).argmax()
        g = q
    solid = (g > 0).astype(np.uint8)
    g[(cv2.dilate(solid, cv2.getStructuringElement(cv2.MORPH_CROSS, (3, 3))) > 0) & (solid == 0)] = 1
    return g, (cx, cy, tilt)


def main():
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-i', sys.argv[1], '-vf', 'fps=30,crop=771:720:255:0', d + '/%04d.png'], check=True)
        got = [(name, [sprite(cv2.imread(f'{d}/{i:04d}.png'), deg) for i, deg in shots]) for name, shots in SHOTS]
    lines, faces, first = [], [], 0
    head = [f'// 도트 인형 그림. tools/make_doll_sprites.py 가 만든 파일이라 손으로 고치지 않는다.',
            f'// 한 칸 = 색 번호 하나(4비트, 두 칸이 한 바이트). 0 = 투명. DOLL_FACE = 얼굴 가운데 x, y 와 기울기 (모두 100배)',
            '#pragma once', f'static const int DOLL_W = {W}, DOLL_H = {H};']
    for name, frames in got:
        head.append(f'static const int DOLL_{name} = {first}, DOLL_{name}_N = {len(frames)};')
        for g, fc in frames:
            a = g.ravel()
            lines.append('  {' + ','.join(str(int(b)) for b in (a[0::2] << 4) | a[1::2]) + '},')
            faces.append('{' + ', '.join(str(round(float(z) * 100)) for z in fc) + '}')
        first += len(frames)
    head.append('static const uint32_t DOLL_PAL[16] = {' + ', '.join('0x' + p for p in PAL) + '};')
    head.append(f'static const int16_t DOLL_FACE[{first}][3] = {{' + ', '.join(faces) + '};')
    head.append(f'static const uint8_t DOLL_PIX[{first}][{W * H // 2}] = {{')
    open(OUT, 'w', encoding='utf-8').write('\n'.join(head + lines + ['};', '']))
    print(f'그림 {first}장, {first * W * H // 2}바이트 → {os.path.normpath(OUT)}')
    if len(sys.argv) > 2:
        pal = np.array([[int(p[i:i + 2], 16) for i in (4, 2, 0)] for p in PAL], np.uint8)
        pal[0] = (232, 243, 245)
        cv2.imwrite(sys.argv[2], np.vstack([np.hstack([cv2.resize(pal[g], None, fx=3, fy=3, interpolation=0) for g, _ in (fr + fr)[:8]]) for _, fr in got]))


if __name__ == '__main__':
    main()
