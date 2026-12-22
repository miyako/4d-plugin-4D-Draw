#!/usr/bin/env python3
"""Run Draw-test's tests that need forms, in the 4D application (tool4d has no forms).

    tools/run_gui_tests.py [--engine <4D executable>] [--keep <folder>] [test …]

Each test opens 4D with a fresh data file, leaves its result in the Logs folder and quits 4D. Keep
4D in front and do not touch the computer meanwhile: clicks and keys go to the front application."""
import argparse
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "Draw/Draw-test/Project/Draw.4DProject"
PLACES = ["/Applications/4D*/4D.app/Contents/MacOS/4D", r"C:\Program Files\4D\*\4D\4D.exe", r"C:\Program Files\4D\*\4D.exe"]
events = lambda r: {(a, e) for a, e, *_ in r["events"]}


def form(text):
    return lambda r: {
        "two areas": r["areas"] == [1, 2] and r["error1"] == 0,
        "a click selects": r["selected"] == [1, 0] and r["selectedSecond"] == [1, 1],
        "Backspace deletes": r["countSecond"] == [1, 0], "undo": r["undone"] == 1,
        "typing": r["content"] == text, "typing is one undo step": r["contentUndone"] == "Hello",
        "no text panel for a rectangle": r["noText"] == 69, "text panel": r["panelError"] == 0,
        "4D reads the SVG picture": r["svg"][0] > 500, "events": {(1, 1), (1, 1024), (2, 4), (1, 8), (1, 2), (2, 2)} <= events(r)}


TESTS = {
    "gui_form": ({}, form("He 世界!llo")),
    "gui_ime": ({"DR_IME_TEST": "1"}, form("Heab日本llo")),
    "gui_template": ({}, lambda r: {"loaded": r["loaded"] == [2, 0], "saved": r["error"] == 0 and r["saved"] == 3}),
    "gui_record": ({}, lambda r: {"drawings follow the record": r["counts"] == [0, 0, 1], "one record": r["records"] == 1, "picture": r["size"] > 1000}),
    "gui_full": ({}, lambda r: {"no error": r["error"] == 0, "same drawing": [r["before"], r["after"]] == [1, 2]}),
    "gui_window": ({}, lambda r: {"opened": r["ref"] > 0 and r["errors"] == [] and r["title"] == "Plan", "a click selects": r["selected"] == 1,
                                  "events": {(3, 1), (3, 1024), (3, 2)} <= events(r)}),
    "gui_print": ({}, lambda r: {"height": r["height"] == 700, "no error": r["error"] == 0, "PDF": r["exists"] and r["size"] > 20000}),
}


def run(engine, name, keep, seconds):
    environment, expect = TESTS[name]
    folder = Path(tempfile.mkdtemp(prefix="draw-gui-"))
    try:
        with open(folder / "trace.txt", "w+", encoding="utf-8", errors="replace") as trace:
            p = subprocess.Popen([engine, "--project", str(PROJECT), "--opening-mode", "interpreted", "--create-data", "--data", str(folder / "data.4DD"),
                                  "--user-param", name], env={**os.environ, "DR_TRACE": "1", **environment}, stdin=subprocess.DEVNULL, stdout=trace, stderr=trace)
            if sys.platform == "darwin":
                time.sleep(1)
                subprocess.run(["osascript", "-e", f'tell application "System Events" to set frontmost of (first process whose unix id is {p.pid}) to true'],
                               stderr=subprocess.DEVNULL, timeout=20)
            try:
                p.wait(seconds)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()
                print(f"  no end after {seconds} s: 4D may be showing a dialog")
            trace.seek(0)
            print("".join(line for line in trace if line.startswith("FAIL")), end="")
        file = folder / "Logs" / f"{name}.json"
        if not file.exists():
            return ["no result"]
        result = json.loads(file.read_text(encoding="utf-8"))
        wrong = [what for what, ok in expect(result).items() if not ok]
        if wrong:
            print("  " + json.dumps(result, ensure_ascii=False))
        return wrong
    finally:
        if keep:
            shutil.copytree(folder / "Logs", Path(keep) / name, dirs_exist_ok=True) if (folder / "Logs").exists() else None
            shutil.copy(folder / "trace.txt", Path(keep) / f"{name}.trace.txt")
        shutil.rmtree(folder, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--engine", default=os.environ.get("FOURD"))
    parser.add_argument("--keep", help="copy results, screenshots and traces here")
    parser.add_argument("--timeout", type=int, default=30)
    parser.add_argument("tests", nargs="*", metavar="test", help=", ".join(TESTS))
    a = parser.parse_args()
    engine = a.engine or next((p for place in PLACES for p in sorted(glob.glob(place), reverse=True)), None)
    if not engine:
        sys.exit("4D not found: pass --engine or set FOURD")
    if a.keep:
        Path(a.keep).mkdir(parents=True, exist_ok=True)
    failed = 0
    for name in a.tests or TESTS:
        wrong = run(engine, name, a.keep, a.timeout)
        print(("FAIL " if wrong else "ok ") + name + (": " + ", ".join(wrong) if wrong else ""))
        failed += bool(wrong)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
