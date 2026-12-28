#!/usr/bin/env python3
"""Turns the exported parts (OBJ) into src/part_data.cpp: meshes in the game's vertex format plus icons.

Usage: polywerk export parts.poly.json -o /tmp/parts.obj --triangulate && python3 convert.py /tmp/parts.obj [icon folder]

The part shader reads one UV pair per vertex: x = palette colour, y = surface number. Outlines are
drawn between neighbouring pixels with different surface numbers.
"""
import collections, io, math, os, sys
from PIL import Image, ImageFilter

PARTS = ['small', 'large', 'flood', 'speedo']
PIECES = ['base', 'head', 'needle']
PALETTE = {'body': 64, 'accent': 65, 'dark': 66, 'lens': 130}
ICON_RGB = {'body': (255, 255, 255), 'accent': (255, 212, 95), 'dark': (100, 100, 116), 'lens': (190, 214, 232)}
OUTLINE = (50, 48, 56)
SMOOTH = math.cos(math.radians(35))
FIRST_ID = {'base': 10, 'head': 32, 'needle': 54}
ID_COUNT = 22


def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a): l = math.sqrt(dot(a, a)); return tuple(c / l for c in a) if l > 1e-9 else (0.0, 0.0, 0.0)


def load(path):
    pos, objects, cur, mat = [], {}, None, None
    for line in open(path):
        f = line.split()
        if not f: continue
        if f[0] == 'v': pos.append((-float(f[1]), float(f[2]), float(f[3])))      # right-handed -> Unity
        elif f[0] == 'o': cur = objects.setdefault(f[1], [])
        elif f[0] == 'usemtl': mat = f[1]
        elif f[0] == 'f':
            i = [int(x.split('/')[0]) - 1 for x in f[1:]]
            for k in range(1, len(i) - 1): cur.append((mat, (i[0], i[k + 1], i[k])))
    return pos, objects


def build(pos, tris, first):
    """Splits a triangle list into smooth surfaces and returns vertices, normals, uvs and indices."""
    faces = []
    for mat, t in tris:
        p = [tuple(round(c, 4) for c in pos[i]) for i in t]
        n = cross(sub(p[1], p[0]), sub(p[2], p[0]))
        if dot(n, n) > 1e-14: faces.append((mat, p, norm(n), n))
    edges = collections.defaultdict(list)
    for i, f in enumerate(faces):
        for k in range(3): edges[frozenset((f[1][k], f[1][(k + 1) % 3]))].append(i)
    parent = list(range(len(faces)))
    def root(i):
        while parent[i] != i: parent[i] = parent[parent[i]]; i = parent[i]
        return i
    for l in edges.values():
        for a in l:
            for b in l:
                if a < b and faces[a][0] == faces[b][0] and dot(faces[a][2], faces[b][2]) > SMOOTH: parent[root(a)] = root(b)
    # Neighbouring surfaces must not share a number.
    near = collections.defaultdict(set)
    for l in edges.values():
        for a in l:
            for b in l:
                if root(a) != root(b): near[root(a)].add(root(b))
    ids = {}
    for n, r in enumerate(sorted({root(i) for i in range(len(faces))}, key=lambda r: faces[r][1])):
        k = n * 5 % ID_COUNT
        while any(ids.get(q) == k for q in near[r]): k = (k + 1) % ID_COUNT
        ids[r] = k
    normals = collections.defaultdict(lambda: [0.0, 0.0, 0.0])
    for i, f in enumerate(faces):
        for p in f[1]:
            for c in range(3): normals[(root(i), p)][c] += f[3][c]
    index, v, nrm, uv, idx = {}, [], [], [], []
    for i, f in enumerate(faces):
        for p in f[1]:
            q = (root(i), p)
            if q not in index:
                index[q] = len(v); v.append(p); nrm.append(norm(normals[q])); uv.append((f[0], first + ids[root(i)]))
            idx.append(index[q])
    return v, nrm, uv, idx


def turned(mesh, degrees):
    """The needle points up in the model; the icon shows it at some speed."""
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return ([(x * c + y * s, y * c - x * s, z) for x, y, z in mesh[0]],) + mesh[1:]


