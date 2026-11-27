"""Translate `javap -c -p -constants` output into readable pseudo-code.

Stack expressions are rebuilt per basic instruction; control flow stays as
labelled gotos.  It is a reading aid only: the output is not compilable and
dup/dup_x variants are approximated.

Usage: py -I tools/javap_pseudo.py reference/javap/al.txt [method-substring]
"""
import re
import sys

INSN = re.compile(r"^\s+(\d+): ([a-z]\w*)\s*(.*)$")
METHOD = re.compile(r"^  (?:[\w.$\[\]<>, ]+ )?([\w$<>]+)\((.*)\);$")
COMMENT = re.compile(r"//\s*(\w+)\s+(.*)$")

BINOPS = {"add": "+", "sub": "-", "mul": "*", "div": "/", "rem": "%", "and": "&",
          "or": "|", "xor": "^", "shl": "<<", "shr": ">>", "ushr": ">>>"}
CMP1 = {"ifeq": "==", "ifne": "!=", "iflt": "<", "ifge": ">=", "ifgt": ">", "ifle": "<="}
CMP2 = {"if_icmpeq": "==", "if_icmpne": "!=", "if_icmplt": "<", "if_icmpge": ">=",
        "if_icmpgt": ">", "if_icmple": "<=", "if_acmpeq": "==", "if_acmpne": "!="}


def method_arity(desc):
    m = re.match(r"\((.*)\)(.*)", desc)
    args, ret = m.group(1), m.group(2)
    n, i = 0, 0
    while i < len(args):
        c = args[i]
        if c == "[":
            i += 1
            continue
        if c == "L":
            i = args.index(";", i)
        n += 1
        i += 1
    return n, ret != "V"


def field_name(ref):
    name, _, typ = ref.partition(":")
    typ = re.sub(r"L(?:[\w/]+/)?([\w$]+);", r"", typ)
    return short_name(name) + "`" + typ


def short_name(ref):
    # Field ce.k:[B  -> ce.k ; Method x.a:(Z)V -> x.a
    ref = ref.split(":")[0]
    return ref.replace("java/lang/", "").replace("java/util/", "").replace("javax/microedition/lcdui/", "")


