#!/usr/bin/env python3
"""Generate the generated parts of the manual and check the rest.

- docs/manual/reference: one page per theme from contracts/commands.json (syntax, contract, errors),
  contracts/errors.json and docs/manual/reference/parameters.json (parameter descriptions, by hand);
  codes.md from the model, event and menu contracts.
- docs/compatibility.md: what each of the 2004 commands does now.
- Samples: the lines between "// manual:begin" and "// manual:end" of a method of Draw-test are put
  between <!-- BEGIN sample NAME --> and <!-- END sample --> in a page. test_manual runs them.

- Lessons: <!-- BEGIN lesson NAME --> shows a step of Samples/DrawTutorial, which tutorial_check runs.

- Component/DrawKit/Documentation/Classes: the function tables that 4D shows for each class.

Only text between BEGIN and END markers is generated. --check changes nothing and fails when a page
is out of date, a sample is not shown, a parameter has no description, or a link or picture is missing."""
import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MANUAL = ROOT / "docs/manual"
REFERENCE = MANUAL / "reference"
METHODS = ROOT / "Draw/Draw-test/Project/Sources/Methods"
LESSONS = ROOT / "Samples/DrawTutorial/Project/Sources/Methods"
PAGES = {"Area Control": "How an area behaves: menus, events, errors, the view.", "Area Options": "What an area shows, and its preferences.",
         "Areas": "Offscreen areas, files, pictures and fields.", "Binding": "Keep fields and the selected object in step.",
         "Get Attributes": "Read what an object looks like.", "Import and Export": "Move attributes and polygons through arrays.",
         "Object Creation": "Draw objects.", "Object Manipulation": "Move, size, rotate, order, group, lock and delete objects.",
         "Object Selection": "Select objects.", "Printing": "Print drawings.", "References": "Show fields and expressions in text.",
         "Rulers": "Units, scale and origin.", "Set Attributes": "Change what an object looks like.",
         "Utilities": "Areas, colours, fonts and the clipboard.", "Extensions": "Commands the 2004 plug-in did not have."}
TYPES = {"L": "Longint", "8": "Real", "T": "Text", "P": "Picture", "Y": "Array", "J": "Object", "O": "BLOB"}
FILE_ERRORS = "Errors below 0 come from the file system: -36 read or write error, -43 no such file, -49 the file is in use, -54 no permission."
BEGIN = re.compile(r"<!-- BEGIN (?P<kind>[a-z]+)(?: (?P<arg>[^ ]+))? -->\n(?P<body>.*?)<!-- END (?P=kind) -->", re.S)
load = lambda name: json.loads((ROOT / "contracts" / f"{name}.json").read_text(encoding="utf-8"))
slug = lambda s: re.sub(r"[^a-z0-9]+", "-", s.lower()).strip("-")
cell = lambda s: str(s).replace("|", "\\|").replace("\n", " ")
words = lambda key: re.sub(r"(?<=[a-z])(?=[A-Z])", " ", key).lower()


def sentence(contract):
    text = contract.replace("(Legacy codes tab)", "(see [Menu and tool codes](codes.md#menu-and-tool-codes))").replace(
        "; see Persistence", "; see [Fields](../04-database.md)").replace("Options: see Rendering and export.", "").replace(
        "(schema: document)", "").replace("the documented keys", "the keys").replace("<", "&lt;")
    return text.replace("Merges documented keys", "Merges keys").strip()


def command(c, names, notes, errors, used, missing):
    syntax = c["legacySyntax"] or f"{c['name']} ({'; '.join(p['name'] for p in c['params'])})" + (f" → {c['returns']}" if c["returns"] else "")
    out = [f"### {c['name']}", "", f"`{syntax}`", "", sentence(c["contract"]), ""]
    if c["params"]:
        out += ["| Parameter | Type | | Description |", "|:--|:--|:--|:--|"]
        optional = syntax.split("{", 1)[1] if "{" in syntax else ""
        for p in c["params"]:
            text = notes.get(f"{c['name']}.{p['name']}", notes.get(p["name"]))
            if not text:
                missing.append(f"parameters.json: {c['name']}.{p['name']} has no description")
            if p["dir"] == "out":
                text = re.sub(r"[;,] -?\d no change|[;,] -1 leaves it alone", "", text or "")
            more = " Optional." if re.search(rf"\b{re.escape(p['name'])}\b", optional) else ""
            text = cell(text or "")
            out.append(f"| `{p['name']}` | {TYPES[p['token'][1]]} | {'←' if p['dir'] == 'out' else '→'} | {text}{'' if text.endswith('.') else '.'}{more} |")
        out.append("")
    if c["returns"]:
        out += [f"**Returns** {c['returns']}", ""]
    codes = [e for e in c["errors"] if e.lstrip("-").isdigit()]
    if codes:
        out += ["**Errors** " + ", ".join(f"[{e}](errors.md#error-{e} \"{errors.get(int(e), '')}\")" for e in codes)
                + (", and [file errors](errors.md)" if len(codes) != len(c["errors"]) else ""), ""]
    if not c["threadSafe"]:
        out += ["Runs only in a **cooperative** process, compiled or not (error 69 elsewhere).", ""]
    if c["name"] in used:
        out += ["**Example** " + ", ".join(f"[{n[7:].replace('_', ' ')}](../{page}#sample-{slug(n[7:])})" for page, n in used[c["name"]]), ""]
    return "\n".join(out)


