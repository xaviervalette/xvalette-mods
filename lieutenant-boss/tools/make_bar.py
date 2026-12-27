# The lieutenant's health bar: the plan of the last boss's (a portrait in a ring, a riveted steel
# frame, a blue end piece), all drawn here. Out: assets/bar_*.rgba = width, height (u32), RGBA rows.
import struct, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
OUT = Path(__file__).parent.parent / "assets"
S, UP = 3, 4                       # pixels a unit (1/448 of the picture's height), then drawn larger
W, H = 314, 56                     # units; its left and top are x 122, y 382.5 of the 512 x 448 picture
K = S * UP
def new(): return Image.new("RGBA", (W * K, H * K), (0, 0, 0, 0))
def u(x): return (x - 122) * 7 / 6  # from the 4:3 picture's x to units
def v(y): return y - 382.5
def rect(d, x0, y0, x1, y1, c): d.rectangle([x0 * K, y0 * K, x1 * K - 1, y1 * K - 1], fill=c)
def poly(d, pts, c): d.polygon([(x * K, y * K) for x, y in pts], fill=c)

L, R, T, B = u(160), u(376), v(400), v(420.6)      # the hollow the health is in
back = new(); d = ImageDraw.Draw(back)
rect(d, L, v(394), u(380), v(428), (12, 16, 20, 255)); rect(d, L, T, R, B, (44, 49, 53, 255))
rect(d, L, T, R, T + 1, (24, 27, 30, 255)); rect(d, L, v(412.5), R, v(413.6), (24, 27, 30, 255))

front = new(); d = ImageDraw.Draw(front)
rect(d, L, v(406.6), R, v(409), (225, 238, 240, 165))                      # the light along the glass
for x, r, a in ((u(371), 2.6, 235), (u(371), 1.4, 255), (u(363.5), .9, 220)):
    d.ellipse([(x - r) * K, (v(407.8) - r) * K, (x + r) * K, (v(407.8) + r) * K], fill=(228, 240, 246, a))
steel, dark, light, seam = (40, 56, 62, 255), (10, 16, 20, 255), (176, 192, 198, 255), (108, 124, 146, 255)
for top in (True, False):
    y = (lambda t: v(393.8) + t) if top else (lambda t: v(427.9) - t)
    band = lambda x0, x1, a, b, c: rect(d, x0, min(y(a), y(b)), x1, max(y(a), y(b)), c)
    band(L, u(380), 0, 7.4, dark); band(L, u(380), .3, 1.4 if top else 1.1, light if top else seam); band(L, u(380), 1.4, 5.6, steel); band(L, u(380), 6.4, 7.4, (4, 8, 10, 255))
    for i in range(6):
        x = u(190 + i * 32)                                                # a notch, and a slot after it
        poly(d, [(x - 3.4, y(0)), (x + 3.4, y(0)), (x, y(3))], (0, 0, 0, 255))
        poly(d, [(x - 3.2, y(7.4)), (x + 3.2, y(7.4)), (x + 1.8, y(9.2)), (x - 1.8, y(9.2))], (20, 28, 32, 255) if top else (150, 164, 176, 255))
        band(x + 6, x + 27, 2.8, 5, dark); band(x + 7, x + 26, 3.9, 4.8, seam); band(x + 25, x + 26, 2.9, 4.8, seam)
navy, edge = (26, 34, 104, 255), (92, 108, 176, 255)
e0, e1, y0, y1 = u(374.5), u(388), v(393.8), v(427.9)
poly(d, [(e0 - 12, y0), (e1 - 5, y0), (e1, y0 + 6), (e1, y1 - 6), (e1 - 5, y1), (e0 - 12, y1), (e0 - 12, y1 - 7), (e0, y1 - 7), (e0, y0 + 7), (e0 - 12, y0 + 7)], navy)
poly(d, [(e0, y0), (e1 - 5, y0), (e1, y0 + 6), (e1 - 1.2, y0 + 6.5), (e1 - 5.6, y0 + 1.3), (e0, y0 + 1.3)], edge)
for i in range(3):
    for a, b in ((y0, y0 + 6.4), (y1 - 6.4, y1)): rect(d, e0 - 11 + i * 4, a, e0 - 9.4 + i * 4, b, (150, 162, 206, 255))
rect(d, e0 - 1.4, T - .6, e0, B + .6, (156, 164, 186, 255))
for i in range(5):
    y = v(401.4) + i * 4.4
    rect(d, e0 + 4, y, e0 + 10, y + 1.5, (222, 226, 236, 255)); rect(d, e0 + 5, y + 1.5, e0 + 9, y + 2.6, (206, 44, 40, 255))

