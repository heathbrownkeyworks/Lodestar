# A rough AS2 decompiler: a stack simulation that prints one statement a line, with jumps left as gotos.
# Good enough to read what a movie's functions call and with what.
import struct
import sys

b = open(sys.argv[1], 'rb').read()
BIN = {0x0A: '+', 0x0B: '-', 0x0C: '*', 0x0D: '/', 0x0E: '==', 0x0F: '<', 0x10: '&&', 0x11: '||', 0x13: 'eq', 0x21: 'add',
       0x3F: '%', 0x47: '+', 0x48: '<', 0x49: '==', 0x60: '&', 0x61: '|', 0x62: '^', 0x63: '<<', 0x64: '>>', 0x65: '>>>',
       0x66: '===', 0x67: '>', 0x68: 'gt', 0x54: 'instanceof'}


def cstr(d, i):
    j = d.index(b'\0', i)
    return d[i:j].decode('latin1'), j + 1


def member(obj, name):
    if name.startswith("'") and name.endswith("'") and name[1:-1].replace('_', 'a').replace('$', 'a').isalnum():
        return f'{obj}.{name[1:-1]}'
    return f'{obj}[{name}]'


def plain(name):
    return name[1:-1] if name.startswith("'") and name.endswith("'") else f'({name})'


def dis(d, start, end, ind, pool, regs):
    i = start
    st = []
    pad = '  ' * ind

    def pop():
        return st.pop() if st else '<?>'

    def out(text, at):
        print(f'{pad}{at:06d} {text}')

    def args():
        n = pop()
        try:
            n = int(float(n))
        except ValueError:
            return f'<{n} args>'
        return ', '.join(pop() for _ in range(n))

    while i < end:
        op = d[i]
        at = i
        i += 1
        ln = 0
        if op >= 0x80:
            ln = struct.unpack_from('<H', d, i)[0]
            i += 2
        body = d[i:i + ln]
        nxt = i + ln
        if op == 0:
            pass
        elif op == 0x88:
            n = struct.unpack_from('<H', body, 0)[0]
            k = 2
            pool.clear()
            for _ in range(n):
                s, k = cstr(body, k)
                pool.append(s)
        elif op == 0x96:
            k = 0
            while k < len(body):
                t = body[k]
                k += 1
                if t == 0:
                    s, k = cstr(body, k)
                    st.append(repr(s))
                elif t == 1:
                    st.append(str(struct.unpack_from('<f', body, k)[0]))
                    k += 4
                elif t == 2:
                    st.append('null')
                elif t == 3:
                    st.append('undefined')
                elif t == 4:
                    st.append(regs.get(body[k], 'r%d' % body[k]))
                    k += 1
                elif t == 5:
                    st.append('true' if body[k] else 'false')
                    k += 1
                elif t == 6:
                    hi, lo = struct.unpack_from('<II', body, k)
                    k += 8
                    v = struct.unpack('<d', struct.pack('<II', lo, hi))[0]
                    st.append(str(int(v)) if v == v and abs(v) < 1e15 and v == int(v) else str(v))
                elif t == 7:
                    st.append(str(struct.unpack_from('<i', body, k)[0]))
                    k += 4
                elif t == 8:
                    st.append(repr(pool[body[k]]) if body[k] < len(pool) else 'c?')
                    k += 1
                elif t == 9:
                    x = struct.unpack_from('<H', body, k)[0]
                    k += 2
                    st.append(repr(pool[x]) if x < len(pool) else 'c?')
                else:
                    break
        elif op in (0x9B, 0x8E):
            fn, k = cstr(body, 0)
            n = struct.unpack_from('<H', body, k)[0]
            k += 2
            inner = {}
            flags = 0
            if op == 0x8E:
                k += 1
                flags = struct.unpack_from('<H', body, k)[0]
                k += 2
            ps = []
            for _ in range(n):
                r = 0
                if op == 0x8E:
                    r = body[k]
                    k += 1
                s, k = cstr(body, k)
                ps.append(s)
                if r:
                    inner[r] = s
            if op == 0x8E:
                # preloaded registers, in order: this, arguments, super, _root, _parent, _global
                r = 1
                for bit, nm in ((0x01, 'this'), (0x04, 'arguments'), (0x10, 'super'), (0x40, '_root'), (0x80, '_parent'), (0x100, '_global')):
                    if flags & bit:
                        inner[r] = nm
                        r += 1
            size = struct.unpack_from('<H', body, k)[0]
            label = f'function {fn}({", ".join(ps)})'
            if fn:
                out(label + ' {', at)
                dis(d, nxt, nxt + size, ind + 1, pool, inner)
                print(f'{pad}}}')
            else:
                # an anonymous function is a value: print its body now, under a marker
                mark = f'<fn@{at}>'
                out(f'{mark} = {label} {{', at)
                dis(d, nxt, nxt + size, ind + 1, pool, inner)
                print(f'{pad}}}')
                st.append(mark)
            nxt += size
        elif op == 0x99:
            off = struct.unpack_from('<h', body, 0)[0]
            out(f'goto {nxt + off:06d}   [stack: {st[-2:]}]' if st else f'goto {nxt + off:06d}', at)
        elif op == 0x9D:
            off = struct.unpack_from('<h', body, 0)[0]
            out(f'if ({pop()}) goto {nxt + off:06d}', at)
        elif op == 0x87:
            v = pop()
            r = body[0]
            name = regs.get(r, 'r%d' % r)
            out(f'{name} = {v}', at)
            st.append(name)
        elif op == 0x17:
            v = pop()
            if not (v.startswith('r') and v[1:].isdigit()) and v not in regs.values():
                out(v, at)
        elif op == 0x1C:
            st.append(plain(pop()))
        elif op == 0x1D:
            v = pop()
            out(f'{plain(pop())} = {v}', at)
        elif op in (0x3C,):
            v = pop()
            out(f'var {plain(pop())} = {v}', at)
        elif op == 0x41:
            out(f'var {plain(pop())}', at)
        elif op == 0x4E:
            n = pop()
            st.append(member(pop(), n))
        elif op == 0x4F:
            v = pop()
            n = pop()
            out(f'{member(pop(), n)} = {v}', at)
        elif op == 0x52:
            n = pop()
            o = pop()
            a = args()
            st.append(f'{o}({a})' if n in ('undefined', "''") else f'{member(o, n)}({a})')
        elif op == 0x3D:
            n = pop()
            st.append(f'{plain(n)}({args()})')
        elif op == 0x40:
            n = pop()
            st.append(f'new {plain(n)}({args()})')
        elif op == 0x53:
            n = pop()
            o = pop()
            st.append(f'new {member(o, n)}({args()})')
        elif op == 0x42:
            st.append(f'[{args()}]')
        elif op == 0x43:
            n = pop()
            try:
                n = int(float(n))
            except ValueError:
                n = 0
            parts = []
            for _ in range(n):
                v = pop()
                parts.append(f'{plain(pop())}: {v}')
            st.append('{' + ', '.join(parts) + '}')
        elif op in BIN:
            r = pop()
            st.append(f'({pop()} {BIN[op]} {r})')
        elif op == 0x12:
            st.append(f'!{pop()}')
        elif op == 0x3E:
            out(f'return {pop()}', at)
        elif op == 0x4C:
            st.append(st[-1] if st else '<?>')
        elif op == 0x4D:
            if len(st) > 1:
                st[-1], st[-2] = st[-2], st[-1]
        elif op == 0x50:
            st.append(f'({pop()} + 1)')
        elif op == 0x51:
            st.append(f'({pop()} - 1)')
        elif op == 0x44:
            st.append(f'typeof({pop()})')
        elif op in (0x4A, 0x4B, 0x18):
            pass
        elif op == 0x3A:
            n = pop()
            st.append(f'delete {member(pop(), n)}')
        elif op == 0x3B:
            st.append(f'delete {plain(pop())}')
        elif op == 0x69:
            sup = pop()
            out(f'{pop()} extends {sup}', at)
        elif op == 0x2C:
            out(f'implements {st}', at)
            st.clear()
        elif op in (0x46, 0x55):
            out(f'enumerate {pop()}', at)
            st.append('<key>')
        elif op == 0x8C:
            out(f'gotoLabel {body[:-1].decode("latin1")!r}', at)
        elif op == 0x81:
            out(f'gotoFrame {struct.unpack_from("<H", body, 0)[0]}', at)
        elif op == 0x9F:
            out(f'gotoFrame2 {pop()} (play={body[0] & 1})', at)
        elif op == 0x06:
            out('play()', at)
        elif op == 0x07:
            out('stop()', at)
        elif op == 0x34:
            st.append('getTimer()')
        elif op == 0x2B:
            o = pop()
            st.append(f'({pop()})({o})')
        elif op == 0x94:
            out(f'with ({pop()}) [{struct.unpack_from("<H", body, 0)[0]} bytes]', at)
        elif op == 0x22:
            n = pop()
            st.append(f'getProperty({pop()}, {n})')
        elif op == 0x23:
            v = pop()
            n = pop()
            out(f'setProperty({pop()}, {n}, {v})', at)
        else:
            out(f'op{op:02X} [stack: {st[-3:]}]', at)
        i = nxt


def rect_bytes(d, i):
    nbits = d[i] >> 3
    return (5 + 4 * nbits + 7) // 8


def tags(d, i, end, depth):
    while i < end:
        hdr = struct.unpack_from('<H', d, i)[0]
        i += 2
        code = hdr >> 6
        ln = hdr & 0x3F
        if ln == 0x3F:
            ln = struct.unpack_from('<I', d, i)[0]
            i += 4
        if code == 39:
            print(f'--- DefineSprite {struct.unpack_from("<H", d, i)[0]}')
            tags(d, i + 4, i + ln, depth + 1)
        elif code == 12:
            print(f'--- DoAction (depth {depth})')
            dis(d, i, i + ln, 1, [], {})
        elif code == 59:
            print(f'--- DoInitAction sprite {struct.unpack_from("<H", d, i)[0]}')
            dis(d, i + 2, i + ln, 1, [], {})
        elif code == 43:
            s, _ = cstr(d, i)
            print(f'--- FrameLabel {s!r} (depth {depth})')
        i += ln


tags(b, rect_bytes(b, 0) + 4, len(b), 0)