def codes_page():
    model, events, menus, palette = load("model"), load("events"), load("menu-commands"), load("palette")
    locks = {l["attributeNum"]: l for l in model["locks"]}
    out = ["## Attributes", "", "One number stands for an attribute everywhere: in arrays, binds, searches and locks. The mask of `DR LOCK` is 2 to the power of that number.", "",
           "| Code | Attribute | Type | Can be set | Can be searched | Lock mask |", "|--:|:--|:--|:--|:--|:--|"]
    for a in model["attributes"]:
        l = locks.get(a["code"])
        out.append(f"| {a['code']} | {words(a['key'])} | {a['idealType']} | {'yes' if a['modifiable'] else ''} | {'yes' if a['searchable'] else ''} | {str(l['mask']) + ' (' + words(l['key']) + ')' if l else ''} |")
    out += ["", "## Object types", "", "| Code | Type |", "|--:|:--|"] + [f"| {k} | {v} |" for k, v in model["objectTypes"].items()]
    names = "inch foot yard mile millimeter centimeter decimeter meter decameter kilometer point".split()
    out += ["", "## Units", "", "Only 1, 6 and 11 can be base units.", "", "| Code | Unit |", "|--:|:--|"] + [f"| {i} | {n} |" for i, n in enumerate(names, 1)]
    out += ["", "## Events", "", f"A new area receives event {events['defaultMask']} only; `DR EVENT FILTER` changes that.", "", "| Code | Event |", "|--:|:--|"] + [f"| {e['code']} | {words(e['key'])} |" for e in events["events"]]
    items = ["Rulers", "Ruler lines", "Page breaks", "Coordinates panel", "Menu bar", "Tool palette", "Scroll bars", "Area border", "Print area", "Paper", "Pasteboard", "Zoom percentage"]
    out += ["", "## Display items", "", "`DR SET DISPLAY` takes the number, `DR DISPLAY OPTIONS` a sum of the values.", "", "| Number | Value | Item |", "|--:|--:|:--|"] + [f"| {i} | {1 << i - 1} | {n} |" for i, n in enumerate(items, 1)]
    panel = ["Width", "Height", "Horizontal scale in percent, while sizing", "Vertical scale in percent, while sizing", "Horizontal movement, while dragging", "Vertical movement, while dragging", "Length of a line", "Angle"]
    out += ["", "## Coordinate panel", "", "| Value | Item |", "|--:|:--|"] + [f"| {1 << i} | {n} |" for i, n in enumerate(panel)]
    out += ["", "## Patterns", "", "1 none, 2 white, 3 solid. 4 to 36 are the 8 × 8 patterns of the 2004 plug-in, drawn sharp at every size.", "", "![The 36 patterns](../images/patterns.png)"]
    out += ["", "## Text styles", "", "The sum of 1 bold, 2 italic, 4 underline, 8 outline and 16 shadow. 0 is plain.", ""]
    out += ["## Menu and tool codes", "", "For `DR DO COMMAND`, `DR MENU STATUS`, `DR EXPERT COMMAND` and `DR ON MENU`.", "", "| Menu | Item | Code |", "|:--|:--|--:|"]
    out += [f"| {m['menu']} | {cell(m['name'])} | {m.get('code', str(m.get('first')) + '-' + str(m.get('last')))} |" for m in menus["commands"]]
    out += ["", "## Palette", "", "The first 16 of the 256 colours of `DR Index to color`.", "", "| Index | Colour |", "|--:|:--|"]
    for i, e in enumerate(palette["entries"][:16], 1):
        rgb = e if isinstance(e, str) else e.get("rgb", e.get("color"))
        out.append(f"| {i} | `{rgb if isinstance(rgb, str) else '#%06X' % rgb}` |")
    return "\n".join(out) + "\n"


