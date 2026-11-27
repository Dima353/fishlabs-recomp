"""j2cpp: translates the classes of a J2ME JAR into C++ for the jrt runtime (cpp/engine/jrt).

Usage: py -I tools/j2cpp/gen.py game.jar out_dir [--namespace NAME]

Output: classes.hpp (every class), one <class>.cpp per class with its methods, classes.cmake (list).
The output is the game's own code translated: it stays local (git-ignored), like the JAR.

Model:
- every reference is a jobj (intrusive reference-counted pointer to j_java_lang_Object);
- class X → struct j_X; fields f_<name>__<type>; methods m_<name>__<args>_<ret>; <init> → m_init__...;
- the operand stack and locals become typed C++ variables (s<depth>_<kind>, l<slot>_<kind>), branches
  become goto; methods with exception tables run their body inside try with a dispatch switch;
- Java semantics: wrapping int arithmetic, shifts masked, division by zero and null / bounds checks
  throw the Java exceptions, float→int conversions saturate (jrt helpers).
"""
import argparse
import os
import re
import struct
import sys
import zipfile

sys.path.insert(0, os.path.dirname(__file__))
from classfile import ClassFile, parse_desc  # noqa: E402

KIND = {'I': 'I', 'Z': 'I', 'B': 'I', 'C': 'I', 'S': 'I', 'J': 'J', 'F': 'F', 'D': 'D'}
CTYPE = {'I': 'int32_t', 'J': 'int64_t', 'F': 'float', 'D': 'double', 'A': 'jobj'}
ARRAY_ELEM = {'Z': 'int8_t', 'B': 'int8_t', 'C': 'uint16_t', 'S': 'int16_t', 'I': 'int32_t',
              'J': 'int64_t', 'F': 'float', 'D': 'double'}
NEWARRAY_T = {4: 'Z', 5: 'C', 6: 'F', 7: 'D', 8: 'B', 9: 'S', 10: 'I', 11: 'J'}


def kind_of(t):
    return KIND.get(t, 'A') if t != 'V' else None


def cname(cls):
    return 'j_' + cls.replace('/', '_').replace('$', '_')


def tmangle(t):
    if t.startswith('['):
        return 'A' + tmangle(t[1:])
    if t.startswith('L'):
        c = t[1:-1]
        # Library types by their simple name (LString); a game class in a package keeps it
        # (GoF2's Main/m next to m): LMain_m.
        if not c.startswith(LIB_PACKAGES):
            return 'L' + c.replace('/', '_').replace('$', '_')
        return 'L' + c.split('/')[-1].replace('$', '_')
    return t


LIB_PACKAGES = ('java/', 'javax/', 'com/')


def mname(name, desc):
    args, ret = parse_desc(desc)
    n = 'init' if name == '<init>' else name
    return 'm_%s__%s_%s' % (n, ''.join(tmangle(a) for a in args), tmangle(ret))


def fname(name, desc):
    return 'f_%s__%s' % (name, tmangle(desc))


def array_ctype(t):
    """C++ array type for a Java array type '[X'."""
    e = t[1:]
    if e in ARRAY_ELEM:
        return 'jrt::Array<%s>' % ARRAY_ELEM[e]
    return 'jrt::Array<jobj>'


def class_ctype(c):
    return array_ctype(c) if c.startswith('[') else cname(c)


def units_literal(units):
    return '{' + ','.join('0x%x' % u for u in units) + '}' if units else '{0}'


# ------------------------------------------------------------------------------------------ bytecode

OPLEN = {}
for op in range(256):
    OPLEN[op] = 1
for op in (0x10, 0x12, 0x15, 0x16, 0x17, 0x18, 0x19, 0x36, 0x37, 0x38, 0x39, 0x3a, 0xa9, 0xbc):
    OPLEN[op] = 2
for op in (0x11, 0x13, 0x14, 0x84, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xbb, 0xbd, 0xc0, 0xc1,
           0xc6, 0xc7, 0xa7, 0xa8) + tuple(range(0x99, 0xa7)):
    OPLEN[op] = 3
OPLEN[0xc5] = 4
OPLEN[0xb9] = 5
OPLEN[0xc8] = 5
OPLEN[0xc9] = 5


def s16(b, i):
    return struct.unpack_from('>h', b, i)[0]


def s32(b, i):
    return struct.unpack_from('>i', b, i)[0]


def decode(code):
    """→ list of (pc, op, operands dict, next pc)."""
    out = []
    pc = 0
    n = len(code)
    while pc < n:
        op = code[pc]
        a = {}
        if op == 0xc4:  # wide
            op2 = code[pc + 1]
            a['wide'] = True
            a['idx'] = struct.unpack_from('>H', code, pc + 2)[0]
            if op2 == 0x84:
                a['inc'] = s16(code, pc + 4)
                ln = 6
            else:
                ln = 4
            out.append((pc, op2, a, pc + ln))
            pc += ln
            continue
        if op == 0xaa:  # tableswitch
            p = (pc + 4) & ~3
            default = s32(code, p)
            lo = s32(code, p + 4)
            hi = s32(code, p + 8)
            targets = [pc + s32(code, p + 12 + 4 * i) for i in range(hi - lo + 1)]
            a['default'] = pc + default
            a['cases'] = [(lo + i, t) for i, t in enumerate(targets)]
            nxt = p + 12 + 4 * (hi - lo + 1)
        elif op == 0xab:  # lookupswitch
            p = (pc + 4) & ~3
            default = s32(code, p)
            npairs = s32(code, p + 4)
            a['default'] = pc + default
            a['cases'] = [(s32(code, p + 8 + 8 * i), pc + s32(code, p + 12 + 8 * i)) for i in range(npairs)]
            nxt = p + 8 + 8 * npairs
        else:
            ln = OPLEN[op]
            if op in (0x10,):
                a['v'] = struct.unpack_from('>b', code, pc + 1)[0]
            elif op == 0x11:
                a['v'] = s16(code, pc + 1)
            elif op == 0x12:
                a['idx'] = code[pc + 1]
            elif op in (0x13, 0x14, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xbb, 0xbd, 0xc0, 0xc1, 0xc5):
                a['idx'] = struct.unpack_from('>H', code, pc + 1)[0]
                if op == 0xc5:
                    a['dims'] = code[pc + 3]
            elif op in (0x15, 0x16, 0x17, 0x18, 0x19, 0x36, 0x37, 0x38, 0x39, 0x3a, 0xa9):
                a['idx'] = code[pc + 1]
            elif op == 0x84:
                a['idx'] = code[pc + 1]
                a['inc'] = struct.unpack_from('>b', code, pc + 2)[0]
            elif op == 0xbc:
                a['atype'] = code[pc + 1]
            elif 0x99 <= op <= 0xa8 or op in (0xc6, 0xc7):
                a['target'] = pc + s16(code, pc + 1)
            elif op in (0xc8, 0xc9):
                a['target'] = pc + s32(code, pc + 1)
            nxt = pc + ln
        out.append((pc, op, a, nxt))
        pc = nxt
    return out


