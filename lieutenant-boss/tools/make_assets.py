"""Makes every mesh, picture and sound of the mod from nothing (no game data). Run: python3 tools/make_assets.py"""
import json, math, struct, wave, zlib
from pathlib import Path
import numpy as np
OUT = Path(__file__).resolve().parent.parent / "assets"
OUT.mkdir(exist_ok=True)

# ---- pictures ------------------------------------------------------------------------------
def png(name, rgba):
    a = np.clip(rgba * 255, 0, 255).astype(np.uint8)
    h, w = a.shape[:2]
    raw = b"".join(b"\0" + a[y].tobytes() for y in range(h))
    ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    (OUT / name).write_bytes(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 9)) + ch(b"IEND", b""))
def grid(n=256):
    v = (np.arange(n) + .5) / n * 2 - 1
    x, y = np.meshgrid(v, v)
    return x, y, np.hypot(x, y), np.arctan2(y, x)
def white(alpha, light=1.0):
    return np.dstack([np.ones_like(alpha) * light] * 3 + [np.clip(alpha, 0, 1)])
def band(r, at, w): return np.clip(1 - np.abs(r - at) / w, 0, 1)
x, y, r, t = grid()
# where a blow lands: a rim, a dashed ring, a faint fill
png("marker.png", white(band(r, .95, .05) ** .6 + band(r, .78, .05) * (np.sin(t * 12) > 0) * .9 + (r < .95) * .22 + band(r, 0, .1) * .7))
png("glow.png", white(np.clip(1 - r, 0, 1) ** 2))
# the way of a charge: chevrons
u, v = np.meshgrid((np.arange(256) + .5) / 256, (np.arange(256) + .5) / 256 * 2 - 1)
che = ((u * 6 + np.abs(v) * .8) % 1 < .38) * (np.abs(v) < .86) * .75
png("lane.png", white((che + (np.abs(np.abs(v) - .94) < .05) * 1.0 + (np.abs(v) < .94) * .16)))
# the wall of a shockwave: bright at its foot (v 1), gone at its top
u, v = np.meshgrid((np.arange(256) + .5) / 256, (np.arange(64) + .5) / 64)
png("wave.png", white(v ** 1.6 * (.75 + .25 * np.sin(u * 2 * np.pi * 16)) + (v > .9) * .5))
# the shield: a hexagon mesh
u, v = np.meshgrid(np.arange(256) / 256 * 8, np.arange(256) / 256 * 8)
best = np.full(u.shape, 9.); second = best.copy()
for i in range(-1, 10):
    for j in range(-1, 11):
        d = np.hypot(u - (i + .5 * (j % 2)), (v - j * .8889))
        second = np.where(d < best, best, np.minimum(second, d)); best = np.minimum(best, d)
png("shield.png", white(np.clip(1 - (second - best) / .16, 0, 1) * .9 + .12))
png("orb.png", white(np.ones((8, 8))))

# ---- meshes --------------------------------------------------------------------------------
def glb(name, pos, uv, idx, picture):
    pos, uv, idx = np.float32(pos), np.float32(uv), np.uint16(idx).ravel()
    nor = np.float32([[0, 0, 1]] * len(pos))
    parts = [pos.tobytes(), nor.tobytes(), uv.tobytes(), idx.tobytes() + b"\0" * (-idx.nbytes % 4)]
    off = np.cumsum([0] + [len(p) for p in parts]); blob = b"".join(parts)
    views = [dict(buffer=0, byteOffset=int(off[i]), byteLength=len(parts[i]), target=34963 if i == 3 else 34962) for i in range(4)]
    doc = dict(asset=dict(version="2.0", generator="lieutenant-boss"), scene=0, scenes=[dict(nodes=[0])], nodes=[dict(mesh=0)],
        meshes=[dict(primitives=[dict(attributes=dict(POSITION=0, NORMAL=1, TEXCOORD_0=2), indices=3, material=0)])],
        materials=[dict(doubleSided=True, alphaMode="BLEND", pbrMetallicRoughness=dict(baseColorTexture=dict(index=0), metallicFactor=0))],
        textures=[dict(source=0)], images=[dict(uri=picture)], buffers=[dict(byteLength=len(blob))], bufferViews=views,
        accessors=[dict(bufferView=0, componentType=5126, count=len(pos), type="VEC3", min=pos.min(0).tolist(), max=pos.max(0).tolist()),
            dict(bufferView=1, componentType=5126, count=len(pos), type="VEC3"), dict(bufferView=2, componentType=5126, count=len(pos), type="VEC2"),
            dict(bufferView=3, componentType=5123, count=len(idx), type="SCALAR")])
    j = json.dumps(doc, separators=(",", ":")).encode(); j += b" " * (-len(j) % 4)
    (OUT / name).write_bytes(struct.pack("<4sII", b"glTF", 2, 20 + len(j) + 8 + len(blob)) + struct.pack("<I4s", len(j), b"JSON") + j + struct.pack("<I4s", len(blob), b"BIN\0") + blob)
