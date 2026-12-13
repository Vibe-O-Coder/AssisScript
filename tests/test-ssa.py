#!/usr/bin/env python3
"""Teste diferencial do backend SSA.

Gera programas aleatórios com int/bool, if/while/break/continue, && e ||,
if como valor, chamadas (incluindo recursão e funções pequenas inlinadas),
e (metade dos programas) f64, i8/i32/u16/u64, byte, Array<int>/Array<f64>
com índices que podem sair dos limites, classes com campos, métodos,
herança e despacho virtual,
divisões e deslocamentos que podem falhar em execução, texto legado (text: len,
índice que pode sair do limite, ==, !=), f32, `is`, closures com value struct, locais com &, e compara a saída,
o diagnóstico e o status do binário otimizado (SSA) com --no-opt (emissor
de referência) e --no-ssa (emissor acumulador).

Uso: python3 tests/test-ssa.py [--programas N] [--semente S] [--alvo DESTINO] [--executor CMD]

--alvo compila para outro destino (ex.: linux-arm64) e --executor roda os
binários por um emulador (ex.: qemu-aarch64-static). Também por ambiente:
ASSIS_SSA_TARGET e ASSIS_SSA_RUNNER.
"""
import argparse, os, random, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSIS = Path(os.environ.get('ASSIS_BIN', ROOT / 'bin' / ('assis.exe' if os.name == 'nt' else 'assis')))
EXE = '.exe' if os.name == 'nt' else ''


