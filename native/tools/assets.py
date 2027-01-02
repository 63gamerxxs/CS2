#!/usr/bin/env python3
"""Bakes native/assets from two npm packages of free assets. Usage: assets.py <dir holding the unpacked packages>
  npm pack com.mavrodiev.asset-library   -> <dir>/textures   (only its CC0 ambientCG / Poly Haven textures are used)
  npm pack ara3d-data                    -> <dir>/humans     (MakeHuman body and clothes, CC0)
"""
import gzip, json, struct, sys, os
import numpy as np
from PIL import Image, ImageFilter

src, out = sys.argv[1], os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets')
TEX, HUM = os.path.join(src, 'textures', 'package', 'Textures'), os.path.join(src, 'humans', 'package', 'assets')
S = 512

# ---- surfaces: one vertical strip per map, in the order of the layer enum in gfx.h -------------------------------
def amb(n): return (f'ambientCG/{n}/{n}_1K-JPG_Color.jpg', f'ambientCG/{n}/{n}_1K-JPG_NormalGL.jpg')
def poly(n): return (f'PolyHaven/{n}/{n}_diff_1k.jpg', f'PolyHaven/{n}/{n}_nor_gl_1k.jpg')
LAYERS = [(poly('coast_sand_01'), 1), (amb('PavingStones038'), 1), (poly('plaster_grey_04'), 1), (amb('Bricks060'), 1), (amb('Bricks051'), .9),
          (amb('Wood048'), 1), (amb('Metal041A'), 1), (amb('PaintedPlaster004'), .6), (amb('Fabric019'), 1), (amb('Concrete034'), .35),
          (poly('leafy_grass'), 1), (amb('Metal032'), .5), (None, 0)]
color, normal, height, smooth = [], [], [], []
for files, strength in LAYERS:
    if not files:
        color.append(np.full((S, S, 3), 128, np.uint8)); normal.append(np.tile(np.uint8([128, 128, 255]), (S, S, 1))); height.append(np.full((S, S), 255, np.uint8)); smooth.append(np.full((S, S), 90, np.uint8)); continue
    c = np.asarray(Image.open(os.path.join(TEX, files[0])).convert('RGB').resize((S, S), Image.LANCZOS), np.float32) / 255
    lin = c ** 2.2
    lum = lin @ np.float32([.2126, .7152, .0722])
    # keep the photo's variation but drop its overall colour, so each map's palette can tint it
    ratio = (lum / lum.mean())[..., None] + .45 * (lin / lin.reshape(-1, 3).mean(0) - (lum / lum.mean())[..., None])
    ratio = 1 + (np.clip(ratio, 0, 3.9) - 1) * strength
    color.append(np.uint8(np.clip(np.sqrt(ratio) * 127.5, 0, 255)))
    normal.append(np.asarray(Image.open(os.path.join(TEX, files[1])).convert('RGB').resize((S, S), Image.LANCZOS)))
    ao = os.path.join(TEX, files[0].replace('_Color.jpg', '_AmbientOcclusion.jpg').replace('_diff_1k', '_ao_1k'))
    height.append(np.asarray(Image.open(ao).convert('L').resize((S, S), Image.LANCZOS)) if os.path.exists(ao) else np.full((S, S), 255, np.uint8))
    ms = os.path.join(TEX, os.path.dirname(files[0]), os.path.basename(os.path.dirname(files[0])) + '_MetallicSmoothness.png')
    if os.path.exists(ms): smooth.append(np.asarray(Image.open(ms).convert('RGBA').getchannel('A').resize((S, S), Image.LANCZOS)))
    else: smooth.append(np.uint8(np.clip((1 - lum / max(lum.max(), 1e-6)) * 110 + 20, 0, 255)))   # no map: darker grain is a little shinier
Image.fromarray(np.vstack(smooth)).save(f'{out}/smooth.jpg', quality=85)
Image.fromarray(np.vstack(height)).save(f'{out}/height.jpg', quality=88)
Image.fromarray(np.vstack(color)).save(f'{out}/color.jpg', quality=88)
Image.fromarray(np.vstack(normal)).save(f'{out}/normal.jpg', quality=90)

# ---- people ------------------------------------------------------------------------------------------------------
def pack(path):
    d = gzip.decompress(open(path, 'rb').read()); n = struct.unpack('<I', d[4:8])[0]
    head = json.loads(d[8:8 + n]); types = {'Float32Array': '<f4', 'Uint32Array': '<u4', 'Uint8Array': 'u1', 'Int32Array': '<i4', 'Uint16Array': '<u2', 'Int16Array': '<i2'}
    return head['meta'], {a['name']: np.frombuffer(d, types[a['type']], a['length'], 8 + n + a['offset']) for a in head['arrays']}, head

meta, base, _ = pack(f'{HUM}/base.pack')
pos = base['positions'].reshape(-1, 3).astype(np.float32).copy()
tm, ta, _ = pack(f'{HUM}/targets.pack')
def morph(name, weight):
    start, count, scale = tm['targets'][name]; r = slice(start, start + count)
    delta = np.stack([(ta[x + 'lo'][r].astype(np.uint16) | (ta[x + 'hi'][r].astype(np.uint16) << 8)).astype(np.int16) for x in 'xyz'], 1)
    pos[ta['idx'][r].astype(np.int64)] += delta.astype(np.float32) * scale * weight