class Translator:
    def __init__(self, static, arg_count):
        self.stack = []
        self.out = []
        self.static = static
        self.arg_count = arg_count
        self.pending = set()

    def local(self, idx):
        idx = int(idx)
        if not self.static and idx == 0:
            return "this"
        base = 0 if self.static else 1
        if idx - base < self.arg_count:
            return f"p{idx - base + 1}"
        return f"v{idx}"

    def pop(self):
        return self.stack.pop() if self.stack else "<?>"

    def emit(self, pc, text):
        self.out.append(f"{pc:>6}: {text}")

    def step(self, pc, op, rest):
        comment = COMMENT.search(rest)
        operand = rest.split("//")[0].strip()
        st = self.stack
        m = re.match(r"([ilfda])load(?:_(\d))?$", op)
        if m:
            st.append(self.local(m.group(2) if m.group(2) is not None else operand))
            return
        m = re.match(r"([ilfda])store(?:_(\d))?$", op)
        if m:
            name = self.local(m.group(2) if m.group(2) is not None else operand)
            self.emit(pc, f"{name} = {self.pop()}")
            return
        m = re.match(r"([ilfd])const_(m1|\d)$", op)
        if m:
            st.append("-1" if m.group(2) == "m1" else m.group(2))
            return
        if op == "aconst_null":
            st.append("null")
            return
        if op in ("bipush", "sipush"):
            st.append(operand)
            return
        if op.startswith("ldc"):
            st.append(comment.group(2) if comment else operand)
            return
        if op == "iinc":
            var, amt = [x.strip() for x in operand.split(",")]
            self.emit(pc, f"{self.local(var)} += {amt}")
            return
        m = re.match(r"([ilfd])(add|sub|mul|div|rem|and|or|xor|shl|shr|ushr)$", op)
        if m:
            b, a = self.pop(), self.pop()
            st.append(f"({a} {BINOPS[m.group(2)]} {b})")
            return
        if re.match(r"[ilfd]neg$", op):
            st.append(f"-{self.pop()}")
            return
        m = re.match(r"([ilfd])2([ilfdbcs])$", op)
        if m:
            st.append(f"({ {'b': 'byte', 'c': 'char', 's': 'short', 'i': 'int', 'l': 'long', 'f': 'float', 'd': 'double'}[m.group(2)] }){self.pop()}")
            return
        if op in ("lcmp", "fcmpl", "fcmpg", "dcmpl", "dcmpg"):
            b, a = self.pop(), self.pop()
            st.append(f"cmp({a}, {b})")
            return
        if op in CMP1:
            v = self.pop()
            self.emit(pc, f"if ({v} {CMP1[op]} 0) goto {operand}")
            return
        if op in CMP2:
            b, a = self.pop(), self.pop()
            self.emit(pc, f"if ({a} {CMP2[op]} {b}) goto {operand}")
            return
        if op in ("ifnull", "ifnonnull"):
            v = self.pop()
            self.emit(pc, f"if ({v} {'==' if op == 'ifnull' else '!='} null) goto {operand}")
            return
        if op in ("goto", "goto_w"):
            if self.stack:
                # ternary: value carried to the join label
                self.emit(pc, f"$t{operand} = {self.stack.pop()}")
                self.pending.add(operand)
            self.flush(pc)
            self.emit(pc, f"goto {operand}")
            return
        if op in ("getstatic",):
            st.append(field_name(comment.group(2)))
            return
        if op == "putstatic":
            self.emit(pc, f"{field_name(comment.group(2))} = {self.pop()}")
            return
        if op == "getfield":
            obj = self.pop()
            st.append(f"{obj}.{field_name(comment.group(2)).split('.')[-1]}")
            return
        if op == "putfield":
            val, obj = self.pop(), self.pop()
            self.emit(pc, f"{obj}.{field_name(comment.group(2)).split('.')[-1]} = {val}")
            return
        if op.startswith("invoke"):
            ref = comment.group(2)
            name = short_name(ref)
            desc = ref[ref.index(":") + 1:] if ":" in ref else "()V"
            n, has_ret = method_arity(desc)
            if op == "invokeinterface":
                pass
            args = [self.pop() for _ in range(n)][::-1]
            call_args = ", ".join(args)
            sig = re.sub(r"L(?:[\w/]+/)?([\w$]+);", r",", desc[1:desc.index(")")])
            name = name + (f"`{sig}" if sig else "")
            if op == "invokestatic":
                expr = f"{name}({call_args})"
            else:
                obj = self.pop()
                meth = name.split(".")[-1]
                if meth.startswith("<init>"):
                    expr = f"{obj}.<init>({call_args})"
                    if obj.startswith("new "):
                        # replace the dup'd "new X" on stack
                        if st and st[-1] == obj:
                            st[-1] = f"new {obj[4:]}({call_args})"
                            return
                    self.emit(pc, expr)
                    return
                expr = f"{obj}.{meth}({call_args})"
            if has_ret:
                st.append(expr)
            else:
                self.emit(pc, expr)
            return
        if op == "new":
            st.append(f"new {comment.group(2)}")
            return
        if op == "newarray":
            st.append(f"new {operand}[{self.pop()}]")
            return
        if op == "anewarray":
            st.append(f"new {comment.group(2)}[{self.pop()}]")
            return
        if op == "multianewarray":
            st.append(f"new multi[{operand}]")
            return
        if op == "arraylength":
            st.append(f"{self.pop()}.length")
            return
        if re.match(r"[ilfdabcs]aload$", op):
            i, a = self.pop(), self.pop()
            st.append(f"{a}[{i}]")
            return
        if re.match(r"[ilfdabcs]astore$", op):
            v, i, a = self.pop(), self.pop(), self.pop()
            self.emit(pc, f"{a}[{i}] = {v}")
            return
        if op == "dup":
            v = self.pop()
            st.extend([v, v])
            return
        if op == "dup2":
            b, a = self.pop(), self.pop()
            st.extend([a, b, a, b])
            return
        if op == "dup_x1":
            b, a = self.pop(), self.pop()
            st.extend([b, a, b])
            return
        if op == "dup_x2":
            c, b, a = self.pop(), self.pop(), self.pop()
            st.extend([c, a, b, c])
            return
        if op in ("pop", "pop2"):
            v = self.pop()
            if "(" in v:
                self.emit(pc, v)
            return
        if op == "swap":
            b, a = self.pop(), self.pop()
            st.extend([b, a])
            return
        if op == "checkcast":
            return
        if op == "instanceof":
            st.append(f"({self.pop()} instanceof {comment.group(2)})")
            return
        if op.endswith("return"):
            self.emit(pc, "return" + ("" if op == "return" else f" {self.pop()}"))
            return
        if op == "athrow":
            self.emit(pc, f"throw {self.pop()}")
            return
        if op in ("tableswitch", "lookupswitch"):
            self.emit(pc, f"switch ({self.pop()}) {{")
            self.in_switch = True
            return
        if op in ("monitorenter", "monitorexit"):
            self.pop()
            return
        if op == "nop":
            return
        self.emit(pc, f"?? {op} {operand}")

    def flush(self, pc):
        # Values left on stack across a jump (ternaries).
        if self.stack:
            self.emit(pc, f"[stack: {', '.join(self.stack)}]")
            self.stack.clear()