quad = ([[-1, -1, 0], [1, -1, 0], [1, 1, 0], [-1, 1, 0]], [[0, 1], [1, 1], [1, 0], [0, 0]], [0, 1, 2, 0, 2, 3])
glb("marker.glb", *quad, "marker.png")
glb("glow.glb", *quad, "glow.png")
glb("lane.glb", [[0, -1, 0], [1, -1, 0], [1, 1, 0], [0, 1, 0]], [[0, 1], [1, 1], [1, 0], [0, 0]], [0, 1, 2, 0, 2, 3], "lane.png")
n = 64
p, q, i = [], [], []
for k in range(n + 1):
    a = 2 * math.pi * k / n
    p += [[math.cos(a), math.sin(a), 0], [math.cos(a) * .97, math.sin(a) * .97, 1]]; q += [[k / n, 1], [k / n, 0]]
    if k < n: i += [2 * k, 2 * k + 2, 2 * k + 1, 2 * k + 1, 2 * k + 2, 2 * k + 3]
glb("wave.glb", p, q, i, "wave.png")
def ball(nu, nv, rep):
    p, q, i = [], [], []
    for a in range(nv + 1):
        for b in range(nu + 1):
            th, ph = math.pi * a / nv, 2 * math.pi * b / nu
            p.append([math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph), math.cos(th)]); q.append([b / nu * rep, a / nv * rep / 2])
            if a < nv and b < nu:
                o = a * (nu + 1) + b; i += [o, o + nu + 1, o + 1, o + 1, o + nu + 1, o + nu + 2]
    return p, q, i
glb("shield.glb", *ball(24, 12, 2), "shield.png")
glb("orb.glb", *ball(12, 6, 1), "orb.png")

# ---- sounds (mono, 32 kHz) -----------------------------------------------------------------
R = 32000; rng = np.random.default_rng(4)
def T(s): return np.arange(int(R * s)) / R
def noise(s, cut):
    z = rng.standard_normal(int(R * s)); f = np.fft.rfft(z); k = np.fft.rfftfreq(len(z), 1 / R)
    z = np.fft.irfft(f / (1 + (k / cut) ** 4), len(z)); return z / np.abs(z).max()
def sweep(f0, f1, s, shape=1.0):
    t = T(s); return np.sin(2 * np.pi * np.cumsum(f0 + (f1 - f0) * (t / s) ** shape) / R)
def saw(f0, f1, s):
    t = T(s); ph = np.cumsum(f0 + (f1 - f0) * t / s) / R; return 2 * (ph % 1) - 1
