"""Java class file reader (CLDC 1.1 / class version 45-49): constant pool, fields, methods, code."""
import struct


class Reader:
    def __init__(self, data):
        self.d = data
        self.p = 0

    def u1(self):
        v = self.d[self.p]
        self.p += 1
        return v

    def u2(self):
        v = struct.unpack_from('>H', self.d, self.p)[0]
        self.p += 2
        return v

    def u4(self):
        v = struct.unpack_from('>I', self.d, self.p)[0]
        self.p += 4
        return v

    def bytes(self, n):
        v = self.d[self.p:self.p + n]
        self.p += n
        return v


def decode_mutf8(b):
    """Modified UTF-8 → str (surrogate pairs kept as two UTF-16 units encoded via surrogatepass)."""
    out = []
    i = 0
    while i < len(b):
        c = b[i]
        if c < 0x80:
            out.append(c)
            i += 1
        elif (c & 0xE0) == 0xC0:
            out.append(((c & 0x1F) << 6) | (b[i + 1] & 0x3F))
            i += 2
        else:
            out.append(((c & 0x0F) << 12) | ((b[i + 1] & 0x3F) << 6) | (b[i + 2] & 0x3F))
            i += 3
    return out  # list of UTF-16 code units


class Member:
    def __init__(self, cls, flags, name, desc):
        self.cls = cls
        self.flags = flags
        self.name = name
        self.desc = desc
        self.code = None        # bytes
        self.max_stack = 0
        self.max_locals = 0
        self.handlers = []      # (start, end, handler, catch class or None)
        self.const_value = None

    @property
    def is_static(self):
        return bool(self.flags & 0x0008)

    @property
    def is_abstract(self):
        return bool(self.flags & 0x0400)

    @property
    def is_native(self):
        return bool(self.flags & 0x0100)

    @property
    def is_synchronized(self):
        return bool(self.flags & 0x0020)


class ClassFile:
    def __init__(self, data):
        r = Reader(data)
        if r.u4() != 0xCAFEBABE:
            raise ValueError('not a class file')
        r.u2()
        r.u2()
        n = r.u2()
        cp = [None] * n
        i = 1
        while i < n:
            tag = r.u1()
            if tag == 1:
                cp[i] = ('utf8', decode_mutf8(r.bytes(r.u2())))
            elif tag == 3:
                cp[i] = ('int', struct.unpack('>i', r.bytes(4))[0])
            elif tag == 4:
                cp[i] = ('float', r.bytes(4))
            elif tag == 5:
                cp[i] = ('long', struct.unpack('>q', r.bytes(8))[0])
                i += 1
            elif tag == 6:
                cp[i] = ('double', r.bytes(8))
                i += 1
            elif tag == 7:
                cp[i] = ('class', r.u2())
            elif tag == 8:
                cp[i] = ('string', r.u2())
            elif tag in (9, 10, 11):
                cp[i] = ({9: 'field', 10: 'method', 11: 'imethod'}[tag], r.u2(), r.u2())
            elif tag == 12:
                cp[i] = ('nat', r.u2(), r.u2())
            else:
                raise ValueError('constant tag %d' % tag)
            i += 1
        self.cp = cp
        self.flags = r.u2()
        self.name = self.class_name(r.u2())
        sup = r.u2()
        self.super = self.class_name(sup) if sup else None
        self.interfaces = [self.class_name(r.u2()) for _ in range(r.u2())]
        self.fields = []
        for _ in range(r.u2()):
            m = Member(self, r.u2(), self.utf(r.u2()), self.utf(r.u2()))
            for _ in range(r.u2()):
                an = self.utf(r.u2())
                body = r.bytes(r.u4())
                if an == 'ConstantValue':
                    m.const_value = self.cp[struct.unpack('>H', body)[0]]
            self.fields.append(m)
        self.methods = []
        for _ in range(r.u2()):
            m = Member(self, r.u2(), self.utf(r.u2()), self.utf(r.u2()))
            for _ in range(r.u2()):
                an = self.utf(r.u2())
                body = r.bytes(r.u4())
                if an == 'Code':
                    cr = Reader(body)
                    m.max_stack = cr.u2()
                    m.max_locals = cr.u2()
                    m.code = cr.bytes(cr.u4())
                    for _ in range(cr.u2()):
                        s, e, h, t = cr.u2(), cr.u2(), cr.u2(), cr.u2()
                        m.handlers.append((s, e, h, self.class_name(t) if t else None))
            self.methods.append(m)

    def utf(self, i):
        return ''.join(chr(c) for c in self.cp[i][1])

    def utf_units(self, i):
        return self.cp[i][1]

    def class_name(self, i):
        return self.utf(self.cp[i][1])

    def member_ref(self, i):
        kind, ci, nat = self.cp[i]
        _, ni, di = self.cp[nat]
        return kind, self.class_name(ci), self.utf(ni), self.utf(di)

    @property
    def is_interface(self):
        return bool(self.flags & 0x0200)

    @property
    def is_abstract(self):
        return bool(self.flags & 0x0400)


def parse_desc(desc):
    """Method descriptor → ([arg types], return type); field descriptor → type. Types as strings."""
    def one(s, i):
        c = s[i]
        if c == 'L':
            j = s.index(';', i)
            return s[i:j + 1], j + 1
        if c == '[':
            t, j = one(s, i + 1)
            return '[' + t, j
        return c, i + 1
    if desc.startswith('('):
        args = []
        i = 1
        while desc[i] != ')':
            t, i = one(desc, i)
            args.append(t)
        ret, _ = one(desc, i + 1)
        return args, ret
    return one(desc, 0)[0]
