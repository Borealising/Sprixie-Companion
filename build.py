"""Build and validate a self-contained Peanuts DSMod companion."""

import os, json, subprocess as sp, hashlib, zipfile, zlib, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from math import cos, sin, pi

root = Path(__file__).resolve().parent
os.chdir(root)
out = Path("dist")
out.mkdir(exist_ok=True)
title = "010028600EBDA000"
bid = "635FE25C7CB69847F41B49F19CD9AA8942BF1B500000000000000000"
bid = bid.ljust(64, "0")
version = sys.argv[1] if len(sys.argv) > 1 else "0.3.1"
sdk = os.environ.get("DSMOD_HEADERS", "../sdk")
courses = json.load(open("courses.json", encoding="utf-8"))
hints = json.load(open("hints.json", encoding="utf-8"))
# Stage markers are independent of save records and checklist positions.
for world, last in zip(courses[:12], [5,5,7,5,7,7,7,7,9,7,12,0], strict=True):
    marks = [c[4] for c in world]
    assert len(set(marks)) == len(marks)
    assert [int(x) for x in marks if x.isdecimal()] == list(range(1, last+1))
    for name, _, _, _, mark in world:
        if name.startswith("Captain Toad"):
            assert mark == "Toad"
        if name.startswith("Mystery House"):
            assert mark == "Mystery"
assert dict((c[0], c[4]) for c in courses[0])["Chargin' Chuck Blockade"] == "A"
assert courses[0][3][0] == "Mount Beanpole" and courses[0][3][4] == "3"
courses[11].append(["Character stamps", 0, 0, 5, ""])
assert [sum(c[k] for w in courses for c in w) for k in [2, 3]] == [380, 85]
assert sum(len(w[0][4]) for w in courses[12:]) == 100
f = open(out / "data.h", "w")


def blob(name, data):
    print(
        "static const unsigned char " + name + "[]={" + ",".join(map(str, data)) + "};",
        file=f,
    )


def quote(s):
    return json.dumps(
        s.replace("’", "'")
        .replace("–", "-")
        .replace("\xa0", " ")
        .encode("ascii", "ignore")
        .decode()
    )


def quote_latin(s):
    """Translations use the Latin-1 half of the font atlas."""
    return "".join(
        c if ord(c) < 128 else f"\\{ord(c):03o}"
        for c in json.dumps(s.replace("’", "'"), ensure_ascii=False)
    )


