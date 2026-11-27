"""Lists every library class, method and field referenced by a JAR's classes (the runtime's scope).
Usage: py -I tools/j2cpp/externals.py game.jar [...]"""
import collections
import os
import sys
import zipfile

sys.path.insert(0, os.path.dirname(__file__))
from classfile import ClassFile  # noqa: E402


def main():
    uses = collections.Counter()
    supers = collections.Counter()
    for jar in sys.argv[1:]:
        z = zipfile.ZipFile(jar)
        classes = {n[:-6]: ClassFile(z.read(n)) for n in z.namelist() if n.endswith('.class')}
        for cf in classes.values():
            for s in [cf.super] + cf.interfaces:
                if s and s not in classes:
                    supers[s] += 1
            for i, e in enumerate(cf.cp):
                if e and e[0] in ('field', 'method', 'imethod'):
                    kind, c, n, d = cf.member_ref(i)
                    if c.startswith('['):
                        c = 'array'
                    if c not in classes:
                        uses[(c, n, d, kind)] += 1
                elif e and e[0] == 'class':
                    c = cf.class_name(i)
                    if not c.startswith('[') and c not in classes:
                        uses[(c, '<class>', '', 'class')] += 1
    for s, n in sorted(supers.items()):
        print('extends', s, n)
    for (c, n, d, k), cnt in sorted(uses.items()):
        print(f'{k:7} {c}.{n} {d}  x{cnt}')


if __name__ == '__main__':
    main()