class Gen:
    def __init__(self, rng):
        self.r = rng
        self.functions = []  # (name, [param types], result type)

    def pick(self, items):
        return self.r.choice(items)

    def literal(self):
        return str(self.pick([0, 1, 2, 3, 5, 7, 8, 13, 31, 63, 64, 100, 255, 1000, 65535, 123456789, 4294967296, 9223372036854775807]))

    def int_expr(self, scope, depth):
        ints = [n for n, t in scope if t == 'int']
        if depth <= 0 or self.r.random() < 0.25:
            if ints and self.r.random() < 0.7:
                return self.pick(ints)
            return self.literal()
        k = self.r.random()
        if k < 0.45:
            op = self.pick(['+', '-', '*', '&', '|', '^', '+', '-', '*'])
            return f'({self.int_expr(scope, depth - 1)} {op} {self.int_expr(scope, depth - 1)})'
        if k < 0.53:
            op = self.pick(['/', '%'])
            divisor = self.int_expr(scope, depth - 1)
            if self.r.random() < 0.85:
                divisor = f'(({divisor}) | 1)'
            return f'({self.int_expr(scope, depth - 1)} {op} {divisor})'
        if k < 0.60:
            op = self.pick(['<<', '>>'])
            count = self.int_expr(scope, depth - 1)
            if self.r.random() < 0.9:
                count = f'(({count}) & 63)'
            return f'({self.int_expr(scope, depth - 1)} {op} {count})'
        if k < 0.67:
            return f'{self.pick(["-", "~"])}({self.int_expr(scope, depth - 1)})'
        if k < 0.75:
            return f'(if ({self.bool_expr(scope, depth - 1)}) {self.int_expr(scope, depth - 1)} else {self.int_expr(scope, depth - 1)})'
        if k < 0.92:
            call = self.call(scope, depth - 1, 'int')
            if call:
                return call
        return self.int_expr(scope, 0)

    def bool_expr(self, scope, depth):
        bools = [n for n, t in scope if t == 'bool']
        if depth <= 0 or self.r.random() < 0.2:
            if bools and self.r.random() < 0.6:
                return self.pick(bools)
            return self.pick(['true', 'false'])
        k = self.r.random()
        if k < 0.5:
            op = self.pick(['<', '<=', '>', '>=', '==', '!='])
            return f'({self.int_expr(scope, depth - 1)} {op} {self.int_expr(scope, depth - 1)})'
        if k < 0.75:
            op = self.pick(['&&', '||'])
            return f'({self.bool_expr(scope, depth - 1)} {op} {self.bool_expr(scope, depth - 1)})'
        if k < 0.85:
            return f'!{self.bool_expr(scope, depth - 1)}'
        if k < 0.92:
            op = self.pick(['==', '!='])
            return f'({self.bool_expr(scope, depth - 1)} {op} {self.bool_expr(scope, depth - 1)})'
        call = self.call(scope, depth - 1, 'bool')
        return call or self.pick(['true', 'false'])

    def call(self, scope, depth, result):
        options = [f for f in self.functions if f[2] == result]
        if not options:
            return None
        name, params, _ = self.pick(options)
        if name == 'rec':
            return f'rec(({self.int_expr(scope, depth)}) & 63, {self.int_expr(scope, depth)})'
        args = [self.int_expr(scope, depth) if t == 'int' else self.bool_expr(scope, depth) for t in params]
        return f'{name}({", ".join(args)})'

    def block(self, scope, depth, loop, result, indent):
        lines = []
        scope = list(scope)
        for _ in range(self.r.randint(1, 4)):
            lines += self.statement(scope, depth, loop, result, indent)
        return lines

    def statement(self, scope, depth, loop, result, indent):
        pad = '    ' * indent
        k = self.r.random()
        mutable = [(n, t) for n, t in scope if n.startswith('v')]
        if k < 0.25 or not mutable:
            name = f'v{len(scope)}_{self.r.randint(0, 9999)}'
            t = self.pick(['int', 'int', 'bool'])
            value = self.int_expr(scope, 3) if t == 'int' else self.bool_expr(scope, 3)
            scope.append((name, t))
            return [f'{pad}let {name}: {t} = {value};']
        if k < 0.45:
            name, t = self.pick(mutable)
            if t == 'int':
                op = self.pick(['=', '+=', '-=', '*=', '^=', '&=', '|='])
                return [f'{pad}{name} {op} {self.int_expr(scope, 3)};']
            return [f'{pad}{name} = {self.bool_expr(scope, 3)};']
        if k < 0.6 and depth > 0:
            lines = [f'{pad}if ({self.bool_expr(scope, 2)}) {{']
            lines += self.block(scope, depth - 1, loop, result, indent + 1)
            if self.r.random() < 0.6:
                lines.append(f'{pad}}} else {{')
                lines += self.block(scope, depth - 1, loop, result, indent + 1)
            lines.append(f'{pad}}}')
            return lines
        if k < 0.72 and depth > 0:
            counter = f'i{len(scope)}_{self.r.randint(0, 9999)}'
            limit = self.r.randint(0, 12)
            inner = scope + [(counter, 'int')]
            lines = [f'{pad}let {counter}: int = 0;', f'{pad}while ({counter} < {limit}) {{', f'{pad}    {counter} += 1;']
            if self.r.random() < 0.3:
                lines.append(f'{pad}    if ({self.bool_expr(inner, 1)}) {{ {self.pick(["break", "continue"])}; }}')
            lines += self.block(inner, depth - 1, True, result, indent + 1)
            lines.append(f'{pad}}}')
            scope.append((counter, 'int'))
            return lines
        if k < 0.78 and loop:
            return [f'{pad}if ({self.bool_expr(scope, 1)}) {{ {self.pick(["break", "continue"])}; }}']
        if k < 0.84:
            value = self.int_expr(scope, 2) if result == 'int' else self.bool_expr(scope, 2) if result == 'bool' else None
            if value is not None:
                return [f'{pad}if ({self.bool_expr(scope, 1)}) {{ return {value}; }}']
        if k < 0.92 and indent == 1:
            values = [self.int_expr(scope, 2) if t == 'int' else n for n, t in scope[:3]] or ['0']
            return [f'{pad}print({", ".join(values)});']
        call = self.call(scope, 2, 'int')
        if call:
            return [f'{pad}{call};']
        return []

    def function(self, index):
        name = f'f{index}'
        params = [self.pick(['int', 'int', 'bool']) for _ in range(self.r.randint(0, 6))]
        result = self.pick(['int', 'int', 'bool'])
        scope = [(f'p{i}', t) for i, t in enumerate(params)]
        body = self.block(scope, 2, False, result, 1)
        tail = self.int_expr(scope + [], 3) if result == 'int' else self.bool_expr(scope, 3)
        signature = ', '.join(f'p{i}: {t}' for i, t in enumerate(params))
        text = [f'fn {name}({signature}): {result} {{'] + body + [f'    return {tail};', '}']
        self.functions.append((name, params, result))
        return text

    def program(self):
        lines = [
            'pure fn rec(n: int, acc: int): int { if (n <= 0) { return acc; } return rec(n - 1, acc + n * 3); }',
            'pure fn fibr(n: int): int { if (n < 2) { return n; } return fibr(n - 1) + fibr(n - 2); }',
            # Self calls through +: before an observable effect (kept) and after one (accumulated).
            'fn after(n: int): int { if (n <= 0) { return 1; } let r: int = n * 2 + after(n - 1); print(r); return r; }',
            'fn before(n: int, k: int): int { if (n <= 0) { return k; } print(n); if (n == 3) { return before(n - 2, k * 2); } return n * k + before(n - 1, k + 1); }',
        ]
        self.functions = [('rec', ['int', 'int'], 'int')]
        for i in range(self.r.randint(1, 5)):
            lines += self.function(i)
        scope = []
        body = []
        for _ in range(self.r.randint(2, 6)):
            body += self.statement(scope, 2, False, None, 1)
        printed = [n for n, _ in scope][:6] or ['0']
        main = ['fn main(): int {'] + body + [f'    print({", ".join(printed)});',
                f'    print(fibr({self.r.randint(0, 15)}), rec({self.r.randint(0, 50)}, 1));',
                f'    print(after({self.r.randint(0, 6)}), before({self.r.randint(0, 9)}, {self.r.randint(-3, 3)}));']
        for name, params, result in self.functions[1:]:
            args = [self.int_expr(scope, 2) if t == 'int' else self.bool_expr(scope, 2) for t in params]
            main.append(f'    print({name}({", ".join(args)}));')
        main += ['    return 0;', '}']
        return '\n'.join(lines + main) + '\n'