def compatibility(commands, page):
    out = []
    for theme in PAGES:
        rows = [c for c in commands if c["theme"] == theme and c["status"] != "extension"]
        if rows:
            out += [f"### {theme}", "", "| Command | Status | What it does now |", "|:--|:--|:--|"]
            out += [f"| [{c['name']}](manual/reference/{page(theme)}#{slug(c['name'])}) | {c['status']}{'' if c['threadSafe'] else ', cooperative only'} | "
                    + cell(sentence(c["contract"])).replace("(codes.md", "(manual/reference/codes.md").replace("(../04", "(manual/04") + " |" for c in rows] + [""]
    return "\n".join(out)


def sample(name):
    lines = (METHODS / f"{name}.4dm").read_text(encoding="utf-8").splitlines()
    shown = lines[lines.index("// manual:begin") + 1:lines.index("// manual:end")]
    return "\n".join(re.sub("^// 2004: ", "", l.rstrip()) for l in shown if not l.rstrip().endswith("manual:hide"))


# Functions whose names say it all have no comment in the source.
PLAIN = {"ok": "True when no error was collected.", "clearErrors": "Empties `.errors`.", "document": "The drawing as an object. Assign one to replace the drawing.",
         "size": "The page's width and height.", "rectangle": "`$corner` is the corner radius, 0 for square corners.", "oval": "The oval inside the rectangle.", "line": "From one point to the other.",
         "all": "Every object, back to front.", "selected": "The objects the user has selected.", "exists": "False once the object is deleted.", "name": "Names it.", "refnum": "Sets the reference number.",
         "moveBy": "Moves by a distance.", "toFront": "In front of all others.", "toBack": "Behind all others.", "hide": "Hides it, or shows it with False.", "delete": "Deletes it.", "length": "How many members.",
         "data": "The `data` of each member."}


def drawkit(cls):
    lines = (ROOT / f"Component/DrawKit/Project/Sources/Classes/{cls}.4dm").read_text(encoding="utf-8").splitlines()
    out, comment, seen, same = ["| Function | |", "|:--|:--|"], [], set(), []
    for line in lines:
        text = line.strip()
        if text.startswith("//"):
            comment += [] if text.startswith("// MARK") else [text[2:].strip()]
            continue
        m = re.match(r"Function (get |set )?([A-Za-z]\w*)\((.*?)\)(?: : ([\w.]+))?", line)
        if m and m[2] not in seen:
            seen.add(m[2])
            about = re.sub(r"\{[^}]*\}|\"[^\"]*\"(?:, \"[^\"]*\")*|\$\w+(?:\.\w+\(.*?\))?", lambda x: f"`{x[0]}`", " ".join(comment)) or PLAIN.get(m[2])
            parameters = "; ".join(p.split(":")[0].strip() for p in m[3].split(";")) if m[3] else ""
            result = "" if not m[4] else f" → {m[4].replace('cs.', 'cs.Draw.')}"
            if cls == "Selection" and not comment and m[2] not in ("length", "data"):
                same.append(f"`{m[2]}`")
            else:
                out.append(f"| `.{m[2]}{'' if m[1] else '(' + parameters + ')'}`{result} | {cell(about)} |")
        if text:
            comment = []
    if same:
        out += ["", "These do to every member what they do to a shape: " + ", ".join(same) + "."]
    return "\n".join(out) + "\n"


