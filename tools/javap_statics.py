"""Evaluate constant array initialisers in a class `static {}` block (javap -c output).

Usage: py -I tools/javap_statics.py reference/javap/u.txt
Only handles constant pushes, array creation/stores and putstatic; anything
else marks the value as unknown.
"""
import re
import sys

INSN = re.compile(r"^\s+(\d+): ([a-z]\w*)\s*(.*)$")


def main():
    lines = [l for l in open(sys.argv[1], encoding="utf-8").read().splitlines() if l.strip()]
    start = next(i for i, l in enumerate(lines) if l.strip().endswith("static {};"))
    stack, out = [], []
    for line in lines[start + 2:]:
        m = INSN.match(line)
        if not m:
            if line.startswith("  ") and not line.startswith("   "):
                break
            continue
        op, rest = m.group(2), m.group(3)
        operand = rest.split("//")[0].strip()
        comment = rest.split("//", 1)[1].strip() if "//" in rest else ""
        c = re.match(r"[il]const_(m1|\d)$", op)
        if c:
            stack.append(-1 if c.group(1) == "m1" else int(c.group(1)))
        elif op in ("bipush", "sipush"):
            stack.append(int(operand))
        elif op.startswith("ldc"):
            v = comment.split(None, 1)[1] if " " in comment else comment
            try:
                stack.append(int(v))
            except ValueError:
                stack.append(v)
        elif op in ("newarray", "anewarray"):
            n = stack.pop()
            stack.append([None] * n if isinstance(n, int) else ["?"])
        elif op == "dup":
            stack.append(stack[-1])
        elif op.endswith("astore") and len(op) == 7:
            v, i, a = stack.pop(), stack.pop(), stack.pop()
            if isinstance(a, list) and isinstance(i, int) and i < len(a):
                if op == "castore" and isinstance(v, int):
                    v = chr(v)
                a[i] = v
        elif op == "putstatic":
            out.append((comment.replace("Field ", ""), stack.pop() if stack else "?"))
        elif op == "return":
            break
        else:
            stack.append(f"<{op} {operand} {comment}>")
    for name, val in out:
        print(f"{name} = {val}")


if __name__ == "__main__":
    main()
