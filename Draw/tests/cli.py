#!/usr/bin/env python3
"""Tests of drawctl from the outside: options, exec, responses, and the files it writes.

    tests/cli.py <drawctl>"""
import json
import os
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
SCHEMAS = HERE.parents[1] / "contracts/schemas"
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
    """The part of JSON Schema that the schemas in contracts use."""
    if "$ref" in schema:
        node = root
        for k in schema["$ref"].lstrip("#/").split("/"):
            node = node[k]
        return valid(value, node, root)
    if "oneOf" in schema and sum(valid(value, s, root) for s in schema["oneOf"]) != 1:
        return False
    if any(not valid(value, s, root) for s in schema.get("allOf", [])) or ("not" in schema and valid(value, schema["not"], root)):
        return False
    if "if" in schema and not valid(value, schema.get("then" if valid(value, schema["if"], root) else "else", {}), root):
        return False
    if isinstance(value, str) and not (re.search(schema.get("pattern", ""), value) and schema.get("minLength", 0) <= len(value) <= schema.get("maxLength", 1e9)):
        return False
    if type(value) in (int, float) and not (schema.get("minimum", -1e99) <= value <= schema.get("maximum", 1e99) and schema.get("exclusiveMinimum", -1e99) < value < schema.get("exclusiveMaximum", 1e99)):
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
        if any(k in value and any(n not in value for n in needs) for k, needs in schema.get("dependentRequired", {}).items()):
            return False
        for k, v in value.items():
            extra = schema.get("additionalProperties", True)
            s = p.get(k, extra)
            if s is False or (isinstance(s, dict) and not valid(v, s, root)):
                return False
    if isinstance(value, list) and not schema.get("minItems", 0) <= len(value) <= schema.get("maxItems", 1e9):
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
    with tempfile.TemporaryDirectory() as folder:  # without --root: the current folder, for files that do not exist yet
        save = lambda i, p: json.dumps({"id": i, "cmd": "DR SAVE DOCUMENT", "args": [1, p, "", 0]})
        r = subprocess.run([str(Path(TOOL).resolve()), "exec"], input="\n".join([json.dumps({"id": 0, "cmd": "DR New offscreen area", "args": []}), save(1, "new.4dw"), save(2, "../new.4dw")]).encode(),
                           capture_output=True, timeout=60, cwd=folder)
        check([json.loads(x).get("error") for x in r.stdout.splitlines()] == [0, 0, -54] and (Path(folder) / "new.4dw").exists(), f"relative paths: {r.stdout}")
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


def session(requests, folder="."):
    """The answers of one exec, by request: (command, arguments) or an operation."""
    text = [json.dumps({"id": i, **(r if isinstance(r, dict) else {"cmd": r[0], "args": r[1]})}) for i, r in enumerate(requests)]
    code, out, err = run("exec", "--root", folder, data="\n".join(text).encode())
    answers = [json.loads(x) for x in out.splitlines()]
    check(len(answers) == len(requests), f"exec: exit {code} {err}")
    return answers


NEW = {
    "shadow": {"dx": 0, "dy": 3, "blur": 10, "color": "#102A43", "opacity": 0.25},
    "fill": {"opacity": 0.8, "gradient": {"kind": "linear", "angle": 270, "stops": [{"at": 0, "shade": 0.2}, {"at": 1, "color": "#112233"}]}},
    "line": {"dash": [4, 2], "cap": "round", "join": "round"},
    "data": {"source": "rooms", "key": 7, "rules": [
        {"set": "fill.color", "when": [{"field": "free", "op": ">", "value": 0}, {"field": "kind", "op": "in", "value": ["a", "b"]}, {"field": "note", "op": "empty"}], "value": "#BFE8C5"},
        {"set": "line.width", "field": "load", "scale": {"from": [0, 100], "to": [1, 5]}}]}}


