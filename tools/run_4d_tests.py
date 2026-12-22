#!/usr/bin/env python3
"""Run a test method of Draw-test in tool4d with a fresh data file, and report its result.

    tools/run_4d_tests.py [--engine <tool4d or 4D executable>] [method]     (default: test_all)

Exit code 0 only when the method printed PASS."""
import argparse
import glob
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PLACES = ["/Applications/4D*/tool4d.app/Contents/MacOS/tool4d", "/Applications/tool4d/tool4d.app/Contents/MacOS/tool4d",
          r"C:\Program Files\4D\*\tool4d\tool4d.exe", r"C:\Program Files\4D\*\tool4d.exe"]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--engine", default=os.environ.get("TOOL4D"))
    parser.add_argument("--compiled", action="store_true")
    parser.add_argument("--timeout", type=int, default=100)
    parser.add_argument("method", nargs="?", default="test_all")
    a = parser.parse_args()
    engine = a.engine or next((p for place in PLACES for p in sorted(glob.glob(place), reverse=True)), None)
    if not engine:
        sys.exit("tool4d not found: pass --engine or set TOOL4D")
    def run(method, mode):
        with tempfile.TemporaryDirectory(prefix="draw-tests-") as folder:
            command = [engine, "--create-data", f"--data={Path(folder) / 'data.4DD'}", "--opening-mode", mode,
                       f"--startup-method={method}", f"--project={ROOT / 'Draw/Draw-test/Project/Draw.4DProject'}"]
            try:
                r = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=a.timeout)
                text = r.stdout.decode("utf-8", "replace")
            except subprocess.TimeoutExpired as e:
                text = (e.stdout or b"").decode("utf-8", "replace") + f"no answer after {a.timeout} s\n"
        print(text, end="")
        return "PASS" in text and "FAIL" not in text
    if a.compiled and not (run("test_component_compile", "interpreted") and run("test_compile", "interpreted")):      # never test old compiled code
        return 1
    return 0 if run(a.method, "compiled" if a.compiled else "interpreted") else 1


if __name__ == "__main__":
    sys.exit(main())
