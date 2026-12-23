#!/usr/bin/env python3
"""Renders the pictures of the manual, the brochure and the site with the plug-in's own code.

  python3 tools/render_images.py [--drawctl Draw/build/drawctl]

Needs the drawings that tutorial_check writes (Samples/DrawTutorial/README.md). Writes
docs/manual/images, docs/brochure/images and site/public/gallery. Nothing in them is drawn
by another program. The illustrations in docs/brochure/images/art are not made here.
"""
import argparse
import concurrent.futures
import json
import os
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


class Script:
    def __init__(self):
        self.lines, self.n = [], 0
        self.cmd("DR New offscreen area")

    def add(self, **line):
        self.n += 1
        self.lines.append(json.dumps({"id": self.n, **line}, ensure_ascii=False))

    def cmd(self, name, *args):
        self.add(cmd=name, args=list(args))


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

    for d in (MANUAL, GALLERY, *(BROCHURE / "product" / x for x in ("en", "ja", "fr", "de", "es"))):
        d.mkdir(parents=True, exist_ok=True)
    jobs = [(lesson, (n,)) for n in LESSONS]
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