def format2():  # both document schemas agree with what is written and read
    schemas = [json.loads((SCHEMAS / n).read_text()) for n in ("document.schema.json", "document-2.schema.json")]
    a = session([("DR New offscreen area", []), ("DR Draw rectangle", [1, 1, 1, 3, 2, 0, 0]), ("DR Draw oval", [1, 5, 1, 7, 2, 0]), ("DR Draw line", [1, 3, 1, 5, 1, 0]),
                 ("DR Get document", [1]), ("DR SET OBJECT", [1, 1, NEW]), ("DR SET OBJECT", [1, 3, {"connector": {"from": {"object": 1}, "to": {"object": 2, "port": "top", "gap": 3}, "route": "elbow"}}]), ("DR Get document", [1])])
    check(all(x["ok"] for x in a), f"format 2: {a}")
    old, new = a[4]["result"], a[7]["result"]
    check((old["version"], new["version"]) == (1, 2), "the lowest version that holds the drawing")
    check(valid(old, schemas[0], schemas[0]), "version 1 fits its schema")
    check(valid(new, schemas[1], schemas[1]), f"version 2 fits its schema: {json.dumps(new)}")
    check(not valid(new, schemas[0], schemas[0]), "the schemas differ")
    # What one refuses, the other refuses
    wrong = [("shadow", {"blur": -1}), ("shadow", {"size": 1}), ("fill", {"pattern": 3, "color": "#000000", "gradient": {"kind": "linear", "stops": [{"at": 0}, {"at": 1, "shade": 1}]}}),
             ("line", {"pattern": 3, "color": "#000000", "width": 1, "dash": [1]}), ("data", {"key": True}), ("data", {"rules": [{"set": "x", "value": 1}]}), ("data", {"rules": [{"set": "text", "value": "a", "field": "b"}]}),
             ("data", {"rules": [{"set": "level", "field": "a", "when": [{"field": "b", "op": "in", "value": 1}]}]}), ("data", {"rules": [{"set": "level", "value": 1, "scale": {"from": [0, 1], "to": [0, 1]}}]}), ("connector", {"route": "elbow"})]
    for name, value in wrong:
        d = json.loads(json.dumps(new))
        d["objects"][0][name] = value
        r = session([("DR New offscreen area", []), ("DR SET DOCUMENT", [1, d, 0])])[1]
        check(r["error"] == 52, f"refused by the plugin: {name} {value}: {r}")
        check(not valid(d, schemas[1], schemas[1]), f"refused by the schema: {name} {value}")


def editor():  # the connector tool and the panels, by mouse and keyboard
    def drag(a, b):
        steps = [{"type": "mouseMove", "x": a[0] + (b[0] - a[0]) * i / 6, "y": a[1] + (b[1] - a[1]) * i / 6} for i in range(7)]
        return {"op": "input", "area": 1, "events": [steps[0], {"type": "mouseDown", "x": a[0], "y": a[1]}, *steps[1:], {"type": "mouseUp", "x": b[0], "y": b[1]}]}
    key = lambda k: {"op": "input", "area": 1, "events": [{"type": "key", "key": k}]}
    boxes = [("DR New offscreen area", []), ("DR Draw rectangle", [1, 1, 1, 2.5, 1.8, 0, 0]), ("DR Draw rectangle", [1, 3.6, 1, 5.1, 1.8, 0, 0]), ("DR Draw text", [1, 3.6, 1.2, 5.1, 1.6, "Check", 0, 0]), ("DR SET FILL ATTRIBUTES", [1, -1, 3, 0xBBDDFF])]
    tool, first, second = ("DR DO COMMAND", [1, 10]), (265, 136), (452, 136)
    a = session(boxes + [tool, drag(first, second), ("DR Get object", [1, 4]), ("DR SELECT", [1, -1, 0]), drag((480, 157), (480, 300)), ("DR Get object", [1, 4]), ("DR Count", [1, -1])])
    line = a[7].get("result", {})
    check(line.get("connector", {}).get("from") == {"object": 1} and line["connector"].get("to") == {"object": 2}, f"dropped on a label, attached to its box: {a[7]}")
    check(a[10]["result"]["endpoints"] != line["endpoints"], "the line follows a dragged box")
    check(a[11]["result"] == 4, "one line was made")
    a = session(boxes + [tool, drag((200, 400), (300, 440)), ("DR Get object", [1, 4])])
    check("from" not in a[7]["result"]["connector"] and "to" not in a[7]["result"]["connector"], f"free ends: {a[7]}")
    # A drag that starts on an object that can't move, such as a plan at the back, selects what is on it
    plan = [boxes[0], ("DR Draw rectangle", [1, 0.5, 0.5, 7, 6, 0, 0]), ("DR LOCK", [1, 1, 128, 1]), *boxes[1:], ("DR SELECT", [1, -1, 0])]
    around, spot = ((185, 85), (530, 200)), (300, 300)
    ids = [{"cmd": "DR Get ID", "args": [1, 0, i]} for i in (1, 2, 3)]
    a = session(plan + [drag(*around), ("DR Count", [1, 0]), *ids, drag(spot, spot), ("DR Count", [1, 0]), ids[0], drag(spot, (320, 320)), ("DR Count", [1, 0])])
    n = len(plan)
    check(a[n + 1]["result"] == 3 and [x["result"] for x in a[n + 2:n + 5]] == [2, 3, 4], f"a drag on a locked plan selects: {a[n + 1:n + 5]}")
    check(a[n + 6]["result"] == 1 and a[n + 7]["result"] == 1, f"a click selects the plan: {a[n + 6:n + 8]}")
    check(a[n + 9]["result"] == 0, f"a drag around nothing: {a[n + 9]}")
    # Every panel: Escape changes nothing, OK without a change changes nothing
    linked = boxes + [("DR SET OBJECT", [1, 1, {"data": NEW["data"], "shadow": NEW["shadow"]}]), ("DR SET OBJECT", [1, 2, {"fill": NEW["fill"]}]), tool, drag(first, second)]
    for panel in (4018, 4023, 4024, 4025):
        for end in ("escape", "enter"):
            a = session(linked + [("DR SELECT", [1, 4 if panel == 4023 else 1, 2]), ("DR Get document", [1]), ("DR DO COMMAND", [1, panel]), key(end), ("DR Get document", [1])])
            check(a[-1]["result"] == a[-4]["result"], f"panel {panel} {end} changes nothing: {json.dumps(a[-4]['result']['objects'])} {json.dumps(a[-1]['result']['objects'])}")


