"""Prints the C++ declarations the jrt runtime must provide for every library member a set of JARs
uses, grouped by class, with the call kind (static / virtual / special / interface / field).
Usage: py -I tools/j2cpp/libsig.py game.jar [...]"""
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from classfile import parse_desc  # noqa: E402
from gen import Program, decode, mname, fname, kind_of, CTYPE, field_ctype, cname  # noqa: E402

KINDS = {0xb2: 'static field', 0xb3: 'static field', 0xb4: 'field', 0xb5: 'field',
         0xb6: 'virtual', 0xb7: 'special', 0xb8: 'static', 0xb9: 'interface'}


def main():
    out = collections.defaultdict(set)
    classes = set()
    for jar in sys.argv[1:]:
        prog = Program(jar)
        for cf in prog.classes.values():
            for s in [cf.super] + cf.interfaces:
                if s and not prog.is_game(s):
                    classes.add(s)
            for m in cf.methods:
                if not m.code:
                    continue
                for pc, op, a, nxt in decode(m.code):
                    if op in KINDS:
                        _, c, n, d = cf.member_ref(a['idx'])
                        if c.startswith('['):
                            continue
                        owner = prog.method_owner(c, n, d) if op >= 0xb6 else prog.field_owner(c, n, d)
                        if prog.is_game(owner):
                            continue
                        classes.add(owner)
                        if op >= 0xb6:
                            args, ret = parse_desc(d)
                            rt = 'void' if ret == 'V' else CTYPE[kind_of(ret)]
                            ps = ', '.join(CTYPE[kind_of(t)] for t in args)
                            out[owner].add('%-10s %s %s(%s);  // %s%s' % (KINDS[op], rt, mname(n, d), ps, n, d))
                        else:
                            out[owner].add('%-10s %s %s;' % (KINDS[op], field_ctype(d), fname(n, d)))
                    elif op in (0xbb, 0xc0, 0xc1, 0xbd):
                        c = cf.class_name(a['idx'])
                        if not c.startswith('[') and not prog.is_game(c):
                            classes.add(c)
            for s, e, h, t in m.handlers:
                if t and not prog.is_game(t):
                    classes.add(t)
    for c in sorted(classes):
        print('%s  (%s)' % (c, cname(c)))
        for line in sorted(out.get(c, ())):
            print('    ' + line)


if __name__ == '__main__':
    main()