for n in ('caucasian-male-young', 'african-male-young', 'asian-male-young'): morph('macrodetails/' + n, 1 / 3)
for n in tm['targets']:
    if n.startswith('macrodetails/universal-male-young-maxmuscle-averageweight'): morph(n, 1)

bones = meta['bones']; joints = meta['joints']
def joint(key): return pos[joints[key]].mean(0)
# close the open A-pose hands into a grip, finger joint by finger joint (tips first)
def vertex_weight(names):
    ids = {i for i, b in enumerate(bones) if b['name'] in names}
    return np.float32([sum(base['wVal'][k] for k in range(base['wOff'][v], base['wOff'][v + 1]) if base['wBone'][k] in ids) for v in range(len(pos))])
def head_of(name): return joint(next(b for b in bones if b['name'] == name)['head'])
for s in 'RL':
    along = head_of(f'finger3-1.{s}') - head_of(f'wrist.{s}')
    palm = np.cross(along, head_of(f'finger2-1.{s}') - head_of(f'finger5-1.{s}')); palm /= np.linalg.norm(palm)
    if palm @ np.float32([-1 if s == 'R' else 1, -1, 0]) * (1 if head_of(f'wrist.R')[0] > 0 else -1) < 0 and palm[1] > 0: palm = -palm
    for f in range(1, 6):
        angles = (10, 30, 30) if f == 1 else (35, 50, 30) if f == 2 else (60, 75, 45)
        for seg in (3, 2, 1):
            pivot = head_of(f'finger{f}-{seg}.{s}')
            d = head_of(f'finger{f}-{min(seg + 1, 3)}.{s}') - pivot if seg < 3 else pivot - head_of(f'finger{f}-2.{s}')
            axis = np.cross(d, palm); axis /= np.linalg.norm(axis)
            w = np.clip(vertex_weight([f'finger{f}-{x}.{s}' for x in range(seg, 4)]), 0, 1)
            a = np.radians(angles[seg - 1]) * w[:, None]; r = pos - pivot
            pos = np.float32(pivot + r * np.cos(a) + np.cross(axis, r) * np.sin(a) + axis * (r @ axis)[:, None] * (1 - np.cos(a)))

# game skeleton: 0 hips, 1 chest, 2 head, then per side (right, left): upper arm, forearm, thigh, shin
def group(name):
    side = 0 if name.endswith('.R') else 1
    if name.startswith(('upperarm', 'shoulder')): return 3 + side * 4
    if name.startswith(('lowerarm', 'wrist', 'finger', 'metacarpal')): return 4 + side * 4
    if name.startswith(('upperleg', 'pelvis')) and name.endswith(('.L', '.R')): return 5 + side * 4 if name.startswith('upperleg') else 0
    if name.startswith(('lowerleg', 'foot', 'toe')): return 6 + side * 4
    if name.startswith(('spine01', 'spine02', 'spine03', 'clavicle', 'breast')): return 1
    if name.startswith(('root', 'spine04', 'spine05')): return 0
    return 2
G = np.array([group(b['name']) for b in bones])
W = np.zeros((len(pos), 11), np.float32)
for v in range(len(pos)):
    for k in range(base['wOff'][v], base['wOff'][v + 1]): W[v, G[base['wBone'][k]]] += base['wVal'][k]

# rest joints the engine needs: pivot of each bone and, for limbs, where it ends
def bj(name, end='head'): return joint(next(b for b in bones if b['name'] == name)[end])
J = [bj('spine05'), bj('spine03'), bj('neck01')]
for s in 'RL': J += [bj(f'upperarm01.{s}'), bj(f'lowerarm01.{s}'), bj(f'upperleg01.{s}'), bj(f'lowerleg01.{s}')]
E = [J[1], J[2], J[2] + [0, 1, 0]]
for s in 'RL': E += [bj(f'lowerarm01.{s}'), bj(f'wrist.{s}'), bj(f'lowerleg01.{s}'), bj(f'foot.{s}')]

def proxy(name):
    m, a, _ = pack(f'{HUM}/proxies/{name}.pack')
    refs, w, off = a['refs'].reshape(-1, 3), a['weights'].reshape(-1, 3), a['offsets'].reshape(-1, 3)
    scale = np.array([abs(pos[i, k] - pos[j, k]) / d for k, (i, j, d) in enumerate(m['scale'])], np.float32)
    v = (pos[refs] * w[..., None]).sum(1) + off * scale
    sk = (W[refs] * np.clip(w, 0, None)[..., None]).sum(1)
    return m, a, v, sk