def env(s, a, d): t = T(s); return np.minimum(t / a, 1) * np.exp(-t / d)
def fade(z, s=.02): n = int(R * s); z = z.copy(); z[-n:] *= np.linspace(1, 0, n); return z
def write(name, z, gain=.9):
    z = fade(np.tanh(z * 1.3)); z = z / max(np.abs(z).max(), 1e-6) * gain
    with wave.open(str(OUT / name), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((z * 32767).astype("<i2").tobytes())
write("step.wav", sweep(95, 38, .28, .5) * env(.28, .003, .08) + noise(.28, 900) * env(.28, .002, .03) * .5, .5)
write("slam.wav", sweep(130, 26, .9, .4) * env(.9, .002, .28) * 1.4 + noise(.9, 1500) * env(.9, .002, .14) + noise(.9, 300) * env(.9, .01, .3))
write("wave.wav", noise(.8, 1100) * np.sin(np.pi * T(.8) / .8) ** 2 * .8 + sweep(70, 180, .8) * np.sin(np.pi * T(.8) / .8) * .4, .5)
beep = lambda f, s: np.sign(sweep(f, f, s)) * .35 * env(s, .004, s * .6) + sweep(f, f, s) * env(s, .004, s * .6)
write("warn.wav", np.concatenate([beep(620, .13), beep(820, .13), beep(1040, .22)]), .55)
gr = lambda f0, f1, s: (saw(f0, f1, s) + saw(f0 * 1.01, f1 * .99, s) + .5 * saw(f0 * .5, f1 * .5, s)) * (1 + .6 * np.sin(2 * np.pi * 27 * T(s)))
low = lambda z, c: np.fft.irfft(np.fft.rfft(z) / (1 + (np.fft.rfftfreq(len(z), 1 / R) / c) ** 4), len(z))
write("roar.wav", low(gr(120, 62, 1.3), 900) * np.sin(np.pi * T(1.3) / 1.3) ** .5 + noise(1.3, 700) * .35 * np.sin(np.pi * T(1.3) / 1.3), .85)
write("charge.wav", low(gr(55, 125, 1.0), 700) * np.minimum(T(1.0) * 6, 1) + noise(1.0, 900) * .4 * T(1.0), .75)
write("swing.wav", noise(.35, 2200) * np.sin(np.pi * T(.35) / .35) ** 3, .5)
write("lob.wav", sweep(240, 70, .3, .5) * env(.3, .004, .1) + noise(.3, 1200) * env(.3, .004, .05) * .6, .6)
write("boom.wav", sweep(150, 34, .6, .4) * env(.6, .002, .18) + noise(.6, 2400) * env(.6, .002, .13), .75)
clang = lambda f, s, d: sum(np.sin(2 * np.pi * f * m * T(s)) * np.exp(-T(s) / (d / (1 + i * .5))) * g for i, (m, g) in enumerate([(1, 1), (1.51, .7), (2.33, .6), (3.17, .4), (4.21, .3)]))
write("hit.wav", clang(310, .3, .07) + noise(.3, 4000) * env(.3, .001, .015), .6)
write("ping.wav", clang(980, .45, .13), .4)
write("crash.wav", clang(140, .9, .22) + noise(.9, 2600) * env(.9, .002, .1) + sweep(110, 30, .9, .4) * env(.9, .002, .25), .9)
write("break.wav", noise(.7, 6000) * env(.7, .002, .12) + clang(1300, .7, .16) * .6 + sweep(900, 200, .7) * env(.7, .01, .2) * .5, .7)
write("beam.wav", sweep(300, 1300, .5) * np.sin(np.pi * T(.5) / .5) * .7 + sweep(604, 2611, .5) * np.sin(np.pi * T(.5) / .5) * .3, .4)
write("final.wav", sweep(120, 22, 2.2, .35) * env(2.2, .004, .8) * 1.4 + noise(2.2, 1800) * env(2.2, .004, .4) + noise(2.2, 250) * env(2.2, .02, .9))
write("step2.wav", sweep(82, 33, .3, .5) * env(.3, .003, .09) + noise(.3, 750) * env(.3, .002, .035) * .5, .5)
write("grunt.wav", low(gr(98, 70, .4), 800) * np.sin(np.pi * T(.4) / .4) ** .5 + noise(.4, 700) * .3 * np.sin(np.pi * T(.4) / .4), .6)
print(sorted(p.name for p in OUT.iterdir()))
