#!/usr/bin/env python3
"""How much of the original J2ME game the port covers (class / method / resource level).

Usage:
  py -I coverage_audit.py --reference reference --src cpp/src --jar game.jar --out docs/COVERAGE.md
        [--events-table docs/EVENT_COMMANDS.md --events-source cpp/src/event_runtime.cpp]

Inputs:
  <reference>/pseudo/*.txt          every original class and method (decompile_jar.py)
  <reference>/coverage_status.json  hand-maintained status per class, created on the first run:
      {"classes": {"a": {"role": "...", "status": "done|partial|replaced|not_needed|missing|unknown",
                         "port": "file.cpp", "gaps": ["..."], "methods": {"void a(int)": "done"}}},
       "resources": [{"pattern": "regex", "status": "missing|partial|done", "note": "..."}]}
  --src                             the port; C++ comments that cite `cls.method` count as citations
  --jar                             every non-class resource must be referenced by a path literal
                                    in the port or explained in "resources"
  --events-table / --events-source  optional: a markdown table `| 12 | `NAME` | uses |` of script
                                    opcodes and the source with `case 12:` handlers
Writes the markdown report and <reference>/coverage.json. Coverage % counts pseudo-code lines:
done / replaced / not_needed in full, partial as half.
"""
import argparse
import json
import re
import zipfile
from pathlib import Path

DONE = {"done", "replaced", "not_needed"}
ORDER = ["missing", "unknown", "partial", "done", "replaced", "not_needed"]
SOURCE_EXT = (".c", ".cc", ".cpp", ".h", ".hpp", ".inc")


def port_sources(dirs):
    text = []
    for d in dirs:
        for p in Path(d).rglob("*"):
            if p.suffix in SOURCE_EXT and p.stat().st_size < 4_000_000:
                text.append(p.read_text(encoding="utf-8", errors="ignore"))
    return "\n".join(text)


def classes(pseudo):
    out = {}
    for path in sorted(pseudo.glob("*.txt")):
        text = path.read_text(encoding="utf-8")
        methods = [m.rstrip(";") for m in re.findall(r"^== (.*);?$", text, re.M)]
        out[path.stem] = {"methods": methods, "lines": text.count("\n")}
    return out


def method_name(header):
    match = re.search(r"(\w+)\(", header)
    return match.group(1) if match else header


def audit_classes(found, status, src):
    rows, problems = [], []
    for name, info in found.items():
        entry = status.setdefault(name, {"role": "?", "status": "unknown"})
        if entry["status"] not in ORDER:
            problems.append(f"class `{name}` has unknown status {entry['status']}")
        short = name.rsplit("_", 1)[-1]
        cited = sorted(set(re.findall(r"(?<![A-Za-z_])" + re.escape(short) + r"\.([A-Za-z_]\w*)\b", src)))
        names = sorted({method_name(h) for h in info["methods"] if f" {short}(" not in f" {h}"})
        overrides = entry.get("methods", {})
        rows.append({"class": name, "role": entry.get("role", ""), "status": entry["status"],
                     "methods": len(info["methods"]), "lines": info["lines"], "port": entry.get("port", ""),
                     "gaps": entry.get("gaps", []), "cited_methods": cited,
                     "uncited_methods": [n for n in names if n not in cited and n not in overrides]
                     if entry["status"] in ("partial", "unknown", "done") else []})
    return rows, problems


def audit_events(table_path, source_path):
    table = Path(table_path).read_text(encoding="utf-8")
    ops = [(int(n), name, int(c)) for n, name, c in re.findall(r"^\| (\d+) \| `([^`]+)` \| (\d+) \|", table, re.M)]
    cases = {int(n) for n in re.findall(r"case (\d+)\s*:", Path(source_path).read_text(encoding="utf-8"))}
    return [{"opcode": n, "name": name, "uses_in_jar": c, "ported": n in cases} for n, name, c in ops]


def path_patterns(src, extensions):
    """Resource paths the port builds: literals with %d/%02d/%s, or prefixes followed by '+'."""
    ext = "|".join(re.escape(e) for e in extensions)
    patterns = []
    for literal, after in re.findall(r'"/?([a-zA-Z0-9_%./-]+/[a-zA-Z0-9_%./-]*)"\s*(\+?)', src):
        body = re.escape(literal).replace("%02d", r"\d{2}").replace("%d", r"\d+").replace("%s", r"\w+")
        tail = r".*" if after or literal.endswith("/") else rf"(_\d+)?(\.({ext}))?"
        patterns.append(re.compile("^" + body + tail + "$"))
    return patterns