print(f'constexpr char build[]="{bid}";', file=f)
font = ImageFont.truetype("fonts/Baloo2.ttf", 64)
font.set_variation_by_axes([800])
atlas = Image.new("L", (16 * 80, 14 * 96))
draw = ImageDraw.Draw(atlas)
width = []
for i in range(224):
    ch = " " if 95 <= i < 128 else chr(32 + i)
    width.append(round(font.getlength(ch)))
    draw.text(
        (i % 16 * 80 + 3, i // 16 * 96 + 66), ch, font=font, fill=255, anchor="ls"
    )
blob("advance", width)
blob("letters", zlib.compress(atlas.tobytes(), 9))


# Background art is drawn from primitives at double resolution.
def art(fury):
    im = Image.new("RGB", (2480, 2160))
    d = ImageDraw.Draw(im)

    def rect(x, y, w, h, r, c):
        d.rounded_rectangle((2 * x, 2 * y, 2 * (x + w), 2 * (y + h)), r * 2, c)

    def dot(x, y, r, c):
        d.ellipse(((x - r) * 2, (y - r) * 2, (x + r) * 2, (y + r) * 2), c)

    def line(x, y, a, b, w, c):
        d.line((2 * x, 2 * y, 2 * a, 2 * b), c, 2 * w)

    for y in range(1080):
        a, b = (
            ((32, 37, 101), (144, 85, 174))
            if fury
            else ((44, 175, 230), (165, 242, 242))
        )
        line(0, y, 1240, y, 1, tuple(int(i + (j - i) * y / 1080) for i, j in zip(a, b)))
    for x in range(-1, 18):
        for y in range(15):
            dot(x * 78 + 39 * (y % 2), y * 78, 3, "#9891de" if fury else "#98e7f6")
    for x, y in [
        (15, 335),
        (570, 150),
        (1150, 362),
        (530, 655),
        (1020, 810),
        (20, 831),
    ]:
        for k, c in [
            (9, "#6367b6" if fury else "#8fd7ef"),
            (0, "#ada4e0" if fury else "#e6fcff"),
        ]:
            for dx, r in [(-66, 34), (-14, 55), (49, 40), (88, 23)]:
                dot(x + dx, y + k - r, r, c)
            rect(x - 61, y - 44 + k, 152, 44, 21, c)
    for i in range(12):
        x = i * 128 - 100
        y = 730 + int(85 * cos(i * 2))
        rect(x, y, 170, 440, 85, "#674997" if fury else "#5ccaaa")
        rect(x + 22, y + 26, 25, 68, 12, "#9971bf" if fury else "#a2ecd0")
    rect(-20, 883, 1280, 230, 65, "#494598" if fury else "#91d947")
    for x in range(0, 1260, 45):
        dot(x, 900 + 12 * sin(x), 9, "#9281d1" if fury else "#c3f06a")
    if fury == 0:
        pts = [
            (
                170 + 300 * (i % 4 if i // 4 != 1 else 3 - i % 4),
                297 + 245 * (i // 4) + (-20 if i % 2 else 15),
            )
            for i in range(12)
        ]
        for i, ((x, y), (a, b)) in enumerate(zip(pts, pts[1:])):
            for j in range(1, 12):
                dot(x + (a - x) * j / 12, y + (b - y) * j / 12, 8, "white")
        for i, (x, y) in enumerate(pts):
            base = [
                "#77cf46",
                "#ffbf46",
                "#82d3fa",
                "#57d699",
                "#ff9271",
                "#aa8bea",
                "#ff654f",
                "#7f659d",
                "#ffc132",
                "#fd7069",
                "#ff90ad",
                "#ffd552",
            ][i]
            for off, c in [
                (35, "#2c7398"),
                (25, "#a96139"),
                (10, "#f1974d"),
                (-6, "#fff8d9"),
                (-14, base),
            ]:
                rect(x - 115, y + off - 52, 230, 105, 49, c)
            for dx, dy, r in [(-61, -72, 34), (-18, -101, 41), (36, -73, 30)]:
                rect(x + dx - r, y + dy, 2 * r, 117, r, "#195975")
                rect(x + dx - r + 4, y + dy + 4, 2 * r - 8, 109, r - 4, base)
                rect(x + dx - r + 14, y + dy + 15, 12, 29, 6, "#fff9cf")
            if i in [1, 4, 6, 7, 11]:
                for j in range(3):
                    h = [73, 102, 73][j]
                    xx = x - 49 + j * 32
                    rect(xx, y - h, 34, h, 4, "#fff1c9")
                    rect(xx - 3, y - h - 8, 40, 16, 3, "#f44346")
                    rect(xx + 10, y - h + 17, 12, 22, 6, "#553850")
            else:
                rect(x + 18, y - 68, 54, 72, 5, "#177443")
                rect(x + 26, y - 67, 33, 72, 2, "#47d951")
                rect(x + 10, y - 81, 70, 24, 5, "#147344")
                rect(x + 15, y - 78, 60, 14, 3, "#84ff51")
            line(x + 70, y - 85, x + 70, y, 6, "#fff")
            dot(x + 70, y - 90, 8, "#ffde47")
            d.polygon(
                [
                    (2 * (x + 68), 2 * (y - 83)),
                    (2 * (x + 25), 2 * (y - 65)),
                    (2 * (x + 68), 2 * (y - 48)),
                ],
                "#ed3548",
            )
    return im.resize((1240, 1080), Image.Resampling.LANCZOS).convert("RGBA").tobytes()


for i in range(3):
    blob("bg" + str(i), zlib.compress(art(i if i < 2 else None), 8))
# A soft landscape behind the live course. Store a small grayscale depth map
# and color it per world at runtime. No captured game frames are packaged.
from PIL import ImageFilter

scene = Image.new("L", (620, 280))
d = ImageDraw.Draw(scene)
for y in range(280):
    d.line((0, y, 620, y), 70 + min(y, 170))
for x, y in [(19, 90), (258, 53), (470, 92), (612, 40)]:
    for dx, r in [(-46, 21), (-17, 37), (20, 28), (49, 16)]:
        d.ellipse((x+dx-r, y-2*r, x+dx+r, y), 249)
for layer in range(2):
    for i in range(10):
        x = 81*i - layer*38
        y = int(105 + 46*layer + 52*sin(i*2.3+layer))
        d.rounded_rectangle((x, y, x+96, 340), 48, 137-73*layer)
        d.rounded_rectangle((x+14, y+19, x+27, y+55), 7, 182-81*layer)
for x, y in [(56, 187), (504, 135), (587, 96)]:
    for a,b,w,h in [(0,y+15,58,230),(-6,y,70,23)]:
        d.rectangle((x+a,b,x+a+w,b+h), 25)
        d.rectangle((x+a+5,b+3,x+a+15,b+h-3), 109)
        d.rectangle((x+a+18,b+3,x+a+w-8,b+h-3), 55)
blob("scenery", scene.filter(ImageFilter.GaussianBlur(4)).tobytes())

flags = {}
actions = {}
widgets = [
    dict(type="image", rect=[0, 0, 1240, 1080], src_bind="spr.frame", src_hold=True)
]


def hit(rect, name, num=0, page=None, flag=None):
    key = "mark." + flag if flag else name + str(num)
    if flag:
        actions[key] = dict(kind="flag", flag=flag)
        flags[flag] = False
    else:
        actions[key] = dict(kind="module", action=name, argument=num)
    w = dict(type="rect", rect=rect, color="#00000000", on_tap=key)
    if page is not None:
        w.update(hide_bind="spr.page", keep_min=page, keep_max=page)
    widgets.append(w)
    return w


for i in range(4):
    hit([310 * i, 959, 310, 121], "tab", i)
for i in range(12):
    hit(
        [
            20 + 300 * (i % 4 if i // 4 != 1 else 3 - i % 4),
            177 + i // 4 * 245,
            300,
            245,
        ],
        "world",
        i,
        0,
    )
for i in range(16):
    hit([25 + i % 4 * 298, 165 + i // 4 * 193, 294, 190], "isle", i, 1)
for i in range(14):
    hit([30 + i % 2 * 595, 155 + i // 2 * 112, 590, 111], "course", i, 2)
for p in (2, 3, 4):
    hit([0, 0, 165, 146], "back", 0, p)
for i in range(5):
    hit([180, 170 + 132 * i, 1020, 127], "hint", i, 3)
for i in range(2):
    hit([75 + i * 785, 840, 310, 110], "turn", i, 3)
# Match the centered row even on a partial last page.
for count in range(1, 6):
    for i in range(count):
        hit([620 - 102 * count + i * 204, 237, 204, 193], "pick", i).update(
            hide_bind="spr.slots", keep_min=count, keep_max=count
        )
for i in range(2):
    hit([i * 1130, 244, 110, 177], "slide", i, 6)
    hit([45 + i * 815, 812, 335, 116], "step", i, 4)
hit([36, 455, 1168, 240], "reveal", 0, 6)
hit([885, 35, 325, 152], "list", 0, 6)
hit([35, 722, 1170, 199], "gear", 0, 6)
hit([640, 205, 550, 678], "reserve", 0, 5).update(need_bind="spr.use")
actions["reserve0"] = dict(kind="button", button="DUp", frames=6)

records = []
notes = []
keys = []
for wi, w in enumerate(courses):
    for ci, c in enumerate(w):
        name, code, ns, nt = c[:4]
        start = len(notes)
        if wi >= 12:
            rows = c[4]
        elif not code:
            rows = ["Mario", "Luigi", "Peach", "Toad", "Rosalina"]
        else:
            rows = [f"Green Star {i+1}" for i in range(ns)] + ["Stamp"] * nt
        guide = hints.get(name, [])
        for i, label in enumerate(rows):
            hint = guide[i % len(guide)] if guide else ""
            idx = len(notes)
            notes.append("{" + quote(label) + "," + quote(hint) + "}")
            k = f"spr.{wi}.{ci}.{i}"
            keys.append(quote("@flag:" + k))
            hit([38, 170 + 132 * (i % 5), 140, 128], "", flag=k).update(
                hide_bind="spr.row" + str(i % 5), keep_min=idx + 1, keep_max=idx + 1
            )
        records.append(
            "{"
            + ",".join(map(str, [wi, code, ns, nt, start, len(rows), quote(name), quote(c[4] if wi < 12 else "")]))
            + "}"
        )
assert len(notes) == 565
print(
    "constexpr Course courses[]={"
    + ",".join(records)
    + "};\nconstexpr Note notes[]={"
    + ",".join(notes)
    + "};\nconstexpr const char* keys[]={"
    + ",".join(keys)
    + "};",
    file=f,
)
# Translations are looked up by their English text. Every string the module can
# draw must be present, so a stale file stops the build.
import re

source = Path("src/module.cpp").read_text(encoding="utf-8")
drawn = set(re.findall(r'\btr\("([^"]+)"\)', source))
for table in ("worlds", "gear", "tabs"):
    body = re.search(r"char \*" + table + r"\[\] = \{(.*?)\};", source, re.S)[1]
    drawn |= {s for s in re.findall(r'"([^"]+)"', body) if not s.isdecimal()}
drawn |= {c[4] for w in courses[:12] for c in w if len(c[4]) > 2}
# Language IDs in the order used by game version 1.2.2.
game_languages = "JpJa UsEn EuFr EuDe EuIt EuEs CNzh KRko EuNl EuPt EuRu TWzh EuEn UsFr UsEs".split()
selected = [0] * len(game_languages)
tables = []
for path in sorted(Path("lang").glob("*.json")):
    lang = json.load(open(path, encoding="utf-8"))
    assert drawn <= set(lang["interface"]), drawn - set(lang["interface"])
    pairs = dict(lang["interface"])
    for w in courses:
        for c in w:
            pairs[c[0]] = lang["courses"][c[0]]
    for wi, w in enumerate(courses):
        for c in w:
            rows = c[4] if wi >= 12 else []
            for row in rows:
                pairs[row] = lang["objectives"][row]
    pairs.update(lang["objectives"])
    for name, guide in hints.items():
        for en, text in zip(guide, lang["hints"][name], strict=True):
            assert pairs.setdefault(en, text) == text, en
    pairs = {json.loads(quote(k)): v for k, v in pairs.items()}
    tables.append(f"text_{path.stem}")
    print(
        f"constexpr Text {tables[-1]}[]={{"
        + ",".join("{" + quote(k) + "," + quote_latin(pairs[k]) + "}" for k in sorted(pairs))
        + "};",
        file=f,
    )
    for code in lang["game_languages"]:
        selected[game_languages.index(code)] = len(tables)
print(
    "constexpr Table tables[]={{nullptr,0},"
    + ",".join(f"{{{t},int(size({t}))}}" for t in tables)
    + "};\nconstexpr int languages[]={" + ",".join(map(str, selected)) + "};",
    file=f,
)
f.close()
ndk = Path(os.environ["ANDROID_NDK_HOME"])
bin = next((ndk / "toolchains/llvm/prebuilt").glob("*/bin"))
args = [
    "-std=c++17",
    "-O2",
    "-fno-exceptions",
    "-fno-rtti",
    "-fvisibility=hidden",
    "-Wall",
    "-Wextra",
    "-Werror",
    "-I" + sdk,
    "-Idist",
    "src/module.cpp",
    "-lz",
]
sp.run(["c++", *args, "-DTEST", "-o", out / "preview"], check=True)
sp.run([out / "preview"], check=True)
for p in out.glob("*.rgba"):
    Image.frombytes("RGBA", (1240, 1080), p.read_bytes()).save(out / (p.stem + ".png"))
lib = out / "spr.so"
sp.run(
    [
        bin / "aarch64-linux-android28-clang++",
        *args,
        "-fPIC",
        "-shared",
        "-static-libstdc++",
        "-Wl,-z,defs,-z,max-page-size=16384,--exclude-libs,ALL",
        "-o",
        lib,
    ],
    check=True,
)
sp.run([bin / "llvm-strip", "--strip-unneeded", lib], check=True)
path = "modules/android-arm64-v8a/" + title + ".so"
module = dict(
    abi=1,
    build_ids=[bid],
    libraries={
        "android-arm64-v8a": dict(
            path=path, sha256=hashlib.sha256(lib.read_bytes()).hexdigest()
        )
    },
)
common = dict(format=1, title_id=title, name="Sprixie", min_runtime=25, module=module)
m = dict(
    **common,
    requires_module=True,
    canvas_w=1240,
    canvas_h=1080,
    background="#FF43BCE9",
    nav=False,
    module_tick_hidden=False,
    flags=flags,
    persist_flags=list(flags),
    actions=actions,
    pages=[dict(id="sprixie", widgets=widgets)],
)
p = out / f"{title}-Sprixie-{version}.dsmod.zip"
with zipfile.ZipFile(p, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr(
        "package.json",
        json.dumps(dict(**common, type="dual-screen-mod", version=version)),
    )
    z.writestr("dualscreen/manifest.json", json.dumps(m))
    z.write(lib, "dualscreen/" + path)
    z.write("LICENSE", "licenses/GPL-3.0.txt")
    z.write("fonts/OFL.txt", "licenses/Baloo2-OFL.txt")
with zipfile.ZipFile(p) as z:
    assert not z.testzip()
print(p, hashlib.sha256(p.read_bytes()).hexdigest())
