#!/usr/bin/env python3
"""Renders the pictures of the manual, the brochure and the site with the plug-in's own code.

  python3 tools/render_images.py [--drawctl Draw/build/drawctl]

Needs the drawings that tutorial_check writes (Samples/DrawTutorial/README.md). Writes
docs/manual/images, docs/brochure/images and site/public/gallery. Nothing in them is drawn
by another program: the lessons are the tutorial's, the art is the DR commands below.
"""
import argparse
import concurrent.futures
import json
import os
import math
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHECK = ROOT / "Samples/DrawTutorial/Output/check"
MANUAL = ROOT / "docs/manual/images"
BROCHURE = ROOT / "docs/brochure/images"
GALLERY = ROOT / "site/public/gallery"
LESSONS = {
    "lesson11_live": ("Live plan", "Records decide the colours, the texts and the gauges."),
    "lesson12_rooms": ("On a PDF plan", "A page of a PDF lies behind the rooms."),
    "lesson11_styles": ("Styles", "Six ready-made looks, and one of your own."),
    "lesson11_connectors": ("Connectors", "Lines that stay attached when a box moves."),
    "lesson6_plan": ("Floor plan", "One rectangle per record, at 1:75."),
    "lesson5_flow": ("Flow chart", "Rounded rectangles, text, and lines with arrows."),
    "lesson4_curves": ("Curves", "Polygons with straight sides and Bézier curves."),
    "lesson1_shapes": ("Shapes", "Rectangle, oval, rounded rectangle, arc and text."),
    "lesson1_patterns": ("Patterns", "The 36 patterns for fills and lines."),
    "lesson6_find": ("Colours from records", "Rooms with free seats are green."),
    "lesson2_measure": ("Measurements", "Area and perimeter, computed from the shape."),
    "lesson4_lines": ("Lines", "Widths, arrows, a dimension line and a pattern."),
    "lesson3_styles": ("Text", "Styles by character, in any script."),
    "lesson8_label": ("Label", "References to fields, one page per record in print."),
    "lesson10_batch": ("1,200 objects", "Made in one batch, drawn once."),
    "lesson5_group": ("Alignment", "Three shapes aligned at the bottom and grouped."),
    "lesson2_scale": ("Scale", "A desk of 1.60 m, at 1:50."),
    "lesson3_frames": ("Text frames", "Left, centred, right and rotated."),
    "lesson5_named": ("Named objects", "All steps restyled at once by their name."),
    "lesson6_arrays": ("Attribute arrays", "Wide rooms coloured with one call."),
    "lesson10_errors": ("Errors", "The invalid colour is reported and the code goes on."),
}
SCREENS = {"editor": ("Editor", "Menus, tools, rulers and coordinates around a drawing."), "editor-dark": ("Dark appearance", "The page keeps its colours."),
           "editor-ja": ("Japanese", "One of five interface languages."), "panel": ("Attributes", "A panel inside the area."),
           "styles": ("Styles panel", "The drawing shows each style before you choose."), "data": ("Data panel", "Rules without code."),
           "pdf": ("Place PDF Page", "A page of a PDF goes behind the drawing.")}
# What showData sends for the rooms of tutorial_seed: a drawing never holds its data.
ROOMS = [(2, 2, "Reception"), (10, 10, "Meeting room"), (4, 4, "Kitchen"), (0, 0, "Corridor"), (12, 9, "Open space"), (3, 2, "Studio"), (0, 0, "Archive")]
IN_MANUAL = {"lesson1_shapes", "lesson2_scale", "lesson3_frames", "lesson4_curves", "lesson5_named", "lesson5_group", "lesson6_plan", "lesson6_find", "lesson8_label",
             "lesson10_errors", "lesson10_batch", "lesson11_styles", "lesson11_connectors", "lesson11_live", "lesson12_rooms"}
NAVY, NAVY2, BLUE, TEAL, AMBER, CORAL, PALE = 0x1B2A4A, 0x2C4068, 0x4C86F0, 0x2BB8B6, 0xF5B23B, 0xEF6F51, 0x8FD9D8


