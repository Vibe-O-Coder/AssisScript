#!/usr/bin/env python3
"""Teste diferencial do backend SSA.

Gera programas aleatórios com int/bool, if/while/break/continue, && e ||,
if como valor, chamadas (incluindo recursão e funções pequenas inlinadas),
divisões e deslocamentos que podem falhar em execução, e compara a saída,
o diagnóstico e o status do binário otimizado (SSA) com --no-opt (emissor
de referência) e --no-ssa (emissor acumulador).

Uso: python3 tests/test-ssa.py [--programas N] [--semente S]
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
                f'    print(fibr({self.r.randint(0, 15)}), rec({self.r.randint(0, 50)}, 1));']
        for name, params, result in self.functions[1:]:
            args = [self.int_expr(scope, 2) if t == 'int' else self.bool_expr(scope, 2) for t in params]
            main.append(f'    print({name}({", ".join(args)}));')
        main += ['    return 0;', '}']
        return '\n'.join(lines + main) + '\n'


def run(cmd, timeout=20):
    p = subprocess.run(cmd, capture_output=True, timeout=timeout)
    return p.returncode, p.stdout, p.stderr


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--programas', type=int, default=int(os.environ.get('ASSIS_SSA_PROGRAMS', '120')))
    ap.add_argument('--semente', type=int, default=20261212)
    a = ap.parse_args()
    rng = random.Random(a.semente)
    checked = skipped = 0
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for i in range(a.programas):
            source = Gen(rng).program()
            path = tmp / f'p{i}.assis'
            path.write_text(source)
            outputs = []
            for flags in ([], ['--no-ssa'], ['--no-opt']):
                exe = tmp / f'p{i}{"".join(flags).replace("-", "_")}{EXE}'
                code, out, err = run([str(ASSIS), 'build', '--legacy', str(path), '-o', str(exe)] + flags)
                if code:
                    outputs = None
                    break
                try:
                    outputs.append(run([str(exe)]))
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