def translate(lines, filt=None):
    out = []
    i = 0
    while i < len(lines):
        line = lines[i]
        m = METHOD.match(line)
        if m and i + 1 < len(lines) and lines[i + 1].strip() == "Code:":
            header = line.strip()
            static = " static " in f" {line} "
            args = m.group(2).strip()
            arity = 0 if not args else len(args.split(","))
            i += 2
            body = []
            while i < len(lines) and (INSN.match(lines[i]) or lines[i].strip().startswith(("case", "default", "}", "Exception", "from", "Line"))
                                      or re.match(r"^\s+-?\d+: \d+$", lines[i]) or re.match(r"^\s+\d+\s+\d+\s+\d+", lines[i])):
                body.append(lines[i])
                i += 1
            if filt and filt not in header:
                continue
            tr = Translator(static, arity)
            targets = set()
            for b in body:
                mm = INSN.match(b)
                if mm and (mm.group(2).startswith("if") or mm.group(2).startswith("goto")):
                    targets.add(mm.group(3).split()[0])
                sw = re.match(r"^\s+(-?\d+|default): (\d+)$", b)
                if sw:
                    targets.add(sw.group(2))
            out.append(f"\n== {header}")
            for b in body:
                mm = INSN.match(b)
                if mm:
                    pc, op, rest = int(mm.group(1)), mm.group(2), mm.group(3)
                    if str(pc) in targets:
                        if tr.stack and str(pc) in tr.pending:
                            tr.out.append(f"        $t{pc} = {tr.stack.pop()}")
                        if tr.stack:
                            tr.out.append(f"        [stack: {', '.join(tr.stack)}]")
                            tr.stack.clear()
                        tr.out.append(f"  L{pc}:")
                        if str(pc) in tr.pending:
                            tr.stack.append(f"$t{pc}")
                    tr.step(pc, op, rest)
                else:
                    sw = re.match(r"^\s+(-?\d+|default): (\d+)$", b)
                    if sw:
                        tr.out.append(f"          case {sw.group(1)}: goto {sw.group(2)}")
                    elif b.strip() == "}":
                        tr.out.append("        }")
            out.extend(tr.out)
            continue
        i += 1
    return "\n".join(out)


def main():
    path = sys.argv[1]
    filt = sys.argv[2] if len(sys.argv) > 2 else None
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = [l for l in f.read().splitlines() if l.strip()]
    sys.stdout.reconfigure(encoding="utf-8")
    print(translate(lines, filt))


if __name__ == "__main__":
    main()