def pdf():  # drawctl pdf, and the panel of Place PDF Page
    locked = HERE / "documents/locked.pdf"
    with tempfile.TemporaryDirectory() as folder:
        plan, png = Path(folder) / "plan.pdf", Path(folder) / "page.png"
        check(run("render", EXAMPLE, "--output", plan)[0] == 0, "a PDF to place")
        code, out, _ = run("pdf", plan)
        width, height = (float(v) for v in out.split(b" x "))
        check(code == 0 and width > 100, f"page sizes: {out}")
        check(run("pdf", plan, "--page", 1, "--output", png, "--dpi", 144)[0] == 0 and png.read_bytes()[:4] == b"\x89PNG", "a page as PNG")
        size = struct.unpack(">II", png.read_bytes()[16:24])
        check(abs(size[0] - 2 * width) <= 1 and abs(size[1] - 2 * height) <= 1, f"144 dpi: {size}")
        check([run("pdf", plan, "--page", 2, "--output", png)[0], run("pdf", plan, "--page", 1)[0], run("pdf", EXAMPLE)[0], run("pdf", locked)[0],
               run("pdf", locked, "--password", "open sesame")[0]] == [1, 2, 3, 3, 0], "exit codes")
    key = lambda k: {"op": "input", "area": 1, "events": [{"type": "key", "key": k}]}
    frame = {"op": "input", "area": 1, "events": [{"type": "mouseMove", "x": 5, "y": 5}]}  # as in the window, where one is drawn before the next key
    typed = lambda t: {"op": "input", "area": 1, "events": [{"type": "text", "text": t}]}
    os.environ["DR_FILE"] = "locked.pdf"
    begin = [("DR New offscreen area", []), ("DR DO COMMAND", [1, 1015]), frame]
    try:
        a = session(begin + [typed("guess"), key("enter"), frame, typed("open sesame"), key("enter"), ("DR Count", [1, -1]), frame, key("enter"), ("DR Get document", [1])], str(locked.parent))
        d = a[-1]["result"]
        check(a[8]["result"] == 0 and len(d["objects"]) == 1, f"placed after the right password: {a[8]}")
        check(d["objects"][0]["frame"] == {"x": 0, "y": 0, "width": 300, "height": 200} and d["objects"][0]["locks"] != 0, f"in its real size, locked: {d['objects'][0]}")
        check([d["settings"]["width"], d["settings"]["height"]] == [300, 200], f"an empty drawing takes the page's size: {d['settings']}")
        check("sesame" not in json.dumps(d), "the password is not kept")
        a = session(begin + [typed("open sesame"), key("enter"), frame, key("escape"), ("DR Count", [1, -1])], str(locked.parent))
        check(a[-1]["result"] == 0, "Escape places nothing")
    finally:
        del os.environ["DR_FILE"]


for test in (options, lines, files, format2, editor, pdf):
    test()
print("cli: ok" if not failed else f"cli: {failed} failed")
sys.exit(1 if failed else 0)