def audit_resources(jar, src, known):
    names = [n for n in zipfile.ZipFile(jar).namelist()
             if not n.endswith(("/", ".class")) and not n.startswith("META-INF")]
    extensions = sorted({n.rsplit(".", 1)[1] for n in names if "." in n.rsplit("/", 1)[-1]})
    patterns = path_patterns(src, extensions)
    rules = [(re.compile(k["pattern"]), k) for k in known]
    groups = {}
    for name in sorted(names):
        top = name.split("/")[0] if "/" in name else "(root)"
        g = groups.setdefault(top, {"total": 0, "unreferenced": [], "known_gaps": {}})
        g["total"] += 1
        rule = next((k for r, k in rules if r.search(name)), None)
        if rule and rule["status"] in ("missing", "partial"):
            g["known_gaps"].setdefault(rule.get("note", rule["pattern"]), []).append(name)
        elif not rule and not any(p.match(name) for p in patterns):
            g["unreferenced"].append(name)
    return groups


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--reference", default="reference")
    ap.add_argument("--src", action="append", required=True)
    ap.add_argument("--jar")
    ap.add_argument("--out", default="docs/COVERAGE.md")
    ap.add_argument("--events-table")
    ap.add_argument("--events-source")
    a = ap.parse_args()
    ref = Path(a.reference)
    status_path = ref / "coverage_status.json"
    data = json.loads(status_path.read_text(encoding="utf-8")) if status_path.exists() else {"classes": {}, "resources": []}
    src = port_sources(a.src)
    rows, problems = audit_classes(classes(ref / "pseudo"), data["classes"], src)
    status_path.write_text(json.dumps(data, ensure_ascii=False, indent=1), encoding="utf-8")  # new classes appear as unknown
    events = audit_events(a.events_table, a.events_source) if a.events_table and a.events_source else []
    resources = audit_resources(a.jar, src, data.get("resources", [])) if a.jar else {}

    total = sum(r["lines"] for r in rows)
    by = {s: sum(r["lines"] for r in rows if r["status"] == s) for s in ORDER}
    covered = sum(by[s] for s in DONE) + by["partial"] // 2
    md = ["# Coverage of the original (generated by coverage_audit.py)", "",
          "Edit statuses in `coverage_status.json`, then rerun.", "",
          f"**Logic:** {100 * covered / total if total else 0:.0f}% of {total} pseudo-code lines in {len(rows)} classes "
          "(done / replaced / not_needed in full, partial as half).", "",
          "| Status | Classes | Lines |", "|---|---|---|"]
    md += [f"| {s} | {sum(1 for r in rows if r['status'] == s)} | {by[s]} |" for s in ORDER]
    if problems:
        md += ["", "## Problems", ""] + [f"- {p}" for p in problems]
    md += ["", "## Classes", "", "| Class | Role | Status | Methods | Lines | Port | Gaps / uncited methods |", "|---|---|---|---|---|---|---|"]
    for r in sorted(rows, key=lambda r: (ORDER.index(r["status"]) if r["status"] in ORDER else 0, -r["lines"])):
        notes = "; ".join(r["gaps"] + ([f"uncited: {', '.join(r['uncited_methods'][:12])}"] if r["uncited_methods"] else []))
        md.append(f"| `{r['class']}` | {r['role']} | {r['status']} | {r['methods']} | {r['lines']} | {r['port']} | {notes} |")
    if events:
        done = sum(e["ported"] for e in events)
        md += ["", f"## Script opcodes: {done}/{len(events)} ported", "", "| Opcode | Name | Uses | Ported |", "|---|---|---|---|"]
        md += [f"| {e['opcode']} | `{e['name']}` | {e['uses_in_jar']} | {'yes' if e['ported'] else '**no**'} |" for e in events]
    if resources:
        md += ["", "## Resources", "", "| Folder | Files | Unreferenced | Known gaps |", "|---|---|---|---|"]
        for top, g in sorted(resources.items()):
            md.append(f"| `{top}` | {g['total']} | {len(g['unreferenced'])} | {sum(len(v) for v in g['known_gaps'].values())} |")
        for top, g in sorted(resources.items()):
            if g["unreferenced"]:
                md += ["", f"Unreferenced in `{top}`: " + ", ".join(f"`{n}`" for n in g["unreferenced"][:40])]
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out).write_text("\n".join(md) + "\n", encoding="utf-8")
    (ref / "coverage.json").write_text(json.dumps({"classes": rows, "events": events, "resources": resources,
                                                   "problems": problems}, ensure_ascii=False, indent=1), encoding="utf-8")
    print(f"{100 * covered / total if total else 0:.0f}% of {total} lines; problems: {len(problems)}; report -> {a.out}")


if __name__ == "__main__":
    main()