def icon(meshes, yaw=-38, pitch=32, size=128, ss=5):
    """Small software renderer: flat colours with dark outlines, like the original inventory icons."""
    S = size * ss
    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
    def view(p):  # the camera looks at the front (-Z) from slightly above
        x, y, z = p; x, z = x * cy + z * sy, -x * sy + z * cy
        return x, y * cp - z * sp, z * cp + y * sp
    pts = [[view(p) for p in m[0]] for m in meshes]
    lo, hi = ([f(p[c] for m in pts for p in m) for c in range(2)] for f in (min, max))
    k = S * 0.88 / max(hi[0] - lo[0], hi[1] - lo[1])
    ox, oy = S / 2 - (lo[0] + hi[0]) / 2 * k, S / 2 + (lo[1] + hi[1]) / 2 * k
    depth, surf, rgb = [1e9] * (S * S), [0] * (S * S), Image.new('RGB', (S, S), OUTLINE)
    px = rgb.load()
    for mi, (m, p) in enumerate(zip(meshes, pts)):
        for t in range(0, len(m[3]), 3):
            i = m[3][t:t + 3]
            (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = ((p[j][0] * k + ox, oy - p[j][1] * k, p[j][2]) for j in i)
            d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
            if abs(d) < 1e-9: continue
            number, colour = mi * 100 + m[2][i[0]][1] + 1, ICON_RGB[m[2][i[0]][0]]
            for Y in range(max(int(min(y0, y1, y2)), 0), min(int(max(y0, y1, y2)) + 2, S)):
                for X in range(max(int(min(x0, x1, x2)), 0), min(int(max(x0, x1, x2)) + 2, S)):
                    qx, qy = X + 0.5 - x2, Y + 0.5 - y2
                    a = ((y1 - y2) * qx + (x2 - x1) * qy) / d
                    b = ((y2 - y0) * qx + (x0 - x2) * qy) / d
                    if a < 0 or b < 0 or a + b > 1: continue
                    z = a * z0 + b * z1 + (1 - a - b) * z2; o = Y * S + X
                    if z < depth[o]: depth[o] = z; surf[o] = number; px[X, Y] = colour
    edge = Image.new('L', (S, S)); ex = edge.load()
    for Y in range(1, S):
        for X in range(1, S):
            o = Y * S + X
            if any(surf[o] != surf[q] or (surf[o] and abs(depth[o] - depth[q]) > 0.12) for q in (o - 1, o - S)): ex[X, Y] = 255
    edge = edge.filter(ImageFilter.MaxFilter(ss | 1))
    solid = Image.new('L', (S, S)); solid.putdata([255 if s else 0 for s in surf])
    out = Image.new('RGBA', (S, S), OUTLINE + (0,))
    out.paste(rgb, (0, 0), solid); out.putalpha(solid); out.paste(OUTLINE + (255,), (0, 0), edge)
    return out.resize((size, size), Image.BOX)


def main():
    pos, objects = load(sys.argv[1])
    out = ['// Generated by models/convert.py from models/parts.poly.json. Do not edit.', '#include "part_data.h"', '']
    meshes, icons = [], []
    def array(kind, name, values):
        out.append(f'static const {kind} {name}[] = {{')
        s = [str(x) for x in values]
        out.extend(','.join(s[i:i + 32]) + ',' for i in range(0, len(s), 32)); out.append('};')
    for name_ in PARTS:
        built = []
        for part in PIECES:
            if f'{name_}_{part}' not in objects: meshes.append('{}'); continue
            m = build(pos, objects[f'{name_}_{part}'], FIRST_ID[part]); built.append(m)
            v, n, uv, idx = m; name = f'{name_}_{part}'
            array('int16_t', name + '_v', (round(c * 10000) for p in v for c in p))
            array('int8_t', name + '_n', (round(c * 127) for p in n for c in p))
            array('uint8_t', name + '_uv', (c for m_, s in uv for c in (PALETTE[m_], s)))
            array('uint16_t', name + '_i', idx)
            meshes.append(f'{{{name}_v, {name}_n, {name}_uv, {name}_i, {len(v)}, {len(idx)}}}')
            print(name, len(v), 'vertices', len(idx) // 3, 'triangles', len({s for _, s in uv}), 'surface numbers')
        if len(built) > 2: built[2] = turned(built[2], 50)
        img = icon(built); buf = io.BytesIO(); img.save(buf, 'PNG', optimize=True)
        if len(sys.argv) > 2: img.save(os.path.join(sys.argv[2], name_ + '_icon.png'))
        array('uint8_t', name_ + '_icon', buf.getvalue()); icons.append(f'{{{name_}_icon, sizeof {name_}_icon}}')
    n = len(PIECES)
    out += [f'const PartMesh kPartMeshes[{len(PARTS)}][{n}] = {{', *(f'    {{{", ".join(meshes[n * i:n * i + n])}}},' for i in range(len(PARTS))), '};',
            f'const PartIcon kPartIcons[{len(PARTS)}] = {{{", ".join(icons)}}};', '']
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'part_data.cpp'), 'w').write('\n'.join(out))


main()