class GenMem:
    """Programas com memória: f64, inteiros estreitos, Array, classes e métodos."""
    NARROW = ['i8', 'i32', 'u16', 'u64']

    def __init__(self, rng):
        self.r = rng

    def pick(self, items):
        return self.r.choice(items)

    def int_lit(self):
        return str(self.pick([0, 1, 2, 3, 5, 7, 31, 100, 255, 1000, 65535, 2147483647, 4294967296, 9223372036854775807]))

    def f_lit(self):
        return self.pick(['0.0', '1.0', '0.5', '2.5', '-3.25', '1000000.0', '0.1', '1e300', '-0.0'])

    def var(self, scope, t):
        names = [n for n, k in scope if k == t]
        return self.pick(names) if names else None

    def int_expr(self, scope, d):
        v = self.var(scope, 'int')
        if d <= 0 or self.r.random() < 0.25:
            return v if v and self.r.random() < 0.7 else self.int_lit()
        k = self.r.random()
        if k < 0.35:
            return f'({self.int_expr(scope, d - 1)} {self.pick(["+", "-", "*", "&", "|", "^"])} {self.int_expr(scope, d - 1)})'
        if k < 0.42:
            return f'({self.int_expr(scope, d - 1)} {self.pick(["/", "%"])} (({self.int_expr(scope, d - 1)}) | 1))'
        if k < 0.50:
            return f'int({self.f_expr(scope, d - 1)})'
        if k < 0.58:
            t = self.pick(self.NARROW)
            return f'int({self.narrow_expr(scope, d - 1, t)})'
        if k < 0.66:
            return 'len(a)'
        if k < 0.76:
            return f'a[({self.int_expr(scope, d - 1)} & 1023) % (len(a) + {self.pick([0, 0, 0, 1])})]'
        if k < 0.80:
            q = self.var(scope, 'P')
            if q:
                return self.pick([f'{q}.x', f'int({q}.w)', f'pdot({q}, {self.int_expr(scope, d - 1)})', f'pdot(pmove({q}, {self.int_expr(scope, d - 1)}), 2)'])
        if k < 0.82 and self.r.random() < 0.6:
            sv = self.slice_expr(scope, d - 1)
            m = self.int_expr(scope, d - 1)
            return self.pick([f'ssum({sv})', f'len({sv})', f'sfirst({sv}, ({m}) & 3)', f'scount({sv}, byte(({m}) & 127), 0)',
                              f'qsum(qstep(new Q({m}, {self.f_expr(scope, d - 1)}), ({m}) & 3))', f'rsum(rdeep(({m}) & 7, {self.f_expr(scope, d - 1)}))', f'qsum(n.half({m}))', f'qsum(half2(l, {m}))', f'qsum(qdeep(new Q({m}, {self.f_expr(scope, d - 1)}), ({m}) & 7))', f'n.eat({sv})', f'eat2(l, {sv})',
                              f'viaold({m})', f'int({sv}[({m}) & 1])',
                              f'ev(emk(({m}) & 7, {self.f_expr(scope, d - 1)}))', f'ev(erec(emk(({m}) & 7, 1.5), ({m}) & 3))',
                              f'run(x => x * 3 + {self.var(scope, "int") or "1"}, {m})', f'apply(twice, {m})',
                              f'wsum(wmk({m}, {self.f_expr(scope, d - 1)}))', f'eqv(eqmk({m}))', f'qsum(aq[(({m}) & 1023) % len(aq)])', f'wsum(aw[(({m}) & 1023) % len(aw)])', f'tb(({m}) & 1023)',
                              f'aq[(({m}) & 1023) % (len(aq) + {self.pick([0, 0, 1])})].a',
                              'many(' + ', '.join(self.int_expr(scope, 0) for _ in range(8)) + ')'])
        if k < 0.84:
            return self.pick(['n.v', 'n.score(' + self.int_expr(scope, d - 1) + ')', 'call(l, ' + self.int_expr(scope, d - 1) + ')', 'call(n, 3)', 'int(n.b)', 'int(n.w)'])
        if k < 0.90:
            return f'total(a, {self.int_expr(scope, d - 1)})'
        return f'(if ({self.bool_expr(scope, d - 1)}) {self.int_expr(scope, d - 1)} else {self.int_expr(scope, d - 1)})'

    def f_expr(self, scope, d):
        v = self.var(scope, 'f64')
        if d <= 0 or self.r.random() < 0.25:
            return v if v and self.r.random() < 0.7 else self.f_lit()
        k = self.r.random()
        if k < 0.5:
            return f'({self.f_expr(scope, d - 1)} {self.pick(["+", "-", "*", "/"])} {self.f_expr(scope, d - 1)})'
        if k < 0.6:
            return f'-({self.f_expr(scope, d - 1)})'
        if k < 0.75:
            return f'f64({self.int_expr(scope, d - 1)})'
        if k < 0.85:
            return f'd[({self.int_expr(scope, d - 1)} & 1023) % (len(d) + {self.pick([0, 0, 1])})]'
        if k < 0.92:
            q = self.var(scope, 'P')
            return f'{q}.y' if q and self.r.random() < 0.5 else 'n.f'
        return f'(if ({self.bool_expr(scope, d - 1)}) {self.f_expr(scope, d - 1)} else {self.f_expr(scope, d - 1)})'

    def narrow_expr(self, scope, d, t):
        v = self.var(scope, t)
        if d <= 0 or self.r.random() < 0.3:
            return v if v and self.r.random() < 0.6 else f'{t}({self.int_expr(scope, 0)})'
        k = self.r.random()
        if k < 0.5:
            return f'({self.narrow_expr(scope, d - 1, t)} {self.pick(["+", "-", "*", "&", "|", "^"])} {self.narrow_expr(scope, d - 1, t)})'
        if k < 0.6:
            return f'({self.narrow_expr(scope, d - 1, t)} {self.pick(["/", "%"])} ({self.narrow_expr(scope, d - 1, t)} | {t}(1)))'
        if k < 0.7:
            return f'({self.narrow_expr(scope, d - 1, t)} {self.pick(["<<", ">>"])} ({self.narrow_expr(scope, d - 1, t)} & {t}(7)))'
        if k < 0.8 and t != 'u64' and t != 'u16':
            return f'-({self.narrow_expr(scope, d - 1, t)})'
        return f'{t}({self.int_expr(scope, d - 1)})'

    def bool_expr(self, scope, d):
        k = self.r.random()
        if d <= 0 or k < 0.15:
            return self.pick(['true', 'false'])
        if k < 0.45:
            return f'({self.int_expr(scope, d - 1)} {self.pick(["<", "<=", ">", ">=", "==", "!="])} {self.int_expr(scope, d - 1)})'
        if k < 0.70:
            return f'({self.f_expr(scope, d - 1)} {self.pick(["<", "<=", ">", ">=", "==", "!="])} {self.f_expr(scope, d - 1)})'
        if k < 0.85:
            t = self.pick(self.NARROW)
            return f'({self.narrow_expr(scope, d - 1, t)} {self.pick(["<", ">=", "==", "!="])} {self.narrow_expr(scope, d - 1, t)})'
        return f'({self.bool_expr(scope, d - 1)} {self.pick(["&&", "||"])} {self.bool_expr(scope, d - 1)})'

    def slice_expr(self, scope, d):
        names = [n for n, t in scope if t == 'S'] + ['s']
        base = self.pick(names)
        if d <= 0 or self.r.random() < 0.4:
            return base
        m = self.pick(['& 3', '& 3', '& 3', '& 15'])
        a, b = self.int_expr(scope, 0), self.int_expr(scope, 0)
        return self.pick([f'smid({base}, ({a}) {m}, ({b}) & 3)', f'slice_of({base}, ({a}) & 1, ({b}) & 1)', f'utf8("{self.pick(["", "a", "xyz", "hello"])}")'])

    def p_new(self, scope):
        return f'new P({self.int_expr(scope, 2)}, {self.f_expr(scope, 2)}, i32({self.int_expr(scope, 1)}))'

    def statement(self, scope, depth, pad):
        k = self.r.random()
        if k < 0.08:
            q = self.var(scope, 'P')
            if q and self.r.random() < 0.5:
                value = self.pick([self.p_new(scope), f'pmove({q}, {self.int_expr(scope, 1)})', self.pick([n for n, t in scope if t == 'P'])])
                return [f'{pad}{q} = {value};']
            if q and self.r.random() < 0.4:
                name = f'x{len(scope)}'
                scope.append((name, 'int'))
                return [f'{pad}let {name}: int = n.take({q});']
            name = f'x{len(scope)}'
            value = self.p_new(scope)
            scope.append((name, 'P'))
            return [f'{pad}let {name}: P = {value};']
        if k < 0.22:
            t = self.pick(['int', 'f64', 'i32', 'u64', 'i8', 'u16'])
            name = f'x{len(scope)}'
            value = self.int_expr(scope, 3) if t == 'int' else self.f_expr(scope, 3) if t == 'f64' else self.narrow_expr(scope, 3, t)
            scope.append((name, t))
            return [f'{pad}let {name}: {t} = {value};']
        if k < 0.34:
            locals_ = [(n, t) for n, t in scope if n.startswith('x') and t != 'P']
            if locals_:
                n, t = self.pick(locals_)
                value = self.int_expr(scope, 2) if t == 'int' else self.f_expr(scope, 2) if t == 'f64' else self.narrow_expr(scope, 2, t)
                op = self.pick(['=', '+=', '-=', '*=']) if t != 'f64' else self.pick(['=', '+=', '*='])
                return [f'{pad}{n} {op} {value};']
        if k < 0.38 and self.r.random() < 0.5:
            name = f't{len(scope)}'
            value = self.slice_expr(scope, 2)
            scope.append((name, 'S'))
            return [f'{pad}borrow {name}: slice<byte> = {value};']
        if k < 0.42:
            return [f'{pad}a.push({self.int_expr(scope, 2)}); d.push({self.f_expr(scope, 2)}); aq.push(new Q({self.int_expr(scope, 1)}, {self.f_expr(scope, 1)})); aw.push(wmk({self.int_expr(scope, 1)}, 0.25));']
        if k < 0.50:
            return [f'{pad}if (len(a) > 0) {{ a[({self.int_expr(scope, 2)} & 1023) % len(a)] {self.pick(["=", "+=", "^="])} {self.int_expr(scope, 2)}; }}']
        if k < 0.53:
            return [f'{pad}a[{self.int_expr(scope, 1)} & 3] = 1;']
        if k < 0.60:
            return [f'{pad}n.bump({self.int_expr(scope, 2)}); l.bump({self.int_expr(scope, 1)});']
        if k < 0.65:
            return [f'{pad}n.f = n.f * {self.f_expr(scope, 1)} + 1.0;']
        if k < 0.70 and self.r.random() < 0.4:
            # Counted loop over arrays: range checks hoisted out of the loop.
            n = len(scope)
            j0 = self.pick(['0', '0', '1', '-1', f'({self.int_expr(scope, 1)} & 3)'])
            lim = self.pick(['len(a)', 'len(a) + 1', 'len(d)', str(self.r.randint(0, 12)), f'({self.int_expr(scope, 1)} & 15)'])
            ba, bd = self.pick(['', '1 + ', '2 + ']), self.pick(['', '', '1 + '])
            scope.append((f's{n}', 'int'))
            return [f'{pad}let s{n}: int = 0; let j{n}: int = {j0};',
                    f'{pad}while (j{n} < {lim}) {{ s{n} += a[{ba}j{n}] * 3; d[{bd}j{n}] = d[{bd}j{n}] + 1.5; j{n} += 1; }}']
        if k < 0.75 and depth > 0:
            c = f'i{len(scope)}'
            inner = scope + [(c, 'int')]
            lines = [f'{pad}let {c}: int = 0;', f'{pad}while ({c} < {self.r.randint(0, 9)}) {{', f'{pad}    {c} += 1;']
            for _ in range(self.r.randint(1, 3)):
                lines += self.statement(inner, depth - 1, pad + '    ')
            lines.append(f'{pad}}}')
            scope.append((c, 'int'))
            return lines
        if k < 0.83 and depth > 0:
            lines = [f'{pad}if ({self.bool_expr(scope, 2)}) {{']
            inner = list(scope)
            for _ in range(self.r.randint(1, 2)):
                lines += self.statement(inner, depth - 1, pad + '    ')
            lines.append(f'{pad}}}')
            return lines
        # f64 is printed through int(...): print(f64) formats with a hidden
        # temporary that keeps the function on the accumulator emitter.
        values = [self.show(n, t) for n, t in scope[-4:]] or ['0']
        return [f'{pad}print({", ".join(values)});']

    def show(self, n, t):
        if t == 'f64':
            return f'int({n} * 1000.0)'
        if t == 'P':
            return f'pdot({n}, 1)'
        if t == 'S':
            return self.pick([n, f'len({n})', f'ssum({n})'])
        return n

    def program(self):
        lines = [
            'value struct P { let x: int; let y: f64; let w: i32; }',
            'fn pdot(p: P, k: int): int { return p.x * k + int(p.y) - int(p.w); }',
            'fn pmove(p: P, k: int): P { if (k > 3) { return new P(p.x + k, p.y * 0.5, p.w); } return p; }',
            'class Node {',
            '    let v: int; let f: f64; let b: byte; let w: i32;',
            '    fn init(borrow mut self, v: int): void { self.v = v; self.f = f64(v) * 0.5; self.b = byte(v & 255); self.w = i32(v); }',
            '    fn score(borrow self, k: int): int { return self.v * k + int(self.b) - int(self.w); }',
            '    fn take(borrow mut self, p: P): int { self.v += p.x & 7; return self.v + int(p.w); }',
            '    fn bump(borrow mut self, k: int): void { self.v += k; self.w = self.w * i32(3) + i32(k); self.b = byte((int(self.b) + k) & 255); }',
            '    fn eat(borrow self, borrow s: slice<byte>): int { return self.v * 7 + len(s); }',
            '    fn half(borrow self, k: int): Q { return new Q(self.v + k, f64(k) * 0.5); }',
            '}',
            'class Leaf extends Node {',
            '    fn score(borrow self, k: int): int { return self.v - k * 2; }',
            '    fn eat(borrow self, borrow s: slice<byte>): int { return ssum(s) - self.v; }',
            '    fn half(borrow self, k: int): Q { return new Q(self.v - k, f64(k) * 2.5); }',
            '}',
            'fn call(borrow x: Node, k: int): int { return x.score(k); }',
            'fn eat2(borrow x: Node, borrow s: slice<byte>): int { return x.eat(s) + 1; }',
            'fn ssum(borrow s: slice<byte>): int { let t: int = 0; let i: int = 0; while (i < len(s)) { t = t * 31 + int(s[i]); i += 1; } return t; }',
            'fn smid(borrow s: slice<byte>, a: int, n: int): borrow(s) slice<byte> { return slice_of(s, a, n); }',
            'fn sfirst(borrow s: slice<byte>, k: int): int { return int(s[k]); }',
            'fn scount(borrow s: slice<byte>, c: byte, depth: int): int { if (len(s) == 0 || depth > 50) { return 0; } let r: int = 0; if (s[0] == c) { r = 1; } return r + scount(slice_of(s, 1, len(s) - 1), c, depth + 1); }',
            'value struct Q { let a: int; let b: f64; }',
            'fn qstep(q: Q, k: int): Q { if (k <= 0) { return q; } return qstep(new Q(q.a + k, q.b * 0.5 + 1.0), k - 1); }',
            'fn qsum(q: Q): int { return q.a + int(q.b * 100.0); }',
            'value struct R { let a: int; let b: f64; let c: i32; let d: bool; }',
            'fn rdeep(k: int, x: f64): R { if (k <= 0) { return new R(k, x, i32(7), true); } val r: R = rdeep(k - 1, x * 1.5); return new R(r.a + k, r.b - 0.25, r.c * i32(3) + i32(k), !r.d); }',
            'fn rsum(r: R): int { return r.a * 1000 + int(r.b * 10.0) + int(r.c) + (if (r.d) 1 else 0); }',
            'fn half2(borrow x: Node, k: int): Q { return x.half(k); }',
            'enum E { A(int); B(f64, i32); C; D(bool, int, u16); }',
            'fn ev(e: E): int { match (e) { A(x) { return x; } B(f, w) { return int(f * 4.0) + int(w); } C { return -7; } D(b, x, u) { if (b) { return x + int(u); } return x - int(u); } } return 0; }',
            'fn emk(k: int, f: f64): E { if (k % 4 == 0) { return new E.A(k); } if (k % 4 == 1) { return new E.B(f, i32(k - 3)); } if (k % 4 == 2) { return new E.C(); } return new E.D(k > 5, k * 3, u16(k + 60000)); }',
            'fn erec(e: E, n: int): E { if (n <= 0) { return e; } val r: E = erec(e, n - 1); return emk(ev(r) & 15, 0.5); }',
            'pure fn twice(x: int): int { return x * 2; }',
            'value struct W { let q: Q; let k: i32; let r: Q; }',
            'value struct T3 { let a: int; let b: int; let c: int; }',
            'fn tb(k: int): int { own p: *T3 = alloc<T3>(3); p[k % 3] = new T3(k, k + 1, k + 2); val t: T3 = p[k % 3]; return t.a + t.b + t.c + len(p); }',
            'enum EQ { One(Q); Two(int, Q); Nada; }',
            'fn wmk(k: int, f: f64): W { return new W(new Q(k, f), i32(k * 3), new Q(k + 1, f * 2.0)); }',
            'fn wsum(w: W): int { return qsum(w.q) + int(w.k) + w.r.a + int(w.r.b); }',
            'fn eqv(e: EQ): int { match (e) { One(q) { return qsum(q); } Two(k, q) { return k + q.a; } Nada { return 3; } } return 0; }',
            'fn eqmk(k: int): EQ { if (k % 3 == 0) { return new EQ.One(new Q(k, 1.25)); } if (k % 3 == 1) { return new EQ.Two(k * 2, new Q(-k, 0.5)); } return new EQ.Nada(); }',
            'fn many(a: int, b: int, c: int, d: int, e: int, f: int, g: int, h: int): int { return a - b * 2 + c * 3 - d + e * 5 - f + g * 7 - h; }',
            'fn apply(f: pure fn(int): int, x: int): int { return f(x) + 1; }',
            'fn run(borrow c: closure(int): int, x: int): int { return c(x) * 10 + 1; }',
            'fn qdeep(q: Q, k: int): Q { if (k <= 0) { return q; } val r: Q = qdeep(new Q(q.a + k, q.b * 0.5 + 1.0), k - 1); return new Q(r.a * 3 - k, r.b + f64(k)); }',
            'fn viaold(k: int): int { val t = "xyz"; own lf: Leaf = new Leaf(k); borrow s: slice<byte> = utf8("hello, world"); val q: Q = qstep(new Q(k, 1.5), k & 3); print(smid(s, k & 7, 3)); return ssum(smid(s, k & 7, 3)) + q.a + int(q.b) + len(t) + rsum(rdeep(k & 3, 2.0)) + qsum(half2(lf, k)) + ev(erec(emk(k, 2.5), 2)) + run(x => x + k, 2) + apply(twice, k); }',
            'unsafe fn tcount(t: text, c: byte): int { let n: int = 0; let i: int = 0; while (i < len(t)) { if (t[i] == c) { n += 1; } i += 1; } return n; }',
            'unsafe fn tpick(k: int): text { if (k % 3 == 0) { return "zero"; } if (k % 3 == 1) { return ""; } return "AssisScript"; }',
            'unsafe fn tmix(k: int): int { val t: text = tpick(k); let r: int = len(t) * 100 + tcount(t, byte(115)); if (t == "zero") { r += 7; } if (t != tpick(k + 1)) { r += 1000; } if (k >= 0 && k < len(t)) { r += int(t[k]); } return r; }',
            'unsafe fn tat(k: int, i: int): int { return int(tpick(k)[i]); }',
            'fn fmix(a: f32, k: int): int { let t: f32 = a; let i: int = 0; while (i < k) { t = t * f32(1.5) - f32(0.25); if (t > f32(100.0)) { t = t / f32(3.0); } i += 1; } return int(t * f32(10.0)) + (if (t == a) 1 else 0) + (if (-t < a) 2 else 0); }',
            'fn addr(n: int): int { let x: int = n; let y: byte = byte(n & 255); unsafe { let p: *int = &x; let q: *byte = &y; let i: int = 0; while (i < 4) { *p = *p * 3 + i; x += 1; *q = byte(int(*q) + x); i += 1; } } return x + int(y); }',
            'fn kind(borrow x: Node): int { if (x is Leaf) { return 2; } return 1; }',
            'fn prun(borrow c: closure(Q, int): int, k: int): int { return c(new Q(k, 1.5), k + 1) * 3; }',
            'fn total(borrow v: Array<int>, k: int): int { let t: int = 0; let i: int = 0; while (i < len(v)) { t += v[i] * k; i += 1; } return t; }',
            'fn main(): int {',
            f'    own a: Array<int> = [{self.r.randint(0, 9)}, {self.r.randint(0, 9)}]; own d: Array<f64> = [0.5];',
            f'    own n: Node = new Node({self.r.randint(-50, 50)}); own l: Leaf = new Leaf({self.r.randint(-50, 50)});',
            f'    own aq: Array<Q> = [new Q({self.r.randint(-9, 9)}, 0.5)]; own aw: Array<W> = [wmk({self.r.randint(-9, 9)}, 0.5)];',
            f'    borrow s: slice<byte> = utf8("{self.pick(["hello, world", "abcdefghijklmnop", "AssisScript 3.3"])}");',
        ]
        scope = []
        for _ in range(self.r.randint(3, 9)):
            lines += self.statement(scope, 2, '    ')
        printed = [self.show(n, t) for n, t in scope][:6] or ['0']
        lines += [f'    print({", ".join(printed)});', '    print(s, ssum(s), scount(s, byte(108), 0), qsum(qstep(new Q(3, 2.5), 4)), qsum(qdeep(new Q(1, 0.5), 5)), eat2(l, s), n.eat(s), viaold(5));', '    print(total(a, 1), len(d), n.v, int(n.f * 1000.0), int(n.w), call(l, 2), kind(n), kind(l));',
                  f'    val kk: int = {self.r.randint(-9, 9)}; print(prun((q, j) => q.a * j + int(q.b * 4.0) + kk, {self.r.randint(-9, 9)}), fmix(f32({self.pick(["0.0", "1.5", "-2.75", "1000.0", "0.1"])}), {self.r.randint(0, 12)}), f32({self.pick(["0.5", "3.25", "-1.0"])}), addr({self.r.randint(-99, 99)}));',
                  f'    unsafe {{ print(tmix({self.r.randint(-1, 13)}), tmix({self.r.randint(-1, 13)}), tpick({self.r.randint(0, 5)}), tat({self.r.randint(0, 5)}, {self.pick([0, 1, 3, 4, 10, 11])})); }}', '    return 0;', '}']
        return '\n'.join(lines) + '\n'


