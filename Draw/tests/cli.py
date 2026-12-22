#!/usr/bin/env python3
"""Tests of drawctl from the outside: options, exec, responses, and the files it writes.

    tests/cli.py <drawctl>"""
import json
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

TOOL = sys.argv[1]
HERE = Path(__file__).resolve().parent
EXAMPLE = HERE / "documents/example.4dw"
SCHEMA = json.loads((HERE.parents[1] / "contracts/schemas/response.schema.json").read_text())
failed = 0


def run(*args, data=None):
    r = subprocess.run([TOOL, *map(str, args)], input=data, capture_output=True, timeout=60)
    return r.returncode, r.stdout, r.stderr.decode("utf-8", "replace")


def check(ok, what):
    global failed
    if not ok:
        failed += 1
        print("FAIL", what)


def valid(value, schema, root):
    """The part of JSON Schema that response.schema.json uses."""
    if "$ref" in schema:
        node = root
        for k in schema["$ref"].lstrip("#/").split("/"):
            node = node[k]
        return valid(value, node, root)
    if "oneOf" in schema and sum(valid(value, s, root) for s in schema["oneOf"]) != 1:
        return False
    if "const" in schema and value != schema["const"]:
        return False
    if "enum" in schema and value not in schema["enum"]:
        return False
    if "type" in schema:
        names = schema["type"] if isinstance(schema["type"], list) else [schema["type"]]
        kind = {bool: ["boolean"], int: ["integer", "number"], float: ["number"], str: ["string"], type(None): ["null"], dict: ["object"], list: ["array"]}[type(value)]
        if not set(kind) & set(names):
            return False
    if isinstance(value, dict):
        p = schema.get("properties", {})
        if any(k not in value for k in schema.get("required", [])):
            return False
        for k, v in value.items():
            extra = schema.get("additionalProperties", True)
            s = p.get(k, extra)
            if s is False or (isinstance(s, dict) and not valid(v, s, root)):
                return False
    if isinstance(value, list) and isinstance(schema.get("items"), dict):
        return all(valid(v, schema["items"], root) for v in value)
    return True


def png(data):
    chunks, at = {}, 8
    while at < len(data):
        n, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + n]
        chunks.setdefault(kind.decode(), []).append(body)
        check(struct.unpack(">I", data[at + 8 + n:at + 12 + n])[0] == zlib.crc32(kind + body), "PNG checksum")
        at += 12 + n
    w, h = struct.unpack(">II", chunks["IHDR"][0][:8])
    return w, h, chunks


def options():  # C1
    for command in (["render", EXAMPLE], ["info"], ["validate"], ["diff", EXAMPLE], ["contract"], ["nothing"], []):
        for bad in ([], ["--nonsense"], ["--output"], ["--scale", "2", "--scale", "3"], ["--format", "bmp"]):
            if not bad and command == []:
                continue
            code, out, err = run(*command, *bad)
            check(code == 2 and not out and err, f"usage {command} {bad}: {code} {out[:80]}")


def lines():  # C2, C3, C4
    n = 10000
    text = [json.dumps({"id": i, "cmd": "DR Font number", "args": ["Arial"]}) for i in range(1, n + 1)]
    text[4999] = '{"id":5000,"cmd":'
    code, out, _ = run("exec", data="\n".join(text).encode())
    answers = [json.loads(x) for x in out.splitlines()]
    faults = [a for a in answers if "fault" in json.dumps(a)]
    check(code == 3 and len(answers) == n, f"10,000 lines: exit {code}, {len(answers)} answers")
    check(len(faults) == 1 and "5000" in json.dumps(faults[0]), f"one fault with its line: {faults[:2]}")
    requests = [("DR New offscreen area", []), ("DR OPEN DOCUMENT", [1, "../secret", 0]), ("DR SAVE DOCUMENT", [1, "../secret", "4DW", 0]),
                ("DR Get document", [1]), ("DR Get area options", [1]), ("DR Draw text", [1, 1, 1, 3, 2, "日本", 0, 0]), ("DR Get text", [1, 1]),
                ("DR GET BOUNDARY", [1, 1, None, None, None, None]), ("DR ATTRIBUTE TO ARRAY", [1, -1, 5, None]), ("DR Area to picture", [1, -1]),
                ("DR Export to blob", [1, -1, "svg", {}]), ("DR SELECT", [77, 1, 1]), ("DR Nothing", [])]
    with tempfile.TemporaryDirectory() as root:
        code, out, _ = run("exec", "--root", root, data="\n".join(json.dumps({"id": i, "cmd": c, "args": a}) for i, (c, a) in enumerate(requests)).encode())
    answers = [json.loads(x) for x in out.splitlines()]
    check([a.get("error") for a in answers[1:3]] == [-54, -54], f"outside the root: {answers[1:3]}")
    for a in answers + faults:
        check(valid(a, SCHEMA, SCHEMA), f"response schema: {json.dumps(a)[:200]}")


def files():  # R2, R5, R7, and the PDF rules
    with tempfile.TemporaryDirectory() as folder:
        d = Path(folder)
        width, height = (json.loads(run("info", EXAMPLE)[1])["page"][k] for k in ("width", "height"))
        for scale in (1, 2, 3):
            code, _, err = run("render", EXAMPLE, "--output", d / "a.png", "--scale", scale)
            check(code == 0, f"png: {err}")
            w, h, chunks = png((d / "a.png").read_bytes())
            x, y, unit = struct.unpack(">IIB", chunks["pHYs"][0])
            check((w, h) == (round(width * scale), round(height * scale)), f"{w} x {h} at {scale}")
            check(unit == 1 and abs(x - 72 * scale / 0.0254) < 1, f"pHYs {x} at {scale}")
        for kind in ("svg", "png", "pdf"):
            run("render", EXAMPLE, "--output", d / f"1.{kind}")
            run("render", EXAMPLE, "--output", d / f"2.{kind}")
            one, two = (d / f"1.{kind}").read_bytes(), (d / f"2.{kind}").read_bytes()
            check(one == two, f"{kind}: the same bytes twice")
        svg = (d / "1.svg").read_text(encoding="utf-8")
        check(not re.search(r"-?\d+\.\d{5,}", re.sub(r"<metadata.*?</metadata>|data:[^\"]*", "", svg, flags=re.S)), "svg: at most four decimals")
        code, _, err = run("render", d / "1.svg", "--output", d / "back.4dw")
        code2, _, err2 = run("render", d / "1.png", "--output", d / "back2.4dw")
        check(code == code2 == 0 and (d / "back.4dw").read_bytes() == (d / "back2.4dw").read_bytes(), f"the drawing inside SVG and PNG: {err}{err2}")
        check(run("diff", EXAMPLE, d / "back.4dw")[0] == 0, "diff of equal drawings")
        check(run("validate", EXAMPLE)[0] == 0, "validate")
        old = d / "old.4DW"
        old.write_bytes(b"\0\1\2\3" * 50)
        code, out, _ = run("validate", old)
        check(code == 3 and b"false" in out, f"old binary file: {code} {out[:100]}")


for test in (options, lines, files):
    test()
print("cli: ok" if not failed else f"cli: {failed} failed")
sys.exit(1 if failed else 0)