floor = None
def soldier(team):
    global floor
    parts = [('body_male1591', 'skin_young_caucasian_male' if team == 2 else 'skin_middleage_african_male', 0),
             ('outfit_male_worksuit01', 'outfit_male_worksuit01', 1), ('shoes_shoes01', 'outfit_shoes01', 2)]
    loaded = [proxy(p[0]) for p in parts]
    hidden = set()
    for m, a, v, sk in loaded[1:]: hidden.update(a['deleteVerts'].tolist())
    verts, atlas = [], Image.new('RGB', (1024, 1024))
    for slot, ((name, texture, kind), (m, a, v, sk)) in enumerate(zip(parts, loaded)):
        path = f'{HUM}/web/textures/{texture}.jpg'
        t = Image.open(path if os.path.exists(path) else f'{HUM}/textures/{texture}.jpg').convert('RGB')
        if kind == 1:   # recolour the overalls into each team's fatigues, keeping seams and folds
            grey = t.convert('L')
            # keep seams and folds, drop the light shirt under the overalls: one uniform colour
            g = (np.asarray(grey, np.float32) + 4) / (np.asarray(grey.filter(ImageFilter.GaussianBlur(14)), np.float32) + 4)
            g = np.clip(g, .55, 1.35)
            tint = np.float32([122, 104, 72] if team == 1 else [52, 66, 94])
            t = Image.fromarray(np.uint8(np.clip(g[..., None] * tint, 0, 255)))
        if kind == 2: t = Image.fromarray(np.uint8(np.asarray(t, np.float32) * .55))
        atlas.paste(t.resize((512, 512), Image.LANCZOS), ((slot % 2) * 512, (slot // 2) * 512))
        origin = np.float32([(slot % 2) * .5, (slot // 2) * .5])
        uv = a['uvs'].reshape(-1, 2)
        nrm = np.zeros_like(v); faces = []; at = 0
        refs = a['refs'].reshape(-1, 3)
        for size in a['faceSizes'].astype(int):
            f = a['faceVerts'][at:at + size].astype(int); fu = a['faceUVs'][at:at + size].astype(int); at += size
            if kind == 0 and all(int(refs[i][0]) in hidden for i in f): continue
            n = np.cross(v[f[2]] - v[f[0]], v[f[-1]] - v[f[1]])
            nrm[f] += n; faces.append((f, fu))
        nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
        for f, fu in faces:
            for tri in [(0, i, i + 1) for i in range(1, len(f) - 1)]:
                for c in tri:
                    i = f[c]; u = uv[fu[c]]
                    order = np.argsort(sk[i])[::-1][:2]; ww = sk[i][order]; ww = ww / max(ww.sum(), 1e-9)
                    tint = [255, 255, 255]
                    head = sk[i][2] > .5
                    if kind == 0 and team == 1 and head:   # balaclava: everything but a strip around the eyes
                        eye = (bj('eye.R') + bj('eye.L')) / 2
                        if not (abs(v[i][1] - eye[1]) < .28 and v[i][2] > eye[2] - .25): tint = [38, 36, 34]
                    pos_, at_uv = v[i], origin + np.float32([u[0], 1 - u[1]]) * .5
                    if kind == 0 and not head:
                        tint = [82, 78, 68]   # gloves
                        elbow, wrist = (E[3], E[4]) if order[0] in (3, 4) else (E[7], E[8]) if order[0] in (7, 8) else (None, None)
                        if wrist is not None and np.dot(pos_ - elbow, wrist - elbow) / np.dot(wrist - elbow, wrist - elbow) < .9:
                            # a long sleeve: fatigue cloth from the trouser leg, puffed out a little
                            tint, at_uv = [255, 255, 255], np.float32([.5, 0]) + .5 * np.float32([.22 + .1 * ((u[0] * 7) % 1), .78 + .1 * ((u[1] * 7) % 1)])
                            pos_ = pos_ + nrm[i] * .16
                    verts.append((pos_, nrm[i], at_uv, tint, order, ww))
    if floor is None: floor = min(x[0][1] for x in verts)
    top = max(x[0][1] for x in verts)
    k = 1.8 / (top - floor)   # MakeHuman units to metres; the model faces +z and the game -z
    def conv(p):   # broader shoulders and narrower hips than the averaged base body
        y = (p[1] - floor) * k
        wide = 1 + .14 * np.exp(-((y - 1.4) / .14) ** 2) - .09 * np.exp(-((y - .93) / .14) ** 2)
        return np.float32([-p[0] * k * wide, y, -p[2] * k])
    rec = np.zeros(len(verts), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('uv', '<f4', 2), ('c', 'u1', 4), ('bone', 'u1', 2), ('w', 'u1', 2)])
    for i, (p, n, uv, tint, order, ww) in enumerate(verts):
        rec[i] = (conv(p), (-n[0], n[1], -n[2]), uv, tint + [255], order, np.round(ww * 255))
    with open(f'{out}/soldier{team}.bin', 'wb') as f:
        f.write(struct.pack('<I', len(rec)))
        for j, e in zip(J, E): f.write(struct.pack('<6f', *conv(j), *conv(e)))
        f.write(rec.tobytes())
    atlas.save(f'{out}/soldier{team}.jpg', quality=90)
    print('team', team, len(rec) // 3, 'triangles, height', 1.8)

for team in (1, 2): soldier(team)