class Script:
    def __init__(self, width=0, height=0, background=None):
        self.lines, self.n, self.objects = [], 0, 0
        self.cmd("DR New offscreen area")
        if width:
            self.cmd("DR SET DOCUMENT SIZE", 1, width / 72, height / 72)
            self.cmd("DR SET RULER", 1, 11, 11, 1, 1, 10)
            self.pen(1), self.brush(background)
            self.rect(0, 0, width, height)

    def add(self, **line):
        self.n += 1
        self.lines.append(json.dumps({"id": self.n, **line}, ensure_ascii=False))

    def cmd(self, name, *args):
        self.objects += name.startswith("DR Draw ") or name == "DR End polygon"     # IDs count from 1
        self.add(cmd=name, args=list(args))

    def pen(self, pattern, color=0, width=1):
        self.cmd("DR SET LINE ATTRIBUTES", 1, -2, pattern, color, width)

    def brush(self, color, pattern=3):
        self.cmd("DR SET FILL ATTRIBUTES", 1, -2, 1 if color is None else pattern, color or 0)

    def rect(self, x, y, w, h, r=0):
        self.cmd("DR Draw rectangle", 1, x, y, x + w, y + h, 0, r)

    def oval(self, cx, cy, r, ry=None):
        self.cmd("DR Draw oval", 1, cx - r, cy - (ry or r), cx + r, cy + (ry or r), 0)

    def line(self, x1, y1, x2, y2):
        self.cmd("DR Draw line", 1, x1, y1, x2, y2, 0)

    def ends(self, kind, at):
        self.cmd("DR SET ENDMARKS", 1, -2, kind, at)

    def path(self, start, *parts, closed=True):
        self.cmd("DR START POLYGON", 1)
        self.cmd("DR POLYGON LINE", 1, *start, 0)
        for p in parts:
            self.cmd("DR POLYGON LINE" if len(p) == 2 else "DR POLYGON CURVE", 1, *p, 0)
        if closed and tuple(parts[-1][-2:]) != tuple(start):
            self.cmd("DR POLYGON LINE", 1, *start, 0)
        self.cmd("DR End polygon", 1)

    def text(self, x, y, w, text, size, color):
        self.cmd("DR SET TEXT ATTRIBUTES", 1, -2, -1, size, 0, 0, -1, -1)
        self.cmd("DR Draw text", 1, x, y, x + w, y + size * 1.4, text, 0, 0)
        self.cmd("DR SET FILL ATTRIBUTES", 1, self.objects, -1, color)

    def grid(self, width, height, step=18):
        for i in range(1, int(width // step) + 1):
            self.pen(3, NAVY2, 0.75 if i % 4 == 0 else 0.25)
            self.line(i * step, 0, i * step, height)
        for i in range(1, int(height // step) + 1):
            self.pen(3, NAVY2, 0.75 if i % 4 == 0 else 0.25)
            self.line(0, i * step, width, i * step)

    def handles(self, x, y, w, h):
        self.pen(3, 0xFFFFFF, 1), self.brush(BLUE)
        for a in (0, 0.5, 1):
            for b in (0, 0.5, 1):
                if (a, b) != (0.5, 0.5):
                    self.rect(x + a * w - 3.5, y + b * h - 3.5, 7, 7)


def star(s, cx, cy, r):
    points = [(cx + (r if i % 2 == 0 else r * 0.43) * math.cos(math.radians(i * 36 - 80)), cy + (r if i % 2 == 0 else r * 0.43) * math.sin(math.radians(i * 36 - 80))) for i in range(10)]
    s.path(points[0], *points[1:])


def wave(s, width, base, rise, color, width_pt):
    s.pen(3, color, width_pt), s.brush(None)
    third = width / 3
    s.path((-20, base), (third * 0.4, base - rise, third * 0.8, base + rise, third * 1.2, base), (third * 1.7, base - rise, third * 2.1, base + rise * 1.3, width + 20, base - rise * 0.6), closed=False)


def measure(s, x1, x2, y, label):
    s.pen(3, PALE, 1), s.ends(2, 3)
    s.line(x1, y, x2, y)
    s.ends(1, 0)
    s.text((x1 + x2) / 2 - 16, y - 16, 80, label, 10, PALE)


def cover():
    w, h = 595, 842
    s = Script(w, h, NAVY)
    s.grid(w, h)
    s.pen(3, TEAL, 2), s.brush(TEAL, 27)
    s.oval(180, 560, 118)
    s.pen(3, AMBER, 2.5), s.brush(AMBER)
    s.rect(270, 432, 210, 144, 22)
    s.pen(3, CORAL, 2), s.brush(CORAL, 14)
    s.path((330, 700), (330, 620, 440, 560, 500, 640), (560, 720, 420, 760, 330, 700))
    s.pen(3, 0xFFFFFF, 1.5), s.brush(NAVY)
    star(s, 375, 504, 48)
    s.handles(270, 432, 210, 144)
    wave(s, w, 660, 90, BLUE, 5)
    measure(s, 270, 480, 408, "210")
    s.pen(3, PALE, 0.75), s.brush(None)
    s.line(330, 700, 330, 620), s.line(500, 640, 440, 560)
    s.brush(PALE)
    s.oval(330, 620, 3.5), s.oval(440, 560, 3.5)
    return s


def back():
    s = Script(595, 842, NAVY)
    s.grid(595, 842)
    return s


def plan():
    w, h = 696, 296
    s = Script(w, h, NAVY)
    s.grid(w, h)
    s.pen(3, PALE, 3), s.brush(NAVY2)
    s.rect(396, 36, 252, 216)
    s.pen(3, PALE, 2)
    s.line(396, 126, 540, 126), s.line(540, 36, 540, 180), s.line(576, 180, 648, 180), s.line(486, 180, 486, 252)
    s.pen(3, AMBER, 1.5), s.brush(AMBER, 7)
    s.rect(414, 54, 54, 28, 4), s.rect(414, 90, 54, 28, 4)
    s.pen(3, CORAL, 1.5), s.brush(CORAL, 27)
    s.oval(594, 90, 26)
    s.pen(3, TEAL, 1.5), s.brush(TEAL, 13)
    s.rect(504, 200, 72, 36, 4)
    measure(s, 396, 648, 274, "12 m")
    return s


def curves():
    w, h = 696, 208
    s = Script(w, h, NAVY)
    s.grid(w, h)
    for i, c in enumerate((BLUE, TEAL, AMBER, CORAL)):
        wave(s, w, 70 + i * 26, 60, c, 6 - i)
    return s


def mosaic():
    w, h = 696, 168
    s = Script(w, h, NAVY)
    s.pen(1)
    for x in range(39):
        for y in range(10):
            mix = x / 38
            s.brush(sum(int(a + (b - a) * mix) << n for n, a, b in ((16, 0x2C, 0xF5), (8, 0x60, 0x9A), (0, 0xD0, 0x40))), 3 if (x + y) % 2 else 13)
            (s.rect(x * 18 + 1, y * 18 - 5, 15, 15, 3) if (x * 7 + y * 3) % 5 else s.oval(x * 18 + 8.5, y * 18 + 2.5, 7.5))
    return s


def flow():
    w, h = 696, 240
    s = Script(w, h, NAVY)
    s.grid(w, h)
    for i, c in enumerate((BLUE, TEAL, AMBER, CORAL)):
        x = 54 + i * 162
        s.pen(3, c, 2.5), s.brush(NAVY2)
        s.rect(x, 78, 108, 72, 12)
        s.pen(3, c, 1.5), s.brush(c, 3 if i % 2 == 0 else 27)
        [lambda: s.oval(x + 54, 114, 20), lambda: s.rect(x + 34, 98, 40, 32, 5), lambda: star(s, x + 54, 114, 22), lambda: s.path((x + 34, 130), (x + 54, 94), (x + 74, 130))][i]()
        if i < 3:
            s.ends(1, 2), s.pen(3, 0xFFFFFF, 1.5)
            s.line(x + 112, 114, x + 158, 114)
            s.ends(1, 0)
    return s


def cover_wide():
    w, h = 1200, 600
    s = Script(w, h, NAVY)
    s.grid(w, h, 24)
    s.pen(3, TEAL, 2), s.brush(TEAL, 27)
    s.oval(760, 420, 130)
    s.pen(3, AMBER, 2), s.brush(AMBER)
    s.rect(960, 60, 190, 130, 20)
    s.pen(3, CORAL, 2), s.brush(CORAL, 14)
    s.oval(1090, 480, 100, 66)
    wave(s, w, 470, 90, BLUE, 5)
    return s


ART = {"cover": cover, "back": back, "plan": plan, "curves": curves, "mosaic": mosaic, "flow": flow, "cover-wide": cover_wide}


def rows(name):
    keys = [o["data"]["key"] for o in json.loads((CHECK / f"{name}.4dw").read_text(encoding="utf-8"))["objects"] if "data" in o]
    return {"rooms": [{"ID": k, "name": n, "seats": s, "taken": t, "free": s - t, "used": t / s if s else 0} for k, (s, t, n) in zip(keys, ROOMS if name == "lesson11_live" else [r for r in ROOMS if r[0]])]}


def screen(drawing, options, selected, menu=None, width=900, height=620):
    s = Script()
    s.cmd("DR SET AREA OPTIONS", 1, options)
    if drawing:
        s.cmd("DR OPEN DOCUMENT", 1, drawing + ".4dw", 0)
    if menu == 4024:
        s.cmd("DR SET DATA", 1, {"orders": [{"ID": 1024, "customer": "Miller & Co", "late": True, "done": 0.6}]})
        s.cmd("DR SET OBJECT", 1, selected, {"data": {"source": "orders", "key": 1024, "rules": [
            {"set": "fill.color", "when": [{"field": "late", "op": "=", "value": True}], "value": "#B4371F"}, {"set": "level", "field": "done"}]}})
    s.cmd("DR DISPLAY OPTIONS", 1, 1 + 8 + 16 + 32 + 64 + 2048, 1)
    if drawing:
        s.cmd("DR SELECT", 1, -1, 0)
    for i in selected if isinstance(selected, tuple) else (selected,):
        s.cmd("DR SELECT", 1, i, 1)
    if menu:
        s.cmd("DR DO COMMAND", 1, menu)
    s.add(op="snapshot", area=1, path="out.png", width=width, height=height, scale=2)
    return s


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--drawctl", default=str(ROOT / "Draw/build/drawctl"))
    drawctl = Path(parser.parse_args().drawctl).resolve()
    if not (CHECK / "lesson10_batch.4dw").exists():
        raise SystemExit("Run the tutorial's tutorial_check first (Samples/DrawTutorial/README.md).")

    def run(script, *targets):
        with tempfile.TemporaryDirectory() as folder:
            for name in ("lesson5_flow", "lesson6_plan", "lesson8_label", "lesson11_connectors"):
                shutil.copy(CHECK / f"{name}.4dw", folder)
            shutil.copy(CHECK.parent / "floor plan.pdf", folder)
            (Path(folder) / "in.jsonl").write_text("\n".join(script.lines) + "\n", encoding="utf-8")
            r = subprocess.run([drawctl, "exec", "--input", "in.jsonl"], cwd=folder, capture_output=True, text=True, env={**os.environ, "DR_FILE": "floor plan.pdf"})  # what the file dialog answers
            bad = [x for x in r.stdout.splitlines() if json.loads(x).get("error")]
            if r.returncode or bad:
                raise SystemExit(f"{targets[0].name}: {bad[:3]} {r.stderr[:300]}")
            for t in targets:
                shutil.copy(Path(folder) / "out.png", t)

    def lesson(name):
        out = GALLERY / f"{name}.png"
        if name in ("lesson11_live", "lesson12_rooms"):
            s = Script()
            s.cmd("DR OPEN DOCUMENT", 1, f"{name}.4dw", 0)
            s.cmd("DR SET DATA", 1, rows(name))
            s.cmd("DR SELECT", 1, -1, 1)
            s.cmd("DR Export to blob", 1, 0, "png", {"scale": 2, "background": "#FFFFFF", "embed": False})
            with tempfile.TemporaryDirectory() as folder:
                shutil.copy(CHECK / f"{name}.4dw", folder)
                r = subprocess.run([drawctl, "exec", "--blob-dir", "."], cwd=folder, input="\n".join(s.lines) + "\n", capture_output=True, text=True)
                if not (Path(folder) / "blob-1.png").exists():
                    raise SystemExit(f"{name}: {r.stdout[-300:]} {r.stderr[:300]}")
                shutil.copy(Path(folder) / "blob-1.png", out)
            shutil.copy(out, MANUAL)
            return
        ids = ",".join(str(o["id"]) for o in json.loads((CHECK / f"{name}.4dw").read_text(encoding="utf-8"))["objects"])       # crops to them
        subprocess.run([drawctl, "render", CHECK / f"{name}.4dw", "--output", out, "--scale", "2", "--ids", ids, "--background", "#FFFFFF", "--no-embed"], check=True)
        if name in IN_MANUAL:
            shutil.copy(out, MANUAL)
        if name == "lesson1_patterns":
            shutil.copy(out, MANUAL / "patterns.png")

    def art(name):
        s = ART[name]()
        s.cmd("DR SAVE DOCUMENT", 1, "out.4dw", "", 0)
        out = ROOT / "site/src/assets/cover-wide.png" if name == "cover-wide" else BROCHURE / "art" / f"{name}.png"
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / "in.jsonl").write_text("\n".join(s.lines) + "\n", encoding="utf-8")
            r = subprocess.run([drawctl, "exec", "--input", "in.jsonl"], cwd=folder, capture_output=True, text=True)
            bad = [x for x in r.stdout.splitlines() if json.loads(x).get("error")]
            if bad or r.returncode:
                raise SystemExit(f"{name}: {bad[:3]} {r.stderr[:300]}")
            subprocess.run([drawctl, "render", Path(folder) / "out.4dw", "--output", out, "--scale", "3" if name in ("cover", "back") else "2", "--no-embed"], check=True)

    for d in (MANUAL, GALLERY, BROCHURE / "art", ROOT / "site/src/assets", *(BROCHURE / "product" / x for x in ("en", "ja", "fr", "de", "es"))):
        d.mkdir(parents=True, exist_ok=True)
    jobs = [(lesson, (n,)) for n in LESSONS] + [(art, (n,)) for n in ART]
    for lang in ("en", "ja", "fr", "de", "es"):
        p = BROCHURE / "product" / lang
        extra = lambda n: [GALLERY / f"{n}.png"] if lang == "en" else []
        jobs += [(run, (screen("lesson5_flow", {"language": lang}, 4), p / "editor.png", *extra("editor"), *([MANUAL / "editor-en.png"] if lang == "en" else []))),
                 (run, (screen("lesson5_flow", {"language": lang}, 1, 4018), p / "panel.png", *extra("panel"), *([MANUAL / "panel-en.png"] if lang == "en" else []))),
                 (run, (screen("lesson6_plan", {"language": lang, "appearance": "dark"}, 1), p / "dark.png", *extra("editor-dark"), *([MANUAL / "editor-ja.png", GALLERY / "editor-ja.png"] if lang == "ja" else []))),
                 (run, (screen("lesson5_flow", {"language": lang}, (1, 4, 7), 5006, 620, 430), p / "align.png")),
                 (run, (screen("lesson11_connectors", {"language": lang}, (-1,), 4025), p / "styles.png", *extra("styles"), *([MANUAL / "styles-en.png"] if lang == "en" else [])))]
        if lang == "en":
            jobs.append((run, (screen("lesson11_connectors", {"language": lang}, 1, 4024), p / "data.png", *extra("data"), MANUAL / "data-en.png")))
            jobs.append((run, (screen(None, {"language": lang}, (), 1015), GALLERY / "pdf.png", MANUAL / "pdf-en.png")))
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        for f in [pool.submit(f, *a) for f, a in jobs]:
            f.result()
    size = lambda p: struct.unpack(">II", p.read_bytes()[16:24])
    entries = [{"name": n, "group": g, "title": t, "caption": c, "width": size(GALLERY / f"{n}.png")[0], "height": size(GALLERY / f"{n}.png")[1]}
               for g, d in (("drawing", LESSONS), ("screen", SCREENS)) for n, (t, c) in d.items()]
    (GALLERY / "gallery.json").write_text(json.dumps(entries, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(f"{len(jobs)} pictures")


if __name__ == "__main__":
    main()