def run(cmd, timeout=20):
    p = subprocess.run(cmd, capture_output=True, timeout=timeout)
    return p.returncode, p.stdout, p.stderr


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--programas', type=int, default=int(os.environ.get('ASSIS_SSA_PROGRAMS', '120')))
    ap.add_argument('--semente', type=int, default=20261212)
    ap.add_argument('--alvo', default=os.environ.get('ASSIS_SSA_TARGET', ''))
    ap.add_argument('--executor', default=os.environ.get('ASSIS_SSA_RUNNER', ''))
    a = ap.parse_args()
    target = ['--target', a.alvo] if a.alvo else []
    runner = a.executor.split() if a.executor else []
    rng = random.Random(a.semente)
    checked = skipped = 0
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for i in range(a.programas):
            source = (GenMem(rng) if i % 2 else Gen(rng)).program()
            path = tmp / f'p{i}.assis'
            path.write_text(source)
            outputs = []
            for flags in ([], ['--no-ssa'], ['--no-opt']):
                exe = tmp / f'p{i}{"".join(flags).replace("-", "_")}{EXE}'
                code, out, err = run([str(ASSIS), 'build', '--legacy', str(path), '-o', str(exe)] + target + flags)
                if code:
                    outputs = None
                    break
                try:
                    outputs.append(run(runner + [str(exe)]))
                except subprocess.TimeoutExpired:
                    outputs.append(('timeout', b'', b''))
            if outputs is None:
                if not flags:
                    print(err.decode(errors='replace'), file=sys.stderr)
                    print(source, file=sys.stderr)
                    sys.exit(f'FALHA: programa {i} não compilou')
                skipped += 1
                continue
            if outputs[0] != outputs[2] or outputs[1] != outputs[2]:
                keep = ROOT / 'build' / f'ssa-falha-{a.semente}-{i}.assis'
                keep.parent.mkdir(exist_ok=True)
                keep.write_text(source)
                for name, (code, out, err) in zip(('ssa', 'no-ssa', 'no-opt'), outputs):
                    print(f'--- {name}: status {code}\n{out.decode(errors="replace")}{err.decode(errors="replace")}', file=sys.stderr)
                sys.exit(f'FALHA: programa {i} diverge; fonte em {keep}')
            checked += 1
    print(f'ASSIS: {checked} programas aleatórios iguais em SSA, --no-ssa e --no-opt ({skipped} ignorados).')


if __name__ == '__main__':
    main()