# ------------------------------------------------------------------------------------------ program

class Program:
    def __init__(self, jar):
        z = zipfile.ZipFile(jar)
        self.classes = {}
        self.entries = {}  # JAR entry name -> ClassFile
        for n in z.namelist():
            if n.endswith('.class'):
                cf = ClassFile(z.read(n))
                self.classes[cf.name] = cf
                self.entries[n] = cf
        mf = z.read('META-INF/MANIFEST.MF').decode('latin-1') if 'META-INF/MANIFEST.MF' in z.namelist() else ''
        v = re.search(r'^MIDlet-Version:\s*(\S+)', mf, re.M)
        self.version = v.group(1) if v else '?'

    def signature(self):
        """The build of the game's logic, as deep::class_signature (cpp/engine/core/classfile.cpp)
        computes it from a JAR: FNV-1a 64 over the sorted .class entry names, each followed by its
        sorted 'F|M name descriptor' lines, every string '\0'-terminated. Bytecode and literals are
        left out, so translations of one build (DEEP EN / RU) share it."""
        h = 0xcbf29ce484222325
        def mix(b):
            nonlocal h
            for c in b + b'\0':
                h = ((h ^ c) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
        for n in sorted(self.entries, key=lambda x: x.encode('utf-8')):
            cf = self.entries[n]
            mix(n.encode('utf-8'))
            lines = [('F' + f.name + ' ' + f.desc).encode('utf-8') for f in cf.fields]
            lines += [('M' + m.name + ' ' + m.desc).encode('utf-8') for m in cf.methods]
            for l in sorted(lines):
                mix(l)
        return h

    def is_game(self, c):
        return c in self.classes

    def supers(self, c):
        """Game superclass chain of c (game classes only), nearest first."""
        out = []
        while c in self.classes:
            c = self.classes[c].super
            if c:
                out.append(c)
        return out

    def field_owner(self, c, name, desc):
        """Declaring class of a field (game classes); library owner unchanged."""
        while c in self.classes:
            cf = self.classes[c]
            for f in cf.fields:
                if f.name == name and f.desc == desc:
                    return c
            for i in cf.interfaces:
                o = self.field_owner(i, name, desc)
                if o in self.classes and any(f.name == name for f in self.classes[o].fields):
                    return o
            c = cf.super
        return c

    def method_owner(self, c, name, desc):
        while c in self.classes:
            cf = self.classes[c]
            for m in cf.methods:
                if m.name == name and m.desc == desc:
                    return c
            c = cf.super
        return c

    def order(self):
        """Classes with every game superclass and interface before them."""
        done, out = set(), []

        def visit(c):
            if c in done or c not in self.classes:
                return
            done.add(c)
            cf = self.classes[c]
            for s in [cf.super] + cf.interfaces:
                visit(s)
            out.append(c)
        for c in sorted(self.classes):
            visit(c)
        return out


# ------------------------------------------------------------------------------------------ methods

class MethodGen:
    def __init__(self, prog, cf, m):
        self.prog = prog
        self.cf = cf
        self.m = m
        self.ins = decode(m.code)
        self.by_pc = {i[0]: k for k, i in enumerate(self.ins)}
        self.locals_used = set()
        self.stack_used = set()
        self.lines = []
        self.literals = []

    # -- stack typing: abstract interpretation over kinds I J F D A
    def stack_effect(self, pc, op, a, st):
        cf = self.cf
        st = list(st)

        def pop(n=1):
            for _ in range(n):
                st.pop()

        def push(*k):
            st.extend(k)
        if op == 0x00:
            pass
        elif op == 0x01:
            push('A')
        elif 0x02 <= op <= 0x08 or op in (0x10, 0x11):
            push('I')
        elif op in (0x09, 0x0a):
            push('J')
        elif 0x0b <= op <= 0x0d:
            push('F')
        elif op in (0x0e, 0x0f):
            push('D')
        elif op in (0x12, 0x13, 0x14):
            t = cf.cp[a['idx']][0]
            push({'int': 'I', 'float': 'F', 'long': 'J', 'double': 'D', 'string': 'A', 'class': 'A'}[t])
        elif 0x15 <= op <= 0x2d:
            if op <= 0x19:
                push('IJFDA'[op - 0x15])
            else:
                push('IJFDA'[(op - 0x1a) // 4])
        elif 0x2e <= op <= 0x35:
            pop(2)
            push({0x2e: 'I', 0x2f: 'J', 0x30: 'F', 0x31: 'D', 0x32: 'A', 0x33: 'I', 0x34: 'I', 0x35: 'I'}[op])
        elif 0x36 <= op <= 0x4e:
            pop()
        elif 0x4f <= op <= 0x56:
            pop(3)
        elif op == 0x57:
            pop()
        elif op == 0x58:
            if st[-1] in 'JD':
                pop()
            else:
                pop(2)
        elif op == 0x59:
            push(st[-1])
        elif op == 0x5a:
            v1, v2 = st[-1], st[-2]
            st[-2:] = [v1, v2, v1]
        elif op == 0x5b:
            v1 = st[-1]
            if st[-2] in 'JD':
                st[-2:] = [v1, st[-2], v1]
            else:
                st[-3:] = [v1, st[-3], st[-2], v1]
        elif op == 0x5c:
            if st[-1] in 'JD':
                push(st[-1])
            else:
                st.extend(st[-2:])
        elif op == 0x5d:
            if st[-1] in 'JD':
                v1, v2 = st[-1], st[-2]
                st[-2:] = [v1, v2, v1]
            else:
                v1, v2, v3 = st[-1], st[-2], st[-3]
                st[-3:] = [v2, v1, v3, v2, v1]
        elif op == 0x5e:
            raise NotImplementedError('dup2_x2')
        elif op == 0x5f:
            st[-1], st[-2] = st[-2], st[-1]
        elif 0x60 <= op <= 0x73:
            k = 'IJFD'[(op - 0x60) % 4]
            pop(2)
            push(k)
        elif 0x74 <= op <= 0x77:
            pass
        elif 0x78 <= op <= 0x7d:
            k = 'IJ'[(op - 0x78) % 2]
            pop(2)
            push(k)
        elif 0x7e <= op <= 0x83:
            k = 'IJ'[(op - 0x7e) % 2]
            pop(2)
            push(k)
        elif op == 0x84:
            pass
        elif 0x85 <= op <= 0x93:
            to = {0x85: 'J', 0x86: 'F', 0x87: 'D', 0x88: 'I', 0x89: 'F', 0x8a: 'D', 0x8b: 'I', 0x8c: 'J',
                  0x8d: 'D', 0x8e: 'I', 0x8f: 'J', 0x90: 'F', 0x91: 'I', 0x92: 'I', 0x93: 'I'}[op]
            pop()
            push(to)
        elif 0x94 <= op <= 0x98:
            pop(2)
            push('I')
        elif 0x99 <= op <= 0x9e:
            pop()
        elif 0x9f <= op <= 0xa6:
            pop(2)
        elif op == 0xa7:
            pass
        elif op in (0xaa, 0xab):
            pop()
        elif 0xac <= op <= 0xb0:
            pop()
        elif op == 0xb1:
            pass
        elif op in (0xb2, 0xb3, 0xb4, 0xb5):
            _, c, n, d = cf.member_ref(a['idx'])
            k = kind_of(d)
            if op == 0xb2:
                push(k)
            elif op == 0xb3:
                pop()
            elif op == 0xb4:
                pop()
                push(k)
            else:
                pop(2)
        elif op in (0xb6, 0xb7, 0xb8, 0xb9):
            _, c, n, d = cf.member_ref(a['idx'])
            args, ret = parse_desc(d)
            pop(len(args) + (0 if op == 0xb8 else 1))
            if ret != 'V':
                push(kind_of(ret))
        elif op == 0xbb:
            push('A')
        elif op in (0xbc, 0xbd):
            pop()
            push('A')
        elif op == 0xbe:
            pop()
            push('I')
        elif op == 0xbf:
            pop()
        elif op == 0xc0:
            pass
        elif op == 0xc1:
            pop()
            push('I')
        elif op in (0xc2, 0xc3):
            pop()
        elif op == 0xc5:
            pop(a['dims'])
            push('A')
        elif op in (0xc6, 0xc7):
            pop()
        elif op == 0xc8:
            pass
        else:
            raise NotImplementedError('opcode 0x%02x in %s.%s' % (op, cf.name, self.m.name))
        return st

    def typing(self):
        entry = {0: []}
        for s, e, h, t in self.m.handlers:
            entry[h] = ['A']
        work = sorted(entry)
        self.stack_at = dict(entry)
        while work:
            pc = work.pop()
            k = self.by_pc[pc]
            st = self.stack_at[pc]
            while True:
                ipc, op, a, nxt = self.ins[k]
                out = self.stack_effect(ipc, op, a, st)
                succ = []
                if 'target' in a:
                    succ.append(a['target'])
                if 'cases' in a:
                    succ.extend(t for _, t in a['cases'])
                    succ.append(a['default'])
                ends = op in (0xa7, 0xc8, 0xaa, 0xab, 0xbf) or 0xac <= op <= 0xb1
                if op in (0xa8, 0xc9, 0xa9):
                    raise NotImplementedError('jsr/ret in %s.%s' % (self.cf.name, self.m.name))
                if not ends:
                    succ.append(nxt)
                for t in succ:
                    if t not in self.stack_at:
                        self.stack_at[t] = out
                        work.append(t)
                if ends or nxt not in self.by_pc:
                    break
                if nxt in self.stack_at and nxt != pc:
                    break
                k += 1
                st = out
                self.stack_at.setdefault(nxt, out)

    # -- code generation helpers
    def s(self, depth, kind):
        self.stack_used.add((depth, kind))
        return 's%d_%s' % (depth, kind)

    def l(self, slot, kind):
        self.locals_used.add((slot, kind))
        return 'l%d_%s' % (slot, kind)

    def lit(self, idx):
        units = self.cf.utf_units(idx)
        self.literals.append(units)
        return 'jrt::literal(L%d_%d, %d)' % (id(self) % 100000, len(self.literals) - 1, len(units))

    def emit(self, text):
        self.lines.append(text)

    def generate(self):
        self.typing()
        m = self.m
        cf = self.cf
        targets = set()
        for pc, op, a, nxt in self.ins:
            if 'target' in a:
                targets.add(a['target'])
            if 'cases' in a:
                targets.update(t for _, t in a['cases'])
                targets.add(a['default'])
        handlers = m.handlers
        for s, e, h, t in handlers:
            targets.add(h)
        protected = [(s, e) for s, e, h, t in handlers]

        args, ret = parse_desc(m.desc)
        body = []
        self.lines = body
        for pc, op, a, nxt in self.ins:
            if pc not in self.stack_at:
                continue  # unreachable
            if pc in targets:
                self.emit('L%d:;' % pc)
            # Every reachable instruction of a method with handlers records its pc, the handlers'
            # own code too: a throw from a catch / finally body must not look like one from the
            # try range that was last entered (it would re-enter its own handler forever).
            if protected:
                self.emit('jpc = %d;' % pc)
            self.instruction(pc, op, a, nxt, self.stack_at[pc], ret)

        # Parameters into locals.
        pro = []
        slot = 0
        if not m.is_static:
            pro.append('%s = jobj(this);' % self.l(0, 'A'))
            slot = 1
        params = []
        for i, t in enumerate(args):
            k = kind_of(t)
            params.append('%s p%d' % (CTYPE[k], i))
            pro.append('%s = p%d;' % (self.l(slot, k), i))
            slot += 2 if k in 'JD' else 1
        if handlers:
            self.stack_used.add((0, 'A'))  # the caught exception
        decls = []
        for (sl, k) in sorted(self.locals_used):
            decls.append('%s l%d_%s%s;' % (CTYPE[k], sl, k, '' if k == 'A' else ' = 0'))
        for (d, k) in sorted(self.stack_used):
            decls.append('%s s%d_%s%s;' % (CTYPE[k], d, k, '' if k == 'A' else ' = 0'))
        out = []
        lit_tag = id(self) % 100000
        for i, units in enumerate(self.literals):
            out.append('    static const uint16_t L%d_%d[] = %s;' % (lit_tag, i, units_literal(units)))
        out += ['    ' + d for d in decls] + ['    ' + p for p in pro]
        if m.flags & 0x0020:  # ACC_SYNCHRONIZED: the object's (static: the class's) monitor, held to any exit
            if m.is_static:
                out.append('    static const jobj jmon_class = jrt::class_object("%s");' % cf.name)
                out.append('    jrt::MonitorGuard jmon(jmon_class);')
            else:
                out.append('    jrt::MonitorGuard jmon(jobj(this));')
        if handlers:
            # volatile: the catch reads jpc after a throw; MSVC /O1 was seen to hand it a stale value
            out.append('    volatile int jpc = 0; int jentry = -1;')
            out.append('    for (;;) {')
            out.append('    try {')
            out.append('    switch (jentry) {')
            for h in sorted(set(h for _, _, h, _ in handlers)):
                out.append('    case %d: goto L%d;' % (h, h))
            out.append('    default: break;')
            out.append('    }')
            out += ['    ' + x for x in body]
            out.append('    } catch (jrt::Throw& jt) {')
            for s, e, h, t in handlers:
                cond = 'true' if t is None else 'jrt::instance_of<%s>(jt.obj)' % class_ctype(t)
                out.append('        if (jpc >= %d && jpc < %d && %s) { s0_A = jt.obj; jentry = %d; continue; }' % (s, e, cond, h))
                self.stack_used.add((0, 'A'))
            out.append('        throw;')
            out.append('    }')
            out.append('    }')
            if (0, 'A') not in [(d, k) for d, k in sorted(self.stack_used)] or 's0_A' not in '\n'.join(decls):
                out.insert(len(self.literals), '    jobj s0_A;')
        else:
            out += ['    ' + x for x in body]
        if ret != 'V':
            out.append('    return %s;' % ({'A': 'jobj()'}.get(kind_of(ret), '0')))
        return params, out

    # -- one instruction
    def instruction(self, pc, op, a, nxt, st, ret):
        cf = self.cf
        e = self.emit
        d = len(st)

        def top(i=0):
            return self.s(d - 1 - i, st[d - 1 - i])

        def push_var(k):
            return self.s(d, k)

        def jump(cond, target):
            e('if (%s) goto L%d;' % (cond, target))

        if op == 0x00:
            return
        if op == 0x01:
            e('%s = jobj();' % push_var('A'))
        elif 0x02 <= op <= 0x08:
            e('%s = %d;' % (push_var('I'), op - 0x03))
        elif op in (0x09, 0x0a):
            e('%s = %d;' % (push_var('J'), op - 0x09))
        elif 0x0b <= op <= 0x0d:
            e('%s = %d.0f;' % (push_var('F'), op - 0x0b))
        elif op in (0x0e, 0x0f):
            e('%s = %d.0;' % (push_var('D'), op - 0x0e))
        elif op in (0x10, 0x11):
            e('%s = %d;' % (push_var('I'), a['v']))
        elif op in (0x12, 0x13, 0x14):
            c = cf.cp[a['idx']]
            if c[0] == 'int':
                v = c[1]
                e('%s = %s;' % (push_var('I'), '(-2147483647 - 1)' if v == -2147483648 else str(v)))
            elif c[0] == 'float':
                e('%s = jrt::fbits(0x%08xu);' % (push_var('F'), struct.unpack('>I', c[1])[0]))
            elif c[0] == 'long':
                v = c[1]
                e('%s = %s;' % (push_var('J'), 'INT64_MIN' if v == -(1 << 63) else '%dLL' % v))
            elif c[0] == 'double':
                e('%s = jrt::dbits(0x%016xull);' % (push_var('D'), struct.unpack('>Q', c[1])[0]))
            elif c[0] == 'string':
                e('%s = %s;' % (push_var('A'), self.lit(c[1])))
            elif c[0] == 'class':
                e('%s = jrt::class_object("%s");' % (push_var('A'), cf.class_name(a['idx'])))
        elif 0x15 <= op <= 0x19:
            k = 'IJFDA'[op - 0x15]
            e('%s = %s;' % (push_var(k), self.l(a['idx'], k)))
        elif 0x1a <= op <= 0x2d:
            k = 'IJFDA'[(op - 0x1a) // 4]
            e('%s = %s;' % (push_var(k), self.l((op - 0x1a) % 4, k)))
        elif 0x2e <= op <= 0x35:
            elem = {0x2e: 'int32_t', 0x2f: 'int64_t', 0x30: 'float', 0x31: 'double', 0x32: 'jobj',
                    0x33: 'int8_t', 0x34: 'uint16_t', 0x35: 'int16_t'}[op]
            k = {0x2f: 'J', 0x30: 'F', 0x31: 'D', 0x32: 'A'}.get(op, 'I')
            arr, idx = top(1), top(0)
            e('%s = jrt::array<%s>(%s)->at(%s);' % (self.s(d - 2, k), elem, arr, idx))
        elif 0x36 <= op <= 0x3a:
            k = 'IJFDA'[op - 0x36]
            e('%s = %s;' % (self.l(a['idx'], k), top()))
        elif 0x3b <= op <= 0x4e:
            k = 'IJFDA'[(op - 0x3b) // 4]
            e('%s = %s;' % (self.l((op - 0x3b) % 4, k), top()))
        elif 0x4f <= op <= 0x56:
            elem = {0x4f: 'int32_t', 0x50: 'int64_t', 0x51: 'float', 0x52: 'double', 0x53: 'jobj',
                    0x54: 'int8_t', 0x55: 'uint16_t', 0x56: 'int16_t'}[op]
            arr, idx, val = top(2), top(1), top(0)
            if op == 0x53:
                e('jrt::array<jobj>(%s)->at(%s) = %s;' % (arr, idx, val))
            else:
                e('jrt::array<%s>(%s)->at(%s) = (%s)%s;' % (elem, arr, idx, elem, val))
        elif op in (0x57, 0x58):
            return
        elif op == 0x59:
            e('%s = %s;' % (push_var(st[-1]), top()))
        elif op == 0x5a:  # dup_x1: v2 v1 → v1 v2 v1
            v1, v2 = st[-1], st[-2]
            e('%s = %s;' % (self.s(d, v1), top(0)))
            e('%s = %s;' % (self.s(d - 1, v2), top(1)))
            e('%s = %s;' % (self.s(d - 2, v1), self.s(d, v1)))
        elif op == 0x5b:  # dup_x2
            if st[-2] in 'JD':
                v1, v2 = st[-1], st[-2]
                e('%s = %s;' % (self.s(d, v1), top(0)))
                e('%s = %s;' % (self.s(d - 1, v2), top(1)))
                e('%s = %s;' % (self.s(d - 2, v1), self.s(d, v1)))
            else:
                v1, v2, v3 = st[-1], st[-2], st[-3]
                e('%s = %s;' % (self.s(d, v1), top(0)))
                e('%s = %s;' % (self.s(d - 1, v2), top(1)))
                e('%s = %s;' % (self.s(d - 2, v3), top(2)))
                e('%s = %s;' % (self.s(d - 3, v1), self.s(d, v1)))
        elif op == 0x5c:  # dup2
            if st[-1] in 'JD':
                e('%s = %s;' % (push_var(st[-1]), top()))
            else:
                e('%s = %s;' % (self.s(d, st[-2]), top(1)))
                e('%s = %s;' % (self.s(d + 1, st[-1]), top(0)))
        elif op == 0x5d:  # dup2_x1
            if st[-1] in 'JD':
                v1, v2 = st[-1], st[-2]
                e('%s = %s;' % (self.s(d, v1), top(0)))
                e('%s = %s;' % (self.s(d - 1, v2), top(1)))
                e('%s = %s;' % (self.s(d - 2, v1), self.s(d, v1)))
            else:
                v1, v2, v3 = st[-1], st[-2], st[-3]
                e('%s = %s;' % (self.s(d + 1, v1), top(0)))
                e('%s = %s;' % (self.s(d, v2), top(1)))
                e('%s = %s;' % (self.s(d - 1, v3), top(2)))
                e('%s = %s;' % (self.s(d - 3, v2), self.s(d, v2)))
                e('%s = %s;' % (self.s(d - 2, v1), self.s(d + 1, v1)))
        elif op == 0x5f:
            v1, v2 = st[-1], st[-2]
            tmp = self.s(d, v1)
            e('%s = %s;' % (tmp, top(0)))
            e('%s = %s;' % (self.s(d - 1, v2), top(1)))
            e('%s = %s;' % (self.s(d - 2, v1), tmp))
        elif 0x60 <= op <= 0x83:
            self.arith(op, st, d)
        elif op == 0x84:
            v = self.l(a['idx'], 'I')
            e('%s = jrt::iadd(%s, %d);' % (v, v, a['inc']))
        elif 0x85 <= op <= 0x93:
            src = top()
            conv = {0x85: '(int64_t)%s', 0x86: '(float)%s', 0x87: '(double)%s', 0x88: '(int32_t)%s',
                    0x89: '(float)%s', 0x8a: '(double)%s', 0x8b: 'jrt::f2i(%s)', 0x8c: 'jrt::f2l(%s)',
                    0x8d: '(double)%s', 0x8e: 'jrt::d2i(%s)', 0x8f: 'jrt::d2l(%s)', 0x90: '(float)%s',
                    0x91: '(int32_t)(int8_t)%s', 0x92: '(int32_t)(uint16_t)%s', 0x93: '(int32_t)(int16_t)%s'}[op]
            to = {0x85: 'J', 0x86: 'F', 0x87: 'D', 0x88: 'I', 0x89: 'F', 0x8a: 'D', 0x8b: 'I', 0x8c: 'J',
                  0x8d: 'D', 0x8e: 'I', 0x8f: 'J', 0x90: 'F', 0x91: 'I', 0x92: 'I', 0x93: 'I'}[op]
            e('%s = %s;' % (self.s(d - 1, to), conv % src))
        elif 0x94 <= op <= 0x98:
            fn = {0x94: 'lcmp', 0x95: 'fcmpl', 0x96: 'fcmpg', 0x97: 'dcmpl', 0x98: 'dcmpg'}[op]
            e('%s = jrt::%s(%s, %s);' % (self.s(d - 2, 'I'), fn, top(1), top(0)))
        elif 0x99 <= op <= 0x9e:
            cmp = ['==', '!=', '<', '>=', '>', '<='][op - 0x99]
            jump('%s %s 0' % (top(), cmp), a['target'])
        elif 0x9f <= op <= 0xa4:
            cmp = ['==', '!=', '<', '>=', '>', '<='][op - 0x9f]
            jump('%s %s %s' % (top(1), cmp, top(0)), a['target'])
        elif op in (0xa5, 0xa6):
            jump('%s.get() %s %s.get()' % (top(1), '==' if op == 0xa5 else '!=', top(0)), a['target'])
        elif op in (0xa7, 0xc8):
            e('goto L%d;' % a['target'])
        elif op in (0xaa, 0xab):
            e('switch (%s) {' % top())
            for v, t in a['cases']:
                e('case %s: goto L%d;' % ('(-2147483647 - 1)' if v == -2147483648 else v, t))
            e('default: goto L%d;' % a['default'])
            e('}')
        elif 0xac <= op <= 0xb0:
            e('return %s;' % top())
        elif op == 0xb1:
            e('return;')
        elif op in (0xb2, 0xb3, 0xb4, 0xb5):
            self.field(op, a, st, d)
        elif op in (0xb6, 0xb7, 0xb8, 0xb9):
            self.invoke(op, a, st, d)
        elif op == 0xbb:
            c = cf.class_name(a['idx'])
            self.clinit(c)
            e('%s = jrt::make<%s>();' % (push_var('A'), cname(c)))
        elif op == 0xbc:
            t = NEWARRAY_T[a['atype']]
            e('%s = jrt::Array<%s>::make(%s);' % (self.s(d - 1, 'A'), ARRAY_ELEM[t], top()))
        elif op == 0xbd:
            e('%s = jrt::Array<jobj>::make(%s);' % (self.s(d - 1, 'A'), top()))
        elif op == 0xbe:
            e('%s = jrt::chk(%s)->array_length();' % (self.s(d - 1, 'I'), top()))
        elif op == 0xbf:
            e('jrt::athrow(%s);' % top())
        elif op == 0xc0:
            c = cf.class_name(a['idx'])
            e('jrt::checkcast<%s>(%s);' % (class_ctype(c), top()))
        elif op == 0xc1:
            c = cf.class_name(a['idx'])
            e('%s = jrt::instance_of<%s>(%s) ? 1 : 0;' % (self.s(d - 1, 'I'), class_ctype(c), top()))
        elif op == 0xc2:  # monitorenter: javac also emits the matching monitorexit on every exit path
            e('jrt::monitor_enter(%s);' % top())
        elif op == 0xc3:
            e('jrt::monitor_exit(%s);' % top())
        elif op == 0xc5:
            c = cf.class_name(a['idx'])
            n = a['dims']
            dims = ', '.join(self.s(d - n + i, 'I') for i in range(n))
            e('{ int32_t jd[] = {%s}; %s = jrt::multi_array("%s", jd, %d); }' % (dims, self.s(d - n, 'A'), c, n))
        elif op in (0xc6, 0xc7):
            jump('%s%s' % ('!' if op == 0xc6 else '', top()), a['target'])
        else:
            raise NotImplementedError('opcode 0x%02x' % op)

    def arith(self, op, st, d):
        e = self.emit
        if 0x74 <= op <= 0x77:
            k = 'IJFD'[op - 0x74]
            v = self.s(d - 1, k)
            if k == 'I':
                e('%s = jrt::ineg(%s);' % (v, v))
            elif k == 'J':
                e('%s = jrt::lneg(%s);' % (v, v))
            else:
                e('%s = -%s;' % (v, v))
            return
        k = st[-2] if op not in (0x78, 0x79, 0x7a, 0x7b, 0x7c, 0x7d) else st[-2]
        a_, b_ = self.s(d - 2, st[-2]), self.s(d - 1, st[-1])
        out = self.s(d - 2, st[-2])
        if 0x60 <= op <= 0x73:
            name = ['add', 'sub', 'mul', 'div', 'rem'][(op - 0x60) // 4]
            k = 'IJFD'[(op - 0x60) % 4]
            if k in 'IJ':
                e('%s = jrt::%s%s(%s, %s);' % (out, {'I': 'i', 'J': 'l'}[k], name, a_, b_))
            elif name == 'rem':
                e('%s = jrt::%srem(%s, %s);' % (out, {'F': 'f', 'D': 'd'}[k], a_, b_))
            else:
                e('%s = %s %s %s;' % (out, a_, {'add': '+', 'sub': '-', 'mul': '*', 'div': '/'}[name], b_))
        elif 0x78 <= op <= 0x7d:
            name = ['shl', 'shr', 'ushr'][(op - 0x78) // 2]
            k = 'IJ'[(op - 0x78) % 2]
            e('%s = jrt::%s%s(%s, %s);' % (out, {'I': 'i', 'J': 'l'}[k], name, a_, b_))
        else:
            name = ['and', 'or', 'xor'][(op - 0x7e) // 2]
            sym = {'and': '&', 'or': '|', 'xor': '^'}[name]
            e('%s = %s %s %s;' % (out, a_, sym, b_))

    def clinit(self, c):
        if self.prog.is_game(c) and c != self.cf.name:
            self.emit('%s::jclinit();' % cname(c))
        elif not self.prog.is_game(c):
            pass

    def field(self, op, a, st, d):
        cf = self.cf
        e = self.emit
        _, c, n, desc = cf.member_ref(a['idx'])
        owner = self.prog.field_owner(c, n, desc)
        f = fname(n, desc)
        k = kind_of(desc)
        cast = '' if k == 'A' else '(%s)' % ({'Z': 'int8_t', 'B': 'int8_t', 'C': 'uint16_t', 'S': 'int16_t'}.get(desc, CTYPE[k]))
        if op == 0xb2:
            self.clinit(owner)
            e('%s = %s::%s;' % (self.s(d, k), cname(owner), f))
        elif op == 0xb3:
            self.clinit(owner)
            e('%s::%s = %s%s;' % (cname(owner), f, cast, self.s(d - 1, st[-1])))
        elif op == 0xb4:
            obj = self.s(d - 1, 'A')
            e('%s = jrt::field<%s>(%s)->%s;' % (self.s(d - 1, k), cname(owner), obj, f))
        else:
            obj, val = self.s(d - 2, 'A'), self.s(d - 1, st[-1])
            e('jrt::field<%s>(%s)->%s = %s%s;' % (cname(owner), obj, f, cast, val))

    def invoke(self, op, a, st, d):
        cf = self.cf
        e = self.emit
        kind, c, n, desc = cf.member_ref(a['idx'])
        args, ret = parse_desc(desc)
        nargs = len(args)
        base = d - nargs
        argv = []
        for i, t in enumerate(args):
            argv.append(self.s(base + i, kind_of(t)))
        mn = mname(n, desc)
        rk = kind_of(ret)
        res = ''
        if op == 0xb8:
            if rk:
                res = '%s = ' % self.s(base, rk)
            owner = self.prog.method_owner(c, n, desc)
            self.clinit(owner)
            e('%s%s::%s(%s);' % (res, cname(owner), mn, ', '.join(argv)))
            return
        obj = self.s(base - 1, 'A')
        if rk:
            res = '%s = ' % self.s(base - 1, rk)
        if c.startswith('['):
            # Methods on arrays: only Object's (clone/getClass/equals).
            e('%sjrt::chk(%s)->%s(%s);' % (res, obj, mn, ', '.join(argv)))
            return
        if op == 0xb7:
            owner = self.prog.method_owner(c, n, desc)
            e('%sjrt::field<%s>(%s)->%s::%s(%s);' % (res, cname(owner), obj, cname(owner), mn, ', '.join(argv)))
        elif op == 0xb9:
            e('%sjrt::iface<%s>(%s)->%s(%s);' % (res, cname(c), obj, mn, ', '.join(argv)))
        else:
            e('%sjrt::field<%s>(%s)->%s(%s);' % (res, cname(c), obj, mn, ', '.join(argv)))


# ------------------------------------------------------------------------------------------ classes

def ret_ctype(ret):
    return 'void' if ret == 'V' else CTYPE[kind_of(ret)]


def field_ctype(desc):
    return {'Z': 'int8_t', 'B': 'int8_t', 'C': 'uint16_t', 'S': 'int16_t', 'I': 'int32_t',
            'J': 'int64_t', 'F': 'float', 'D': 'double'}.get(desc, 'jobj')


def const_init(f):
    cv = f.const_value
    if not cv:
        return None
    t, v = cv[0], cv[1]
    if t == 'int':
        return '(-2147483647 - 1)' if v == -2147483648 else str(v)
    if t == 'long':
        return 'INT64_MIN' if v == -(1 << 63) else '%dLL' % v
    if t == 'float':
        return 'jrt::fbits(0x%08xu)' % struct.unpack('>I', v)[0]
    if t == 'double':
        return 'jrt::dbits(0x%016xull)' % struct.unpack('>Q', v)[0]
    return None  # strings: set by <clinit> code in practice


def read_hooks(path):
    """Hand-written replacements (docs/J2CPP.md, "Hooks"). One per line: `cls.name(desc)` replaces a
    method (the translated body stays callable as `<method>_orig`), `cls.<clinit>` calls a function after
    the class initialiser. `#` starts a comment."""
    hooks = set()
    if path:
        with open(path, encoding='utf-8') as fh:
            for line in fh:
                line = line.split('#', 1)[0].strip()
                if line:
                    hooks.add(line)
    return hooks


def hook_key(c, m):
    return '%s.%s' % (c, m.name) if m.name == '<clinit>' else '%s.%s%s' % (c, m.name, m.desc)


def hook_fn(c, m):
    return 'jhook::%s__%s' % (cname(c), 'clinit' if m.name == '<clinit>' else mname(m.name, m.desc))


def generate(jar, out, ns, hooks=frozenset()):
    prog = Program(jar)
    used_hooks = set()
    os.makedirs(out, exist_ok=True)
    order = prog.order()
    h = ['// Generated by tools/j2cpp from the player\'s JAR. Do not edit, do not distribute.',
         '#pragma once', '#include "jrt/lib.hpp"', '']
    for c in order:
        h.append('struct %s;' % cname(c))
    h.append('')
    # Methods each game class must forward because an interface it implements is satisfied by a
    # superclass method (C++ does not bridge that).
    for c in order:
        cf = prog.classes[c]
        bases = []
        if cf.is_interface:
            bases = [('public ' + cname(i)) for i in cf.interfaces] or []
            h.append('struct %s%s {' % (cname(c), (' : ' + ', '.join(bases)) if bases else ' : jrt::Interface'))
        else:
            sup = cf.super or 'java/lang/Object'
            bases = ['public ' + cname(sup)] + ['public ' + cname(i) for i in cf.interfaces]
            h.append('struct %s : %s {' % (cname(c), ', '.join(bases)))
        # Java class-init states: 0 not yet, 1 in progress (a recursive request from the same
        # <clinit> returns at once, as in the JVM), 2 done, 3 failed (later use: NoClassDefFoundError).
        h.append('    static int8_t jstate;')
        h.append('    static void jclinit() { if (jstate != 2) jinit(); }')
        h.append('    static void jinit();')
        if not cf.is_interface:
            h.append('    const char* java_class_name() const override { return "%s"; }' % c)
        for f in cf.fields:
            if f.is_static:
                h.append('    static %s %s;' % (field_ctype(f.desc), fname(f.name, f.desc)))
            else:
                init = '' if field_ctype(f.desc) == 'jobj' else ' = 0'
                h.append('    %s %s%s;' % (field_ctype(f.desc), fname(f.name, f.desc), init))
        for m in cf.methods:
            if m.name == '<clinit>':
                continue
            args, ret = parse_desc(m.desc)
            params = ', '.join('%s' % CTYPE[kind_of(t)] for t in args)
            if cf.is_interface and m.code is None:
                h.append('    virtual %s %s(%s) = 0;' % (ret_ctype(ret), mname(m.name, m.desc), params))
            elif m.is_static:
                h.append('    static %s %s(%s);' % (ret_ctype(ret), mname(m.name, m.desc), params))
            elif m.name == '<init>' or (m.flags & 0x0002):
                h.append('    %s %s(%s);' % (ret_ctype(ret), mname(m.name, m.desc), params))
            else:
                h.append('    virtual %s %s(%s);' % (ret_ctype(ret), mname(m.name, m.desc), params))
            if hook_key(c, m) in hooks and m.code is not None:
                h.append('    %s%s %s_orig(%s);' % ('static ' if m.is_static else '', ret_ctype(ret),
                                                   mname(m.name, m.desc), params))
        # Interface methods implemented only by a superclass.
        if not cf.is_interface:
            own = {(m.name, m.desc) for m in cf.methods}
            for i in cf.interfaces:
                if i in prog.classes:
                    for im in prog.classes[i].methods:
                        if (im.name, im.desc) in own or im.name == '<clinit>':
                            continue
                        owner = prog.method_owner(cf.super, im.name, im.desc)
                        if owner in prog.classes:
                            args, ret = parse_desc(im.desc)
                            ps = ', '.join('%s a%d' % (CTYPE[kind_of(t)], k) for k, t in enumerate(args))
                            av = ', '.join('a%d' % k for k in range(len(args)))
                            r = '' if ret == 'V' else 'return '
                            h.append('    %s %s(%s) override { %s%s::%s(%s); }' % (
                                ret_ctype(ret), mname(im.name, im.desc), ps, r, cname(owner), mname(im.name, im.desc), av))
        h.append('};')
        h.append('')
    # Hook functions, written by hand per game (e.g. cpp/games/deep/deep_hooks.cpp).
    protos = []
    for c in order:
        cf = prog.classes[c]
        for m in cf.methods:
            if hook_key(c, m) not in hooks or m.code is None:
                continue
            used_hooks.add(hook_key(c, m))
            fn = hook_fn(c, m).split('::')[1]
            if m.name == '<clinit>':
                protos.append('void %s();' % fn)
                continue
            args, ret = parse_desc(m.desc)
            ps = ([] if m.is_static else ['%s* self' % cname(c)]) + [CTYPE[kind_of(t)] for t in args]
            protos.append('%s %s(%s);' % (ret_ctype(ret), fn, ', '.join(ps)))
    if protos:
        h.append('namespace jhook {')
        h.extend(protos)
        h.append('}')
    for k in sorted(hooks - used_hooks):
        print('j2cpp: hook %s: no such method in this JAR' % k)
    with open(os.path.join(out, 'classes.hpp'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('\n'.join(h) + '\n')

    files = []
    stats = {'methods': 0, 'instructions': 0}
    for c in order:
        cf = prog.classes[c]
        src = ['// Generated by tools/j2cpp from the player\'s JAR. Do not edit, do not distribute.',
               '#include "classes.hpp"', '']
        src.append('int8_t %s::jstate = 0;' % cname(c))
        for f in cf.fields:
            if f.is_static:
                init = const_init(f)
                src.append('%s %s::%s%s;' % (field_ctype(f.desc), cname(c), fname(f.name, f.desc),
                                              (' = ' + init) if init else ('' if field_ctype(f.desc) == 'jobj' else ' = 0')))
        src.append('')
        clinit = None
        for m in cf.methods:
            if m.name == '<clinit>':
                clinit = m
                continue
            if m.code is None:
                if not cf.is_interface:
                    args, ret = parse_desc(m.desc)
                    params = ', '.join('%s' % CTYPE[kind_of(t)] for t in args)
                    r = '' if ret == 'V' else ' return %s;' % ('jobj()' if kind_of(ret) == 'A' else '0')
                    src.append('%s %s::%s(%s) { jrt::abstract_call("%s.%s");%s }' % (
                        ret_ctype(ret), cname(c), mname(m.name, m.desc), params, c, m.name, r))
                continue
            g = MethodGen(prog, cf, m)
            try:
                params, body = g.generate()
            except Exception as ex:
                raise RuntimeError('%s.%s%s: %s' % (c, m.name, m.desc, ex))
            stats['methods'] += 1
            stats['instructions'] += len(g.ins)
            args, ret = parse_desc(m.desc)
            hooked = hook_key(c, m) in hooks
            src.append('// %s.%s%s' % (c, m.name, m.desc))
            src.append('%s %s::%s%s(%s) {' % (ret_ctype(ret), cname(c), mname(m.name, m.desc),
                                             '_orig' if hooked else '', ', '.join(params)))
            src.extend(body)
            src.append('}')
            src.append('')
            if hooked:
                av = ([] if m.is_static else ['this']) + ['p%d' % i for i in range(len(args))]
                src.append('%s %s::%s(%s) { %s%s(%s); }' % (
                    ret_ctype(ret), cname(c), mname(m.name, m.desc),
                    ', '.join('%s p%d' % (CTYPE[kind_of(t)], i) for i, t in enumerate(args)),
                    '' if ret == 'V' else 'return ', hook_fn(c, m), ', '.join(av)))
                src.append('')
        # Class initialisation: superclass first, then <clinit>.
        src.append('void %s::jinit() {' % cname(c))
        src.append('    if (jstate == 1) return;')
        src.append('    if (jstate == 3) jrt::throw_new("java/lang/NoClassDefFoundError", "%s");' % c)
        src.append('    jstate = 1;')
        src.append('    try {')
        if cf.super and prog.is_game(cf.super):
            src.append('        %s::jclinit();' % cname(cf.super))
        if clinit is not None:
            g = MethodGen(prog, cf, clinit)
            params, body = g.generate()
            stats['methods'] += 1
            stats['instructions'] += len(g.ins)
            src.append('        [&]() {')
            src.extend('        ' + x for x in body)
            src.append('        }();')
            if hook_key(c, clinit) in hooks:
                src.append('        %s();' % hook_fn(c, clinit))
        # The first failure propagates as thrown (CLDC has no ExceptionInInitializerError).
        src.append('    } catch (...) { jstate = 3; throw; }')
        src.append('    jstate = 2;')
        src.append('}')
        path = os.path.join(out, cname(c) + '.cpp')
        with open(path, 'w', encoding='utf-8', newline='\n') as fh:
            fh.write('\n'.join(src) + '\n')
        files.append(cname(c) + '.cpp')

    # Registry for Class.forName and the class-name table.
    reg = ['// Generated by tools/j2cpp. Do not edit.', '#include "classes.hpp"', '',
           'namespace jrt { void register_game_classes() {']
    for c in order:
        cf = prog.classes[c]
        reg.append('    jrt::register_class("%s", &%s::jclinit);' % (c, cname(c)))
        if not cf.is_interface and not cf.is_abstract and any(m.name == '<init>' and m.desc == '()V' for m in cf.methods):
            reg.append('    jrt::register_factory("%s", []() -> jobj { %s::jclinit(); jobj o = jrt::make<%s>(); '
                       'static_cast<%s*>(o.get())->m_init___V(); return o; });' % (c, cname(c), cname(c), cname(c)))
    reg.append('} }')
    # The build this executable's logic comes from (main.cpp refuses a JAR of another build).
    reg.append('namespace jrt {')
    reg.append('extern const unsigned long long game_class_signature = 0x%016xull;' % prog.signature())
    reg.append('extern const char game_build_version[] = "%s";' % prog.version.replace('\\', '').replace('"', ''))
    reg.append('}')
    with open(os.path.join(out, 'registry.cpp'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('\n'.join(reg) + '\n')
    files.append('registry.cpp')
    with open(os.path.join(out, 'classes.cmake'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('set(J2CPP_SOURCES\n' + '\n'.join('    ${CMAKE_CURRENT_LIST_DIR}/' + f for f in files) + ')\n')
    print('%d classes, %d methods, %d instructions -> %s' % (len(order), stats['methods'], stats['instructions'], out))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('jar')
    ap.add_argument('out')
    ap.add_argument('--namespace', default='game')
    ap.add_argument('--hooks', help='methods replaced by hand-written C++, one per line (read_hooks)')
    a = ap.parse_args()
    generate(a.jar, a.out, a.namespace, read_hooks(a.hooks))


if __name__ == '__main__':
    main()