# The portrait: his head, traced by hand on a grid of 960 x 1020.
cx, cy, rx, ry = u(147.6), v(410.6), 28, 26.4
def ell(d, m, c): d.ellipse([(cx - rx + m) * K, (cy - ry + m) * K, (cx + rx - m) * K, (cy + ry - m) * K], fill=c)
for m, c in ((0, (18, 22, 58, 255)), (.7, (72, 86, 150, 255)), (1.5, (128, 142, 190, 255)), (2.8, (62, 74, 138, 255)), (3.8, (14, 16, 26, 255))): ell(d, m, c)
face = new(); f = ImageDraw.Draw(face); z = 47 / 930
P = lambda pts, c: poly(f, [(cx + (x - 478) * z, cy + (y - 520) * z) for x, y in pts], c)
ell(f, 3.8, (16, 20, 30, 255))
P([(-60, 1100), (-60, 640), (60, 560), (900, 560), (1020, 640), (1020, 1100)], (22, 25, 30, 255))
P([(-60, 1100), (20, 700), (60, 700), (20, 1100)], (196, 146, 30, 255)); P([(980, 1100), (900, 700), (940, 700), (1020, 1100)], (196, 146, 30, 255))
P([(330, 80), (485, 62), (650, 85), (745, 300), (775, 385), (720, 510), (270, 490), (200, 545), (160, 435), (232, 305)], (126, 136, 126, 255))
P([(500, 260), (745, 300), (775, 385), (720, 510), (480, 480)], (92, 102, 104, 255))
P([(165, 432), (470, 440), (740, 432), (715, 490), (270, 490), (200, 545)], (160, 168, 150, 255))
P([(330, 80), (485, 62), (650, 85), (745, 300), (640, 262), (530, 235), (470, 275), (400, 262), (300, 275), (228, 310)], (30, 34, 32, 255))
P([(340, 90), (485, 72), (640, 95), (655, 130), (485, 108), (325, 125)], (66, 74, 68, 255))
P([(232, 310), (300, 270), (400, 258), (478, 282), (530, 240), (640, 262), (748, 312), (700, 312), (600, 292), (478, 318), (380, 292), (290, 300)], (8, 10, 10, 255))
P([(170, 520), (270, 485), (690, 490), (810, 575), (580, 612), (250, 590), (140, 606)], (6, 8, 10, 255))
P([(80, 636), (140, 604), (250, 586), (440, 592), (570, 614), (700, 596), (806, 574), (872, 655), (862, 740), (830, 828), (742, 910), (600, 940), (460, 952), (310, 930), (175, 896), (98, 806), (78, 725)], (116, 126, 126, 255))
P([(80, 640), (140, 606), (250, 588), (440, 594), (570, 616), (700, 598), (806, 576), (830, 606), (700, 640), (570, 658), (440, 636), (250, 630), (100, 680)], (166, 176, 172, 255))
P([(110, 815), (460, 868), (830, 815), (742, 910), (600, 940), (460, 952), (310, 930), (175, 896)], (74, 84, 90, 255))
for x, y in ((185, 690), (330, 700), (585, 712), (750, 680)): P([(x - 17, y), (x, y - 17), (x + 17, y), (x, y + 17)], (52, 60, 64, 255))
for e in ([(262, 338), (320, 306), (400, 306), (448, 334), (410, 386), (340, 386)], [(505, 330), (560, 310), (640, 314), (690, 344), (630, 384), (545, 382)]): P(e, (60, 4, 6, 255))
glow = face.copy(); g = f
for e in ([(278, 338), (330, 316), (392, 316), (436, 335), (400, 374), (345, 375)], [(515, 334), (565, 320), (632, 324), (672, 344), (620, 374), (552, 372)]): P(e, (255, 48, 40, 255))
P([(318, 340), (350, 328), (392, 330), (370, 350)], (255, 150, 120, 255)); P([(550, 340), (580, 330), (620, 334), (598, 352)], (255, 150, 120, 255))
P([(605, 596), (700, 480), (762, 530), (690, 584)], (176, 160, 104, 255)); P([(695, 470), (760, 386), (852, 470), (782, 540)], (48, 56, 52, 255)); P([(757, 420), (800, 390), (848, 430), (800, 478)], (206, 152, 40, 255))
P([(810, 420), (858, 360), (886, 378), (826, 430)], (30, 30, 24, 255)); P([(846, 342), (896, 342), (896, 392), (846, 392)], (255, 60, 30, 255))
mask = Image.new("L", face.size, 0); ell(ImageDraw.Draw(mask), 3.8, 255)
face.putalpha(Image.composite(face.getchannel("A"), Image.new("L", face.size, 0), mask))
front.alpha_composite(face); d = ImageDraw.Draw(front)
d.arc([(cx - rx + 4) * K, (cy - ry + 4) * K, (cx + rx - 4) * K, (cy + ry - 4) * K], 180, 300, fill=(150, 165, 210, 120), width=K // 2)

def save(name, im):
    # Colours go under the clear parts too, so that no dark fringe shows when it is smoothed.
    im = im.resize((W * S, H * S), Image.LANCZOS)
    (OUT / name).write_bytes(struct.pack("<II", *im.size) + im.tobytes())
    return im
a, b = save("bar_back.rgba", back), save("bar_front.rgba", front)
if len(sys.argv) > 1:              # a look at it, with some health
    s = Image.new("RGBA", a.size, (90, 66, 44, 255)); s.alpha_composite(a)
    ImageDraw.Draw(s).rectangle([L * S, T * S, (L + (R - L) * .7) * S, B * S], fill=(161, 252, 25, 255))
    s.alpha_composite(b); s.resize((W * S * 2, H * S * 2), Image.BICUBIC).save(sys.argv[1])