def lesson(name):
    """A step of the tutorial project, which tutorial_check runs."""
    return "\n".join(l.rstrip() for l in (LESSONS / f"{name}.4dm").read_text(encoding="utf-8").splitlines()[2:] if not l.startswith("return "))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    check = parser.parse_args().check
    commands = [c for c in load("commands")["commands"] if c["name"].startswith("DR ")]
    errors = {e["code"]: e["message"] for e in load("errors")["errors"]}
    notes = json.loads((REFERENCE / "parameters.json").read_text(encoding="utf-8"))
    page = lambda theme: slug(theme) + ".md"
    problems, outputs = [], {}
    names = sorted((c["name"] for c in commands), key=len, reverse=True)
    call = re.compile("|".join(map(re.escape, names)))
    pages = [p for p in sorted([*MANUAL.glob("*.md"), ROOT / "docs/migration/README.md", ROOT / "docs/compatibility.md"]) if p.exists()]
    used, shown = {}, set()
    for p in pages:
        for m in BEGIN.finditer(p.read_text(encoding="utf-8")):
            if m["kind"] == "sample":
                shown.add(m["arg"])
                if p.parent == MANUAL:
                    for n in sorted(set(call.findall(sample(m["arg"])))):
                        used.setdefault(n, []).append((p.name, m["arg"]))
    blocks = {("compatibility", None): compatibility(commands, page)} | {("drawkit", c): drawkit(c) for c in ("Area", "Shape", "Selection", "Style", "Window")}
    for p in pages:
        def fill(m):
            body = f'<a id="sample-{slug(m["arg"][7:])}"></a>\n\n```4d\n{sample(m["arg"])}\n```\n' if m["kind"] == "sample" else f'```4d\n{lesson(m["arg"])}\n```\n' if m["kind"] == "lesson" else blocks[(m["kind"], m["arg"])]
            return f"<!-- BEGIN {m['kind']}{' ' + m['arg'] if m['arg'] else ''} -->\n{body}<!-- END {m['kind']} -->"
        outputs[p] = BEGIN.sub(fill, p.read_text(encoding="utf-8"))
    for c in ("Area", "Shape", "Selection", "Style", "Window"):      # what 4D shows for the class
        outputs[ROOT / f"Component/DrawKit/Documentation/Classes/{c}.md"] = f"<!-- Generated by tools/gen_manual.py. Do not edit. -->\n\n# cs.Draw.{c}\n\n{blocks[('drawkit', c)]}"
    head = "<!-- Generated by tools/gen_manual.py. Do not edit. -->\n\n"
    index = ["# Command reference", "", head.strip(), "", f"{len(commands)} commands. `→` marks what you pass, `←` what the command fills in.",
             "Every command also sets the process's error, which `DR Error` returns. Besides the errors listed, any command can answer 8 or 51 (memory), 69 (not allowed in this process) and 32767 (an error of 4D).", "",
             "See also [Codes](codes.md) and [Error codes](errors.md).", "", "| Theme | Commands |", "|:--|:--|"]
    for theme, about in PAGES.items():
        members = [c for c in commands if c["theme"] == theme]
        toc = ["| Command | |", "|:--|:--|"] + [f"| [{c['name']}](#{slug(c['name'])}) | {cell(sentence(c['contract']))} |" for c in members]
        outputs[REFERENCE / page(theme)] = f"# {theme}\n\n{head}{about}\n\n" + "\n".join(f"- [{c['name']}](#{slug(c['name'])})" for c in members) + "\n\n" \
            + "\n".join(command(c, names, notes, errors, used, problems) for c in members)
        index.append(f"| [{theme}]({page(theme)}) | " + ", ".join(f"[{c['name'][3:]}]({page(theme)}#{slug(c['name'])})" for c in members) + " |")
    outputs[REFERENCE / "README.md"] = "\n".join(index) + "\n"
    outputs[REFERENCE / "codes.md"] = f"# Codes\n\n{head}" + codes_page()
    outputs[REFERENCE / "errors.md"] = f"# Error codes\n\n{head}`DR Error` returns the code of the last `DR` command in the process, and its message.\n\n{FILE_ERRORS}\n\n| Code | Message |\n|--:|:--|\n" \
        + "\n".join(f'| <a id="error-{c}"></a>{c} | {cell(m)} |' for c, m in sorted(errors.items()) if c) + "\n"
    stale = [p for p, text in outputs.items() if not p.exists() or p.read_text(encoding="utf-8") != text]
    if not check:
        for p in stale:
            p.write_bytes(outputs[p].encode("utf-8"))
    elif stale:
        problems.append("out of date, run tools/gen_manual.py: " + ", ".join(str(p.relative_to(ROOT)) for p in stale))
    problems += [f"{m.stem}.4dm is shown nowhere" for m in METHODS.glob("manual_*.4dm") if m.stem not in shown]
    anchors = {p: {slug(re.sub(r"[`*]", "", h)) for h in re.findall(r"^#+ (.+)$", t, re.M)} | set(re.findall(r'id="([^"]+)"', t)) for p, t in outputs.items()}
    names = {c["name"] for c in json.loads((ROOT / "contracts/commands.json").read_text(encoding="utf-8"))["commands"]}
    for p, text in outputs.items():
        for found in re.findall(r"`(DR [A-Za-z][A-Za-z ]*[A-Za-z])[`(]", re.sub(r"```.*?```", "", text, flags=re.S)):
            if found not in names:
                problems.append(f"{p.relative_to(ROOT)}: {found} is not a command")
        for target in re.findall(r"\]\(([^)\s]+)", re.sub(r"```.*?```", "", text, flags=re.S)):
            if re.match(r"[a-z]+:", target):
                continue
            file, _, fragment = target.partition("#")
            q = (p.parent / file).resolve() if file else p
            if not q.exists():
                problems.append(f"{p.relative_to(ROOT)}: {target} does not exist")
            elif fragment and q in anchors and fragment not in anchors[q]:
                problems.append(f"{p.relative_to(ROOT)}: no heading {target}")
    if problems:
        sys.exit("\n".join(problems))
    print("Manual is up to date." if check else f"Wrote {len(stale)} of {len(outputs)} pages.")


if __name__ == "__main__":
    main()
