"""Core standard library usable from safe code: std/math (integers and f64)
and std/str (text over slice<byte>). Runs in the default safe profile."""
import importlib
import math
import os
import subprocess
import unittest

base = importlib.import_module('test-evolution')


class StdlibCore(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted
    rejected = base.Evolution.rejected

    def program(self, name):
        return self.temp / (name + '.exe' if os.name == 'nt' else name)

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=60)

    def test_integer_math(self):
        self.accepted('import "std/math.assis";\n'
                      'fn main() { print(sign(-5), sign(0), gcd(12, -18), gcd(0, 0), lcm(4, 6), pow_int(3, 4), pow_int(-1, -3), pow_int(2, -1)); }',
                      '-1 0 6 0 12 81 -1 0\n')

    def test_float_rounding_and_classification(self):
        self.accepted('import "std/math.assis";\n'
                      'fn main() {'
                      ' print(floor(-2.5) == -3.0, ceil(2.1) == 3.0, round(2.5) == 3.0, round(-2.5) == -3.0, trunc(-2.7) == -2.0);'
                      ' print(is_nan(sqrt(-1.0)), is_infinite(exp(1000.0)), is_finite(1.0), floor(1e300) == 1e300);'
                      ' print(fmin(nan(), 2.0) == 2.0, fclamp(5.0, 0.0, 1.0) == 1.0, hypot(3.0, 4.0) == 5.0); }',
                      'true true true true true\ntrue true true true\ntrue true true\n')

    def test_float_functions_match_reference(self):
        values = [0.001, 0.1, 0.5, 1.0, 1.5, 2.0, 3.0, 10.0, 123.456, 1e-300, 1e300, 7.0e15]
        checks = []
        for x in values:
            checks.append(('sqrt', x, math.sqrt(x), 0.0))
            checks.append(('ln', x, math.log(x), 1e-15))
            checks.append(('atan', x, math.atan(x), 1e-15))
            if x < 700:
                checks.append(('exp', x, math.exp(x), 1e-15))
                checks.append(('exp', -x, math.exp(-x), 1e-15))
            if x < 1e6:
                checks.append(('sin', x, math.sin(x), 1e-14))
                checks.append(('cos', x, math.cos(x), 1e-14))
        body = ''.join(f' print({name}({x!r}));' for name, x, _, _ in checks)
        file = self.source('import "std/math.assis";\nfn main() {' + body + ' }')
        result = self.invoke('run', file)
        self.assertEqual(result.returncode, 0, result.stderr)
        for (name, x, expected, tolerance), line in zip(checks, result.stdout.split()):
            got = float.fromhex(line)
            with self.subTest(function=name, x=x):
                if tolerance == 0.0:
                    self.assertEqual(got, expected)
                else:
                    self.assertLessEqual(abs(got - expected), tolerance * abs(expected) + 1e-300)

    def test_text_in_safe_code(self):
        self.accepted('import "std/str.assis";\n'
                      'fn main() {'
                      ' print(str::equals("abc", "abc"), str::equals("abc", "abd"), str::compare("abc", "abd"), str::compare("b", "ab"));'
                      ' print(str::starts_with("assis", "as"), str::ends_with("assis", "sis"), str::ends_with("a", "aa"));'
                      ' print(str::find("banana", "na"), str::find_last("banana", "na"), str::find_from("banana", "na", 3), str::count("banana", "a"));'
                      ' print(str::contains("olá mundo", "mun"), str::equals_ignore_case("AssIs", "aSSis"), str::trim("  oi \\n"), len(str::trim("   ")));'
                      ' }',
                      'true false -1 1\ntrue true false\n2 4 4 3\ntrue true oi 0\n')

    def test_split_and_named_literals(self):
        self.accepted('import "std/str.assis";\n'
                      'fn main() {'
                      ' val linha = " a ,bb,,c ";'
                      ' let c = 0;'
                      ' while (c >= 0) { val p = str::split_next(linha, ",", c); print(str::trim(str::piece(linha, p))); c = p.next; }'
                      ' print(str::count_pieces(linha, ","));'
                      ' }',
                      'a\nbb\n\nc\n4\n')

    def test_owned_string_as_slice(self):
        self.accepted('import "std/str.assis";\nimport "std/unicode.assis";\n'
                      'fn main() { let s = new unicode::String(); s.append("Assis  "); val t = str::trim(s.as_slice());'
                      ' print(len(t), str::upper(t[1]), str::is_digit(\'7\')); }',
                      '5 83 true\n')

    def test_mutable_text_is_not_a_static_literal(self):
        self.rejected('fn n(s: slice<byte>): int { return len(s); } fn main() { let t = "ab"; print(n(t)); }',
                      'não é possível usar text como slice<byte>')


    def test_fmt_shortest_and_fixed_match_python(self):
        import random
        rng = random.Random(7)
        values = [rng.uniform(-1000, 1000) for _ in range(60)]
        values += [10 ** rng.uniform(-320, 308) * rng.choice([1, -1]) for _ in range(60)]
        values += [0.1, 0.5, 1.5, 2.5, 0.125, 0.05, 99.995, 1e21, 1e-7, 5e-324, 1.7976931348623157e308]
        places = [rng.randint(0, 6) for _ in values]
        body = ''.join(f' s.clear(); fmt::append_f64(s, {v!r}); print(s); s.clear(); fmt::append_fixed(s, {v!r}, {p}); print(s);'
                       for v, p in zip(values, places))
        file = self.source('import "std/fmt.assis";\nimport "std/unicode.assis";\nfn main() { let s = new unicode::String();' + body + ' }')
        result = self.invoke('run', file)
        self.assertEqual(result.returncode, 0, result.stderr)
        lines = result.stdout.split('\n')
        for i, (v, p) in enumerate(zip(values, places)):
            shortest, fixed = lines[2 * i], lines[2 * i + 1]
            with self.subTest(value=v, places=p):
                self.assertEqual(float(shortest), v)
                digits = lambda t: len(t.lstrip('-').split('e')[0].replace('.', '').strip('0'))
                self.assertEqual(digits(shortest), digits(repr(v)))
                if abs(v) < 1e21:
                    expected = f'{v:.{p}f}'
                    if expected.startswith('-') and float(expected) == 0:
                        expected = expected[1:]
                    self.assertEqual(fixed, expected)

    def test_fmt_special_values_and_padding(self):
        self.accepted('import "std/fmt.assis";\nimport "std/math.assis";\nimport "std/unicode.assis";\n'
                      'fn main() { let s = new unicode::String();'
                      ' fmt::append_f64(s, nan()); s.append(" "); fmt::append_f64(s, infinity()); s.append(" "); fmt::append_f64(s, -infinity());'
                      ' s.append(" "); fmt::append_f64(s, 0.0); s.append(" "); fmt::append_f64(s, 100.0); s.append(" "); fmt::append_f64(s, 1e21);'
                      ' s.append(" ["); fmt::append_padded(s, 42, 5, \' \'); s.append("] ["); fmt::append_padded(s, -42, 6, \'0\'); s.append("]");'
                      ' print(s); own t = fmt::f64_text(2.0 / 3.0); print(t); }',
                      'NaN inf -inf 0 100 1e+21 [   42] [-00042]\n0.6666666666666666\n')

    def test_io_lines_arguments_and_environment(self):
        file = self.source('import "std/io.assis";\nimport "std/unicode.assis";\n'
                           'fn main() { let s = new unicode::String(); print(io::argc());'
                           ' if (io::argv(1, s)) { print("arg", s); } print(io::argv(9, s));'
                           ' print(io::env("ASSIS_IO_TESTE", s), s); print(io::env("ASSIS_IO_NAO_EXISTE", s)); print(io::env("A=B", s));'
                           ' let n = 0; while (io::read_line(s)) { n++; print(n, s); } }')
        program = self.program('io-program')
        built = self.invoke('build', file, '-o', program)
        self.assertEqual(built.returncode, 0, built.stderr)
        # Bytes, não texto: no Windows o modo texto trocaria \n por \r\n na entrada.
        run = subprocess.run([str(program), 'primeiro', 'segundo'], input=b'um\r\ndois\n\ntres', capture_output=True,
                             env={**os.environ, 'ASSIS_IO_TESTE': 'olá mundo'}, timeout=30)
        result = subprocess.CompletedProcess(run.args, run.returncode, run.stdout.decode('utf-8'), run.stderr.decode('utf-8', 'replace'))
        self.assertEqual((result.returncode, result.stdout),
                         (0, '3\narg primeiro\nfalse\ntrue olá mundo\nfalse\nfalse\n1 um\n2 dois\n3 \n4 tres\n'))
        for target in ('windows-x64', 'linux-arm64', 'macos-arm64'):
            with self.subTest(target=target):
                cross = self.invoke('build', file, '--target', target, '-o', self.temp / f'io-{target}')
                self.assertEqual(cross.returncode, 0, cross.stderr)

    def test_io_exit_code(self):
        file = self.source('import "std/io.assis";\n'
                           'fn sair(codigo: int) { print("antes"); io::exit(codigo); print("depois"); }\n'
                           'fn main() { sair(7); print("nunca"); }')
        program = self.program('exit-program')
        built = self.invoke('build', file, '-o', program)
        self.assertEqual(built.returncode, 0, built.stderr)
        result = subprocess.run([str(program)], capture_output=True, text=True, timeout=30)
        self.assertEqual((result.returncode, result.stdout), (7, 'antes\n'))
        for target in ('windows-x64', 'linux-arm64', 'macos-arm64', 'macos-x64'):
            with self.subTest(target=target):
                cross = self.invoke('build', file, '--target', target, '-o', self.temp / f'exit-{target}')
                self.assertEqual(cross.returncode, 0, cross.stderr)

    def test_system_random(self):
        file = self.source('import "std/random.assis";\n'
                           'fn main() { own a: *byte = alloc<byte>(4096); print(random::system_fill(a, 4096), random::system_fill(a, -1));'
                           ' let seen = new Array<int>(); for (i in 0..256) { seen.push(0); }'
                           ' for (i in 0..4096) { seen[int(a[i])] = seen[int(a[i])] + 1; }'
                           ' let distinct = 0; for (i in 0..256) { if (seen[i] > 0) { distinct++; } }'
                           ' print(distinct > 240, random::system_u64() != random::system_u64());'
                           ' let ok = true; for (i in 0..2000) { val r = random::system_range(-3, 4); if (r < -3 || r >= 4) { ok = false; } } print(ok); }',
                           'system-random.assis')
        program = self.program('system-random')
        built = self.invoke('build', file, '-o', program)
        self.assertEqual(built.returncode, 0, built.stderr)
        first = subprocess.run([str(program)], capture_output=True, text=True, timeout=30)
        self.assertEqual((first.returncode, first.stdout), (0, 'true false\ntrue true\ntrue\n'))
        for target in ('windows-x64', 'linux-arm64', 'macos-arm64', 'macos-x64'):
            with self.subTest(target=target):
                cross = self.invoke('build', file, '--target', target, '-o', self.temp / f'system-random-{target}')
                self.assertEqual(cross.returncode, 0, cross.stderr)

    def test_list_operations(self):
        self.accepted('import "std/list.assis";\n'
                      'fn main() { let xs = [5, 3, 9, 1, 3, 7];'
                      ' print(list::index_of(xs, 3), list::last_index_of(xs, 3), list::count(xs, 3), list::sum(xs), list::min_index(xs), list::max_index(xs));'
                      ' list::sort(xs); print(xs[0], xs[1], xs[2], xs[5], list::is_sorted(xs), list::binary_search(xs, 7), list::binary_search(xs, 4));'
                      ' list::sort_by(xs, (a, b) => a > b); print(xs[0], xs[5]);'
                      ' list::sort(xs); print(list::dedup(xs), len(xs)); list::reverse(xs); print(xs[0]);'
                      ' let vazia = new Array<int>(); list::sort(vazia); print(list::min_index(vazia), list::binary_search(vazia, 1));'
                      ' let fs = [0.5, -1.5, 2.0]; list::sort(fs); print(list::min_index(fs), list::sum_f64(fs) == 1.0); }',
                      '1 4 2 28 3 2\n1 3 3 9 true 4 -1\n9 1\n5 5\n9\n-1 -1\n0 true\n')


    def test_fs_text_files(self):
        folder = self.temp / 'fs'
        folder.mkdir(exist_ok=True)
        (folder / 'big.txt').write_text('aé✓😀' * 30001, encoding='utf-8')
        (folder / 'bad.txt').write_bytes(b'abc\xff')
        root = str(folder).replace('\\', '/')
        self.accepted('import "std/fs.assis";\nimport "std/unicode.assis";\n'
                      f'fn main() {{ val caminho = "{root}/saida.txt"; val outro = "{root}/saida2.txt";'
                      ' print(fs::write_text(caminho, "olá\\n"), fs::append_text(caminho, "mundo ✓\\n"), fs::exists(caminho));'
                      ' let s = new unicode::String(); print(fs::read_text(caminho, s), s.size()); print(s);'
                      ' print(fs::rename(caminho, outro), fs::exists(caminho), fs::remove(outro), fs::exists(outro));'
                      f' print(fs::read_text("{root}/nao-existe.txt", s), fs::error() > 0);'
                      f' print(fs::read_text("{root}/big.txt", s), s.size(), fs::read_text("{root}/bad.txt", s)); }}',
                      'true true true\ntrue 15\nolá\nmundo ✓\n\ntrue false true false\nfalse true\ntrue 300010 false\n')


    def test_fs_directories_and_binary(self):
        folder = self.temp / 'pastas'
        folder.mkdir(exist_ok=True)
        (folder / 'dados.bin').write_bytes(bytes([0, 255, 10, 13, 128]) * 20000)
        root = str(folder).replace('\\', '/')
        result = self.invoke('run', self.source('import "std/fs.assis";\nimport "std/binary.assis";\nimport "std/unicode.assis";\n'
                      f'fn main() {{ val base = "{root}/nova"; val arquivo = "{root}/nova/ação.txt";'
                      ' print(fs::make_dir(base), fs::make_dir(base), fs::is_dir(base), fs::is_file(base), fs::size(base));'
                      ' print(fs::write_text(arquivo, "olá"), fs::size(arquivo), fs::is_file(arquivo), fs::is_dir(arquivo));'
                      f' print(fs::make_dir("{root}/nova/sub"), fs::remove_dir(base));'
                      ' own pasta = fs::open_dir(base); let nome = new unicode::String(); let n = 0;'
                      ' while (pasta.next(nome)) { n++; print(nome); } print(n, pasta.next(nome));'
                      f' own nada = fs::open_dir("{root}/nao-existe"); print(nada.is_open(), nada.next(nome), fs::size("{root}/nao-existe"));'
                      f' let b = new binary::Buffer(); print(fs::read_binary("{root}/dados.bin", b), b.size(), b.get(1), b.get(99999));'
                      f' print(fs::write_binary("{root}/copia.bin", b.as_slice()), fs::size("{root}/copia.bin"));'
                      f' print(fs::remove(arquivo), fs::remove_dir("{root}/nova/sub"), fs::remove_dir(base), fs::is_dir(base)); }}', 'pastas.assis'))
        self.assertEqual(result.returncode, 0, result.stderr)
        lines = result.stdout.split('\n')
        self.assertEqual(lines[:3], ['true false true false -1', 'true 4 true false', 'true false'])
        self.assertEqual(sorted(lines[3:5]), ['ação.txt', 'sub'])
        self.assertEqual(lines[5:], ['2 false', 'false false -1', 'true 100000 255 128', 'true 100000', 'true true true false', ''])
        self.assertEqual((folder / 'copia.bin').read_bytes(), (folder / 'dados.bin').read_bytes())
        for target in ('windows-x64', 'linux-arm64', 'macos-arm64', 'macos-x64'):
            with self.subTest(target=target):
                cross = self.invoke('build', self.temp / 'pastas.assis', '--target', target, '-o', self.temp / f'pastas-{target}')
                self.assertEqual(cross.returncode, 0, cross.stderr)

    def test_list_sort_patterns(self):
        # Aleatório, crescente, decrescente, constante, "órgão" e poucos valores,
        # em tamanhos em volta do corte de inserção (16): sort e sort_by concordam.
        self.accepted('import "std/list.assis";\nfn fill(xs: Array<int>, n: int, kind: int, seed: int) {\n    let s = seed;\n    for (i in 0..n) {\n        s = (s * 6364136223846793005 + 1442695040888963407);\n        let v = (s >> 33) % 1000;\n        if (kind == 1) { v = i; }\n        if (kind == 2) { v = n - i; }\n        if (kind == 3) { v = 7; }\n        if (kind == 4) { if (i < n / 2) { v = i; } else { v = n - i; } }\n        if (kind == 5) { v = (s >> 33) % 3; }\n        xs.push(v);\n    }\n}\nfn main() {\n    let ok = true;\n    for (kind in 0..6) {\n        for (n in [0, 1, 2, 15, 16, 17, 100, 1000, 5000]) {\n            let xs = new Array<int>(); fill(xs, n, kind, n + kind);\n            let ys = new Array<int>(); fill(ys, n, kind, n + kind);\n            val a = list::sum(xs);\n            list::sort(xs);\n            if (!list::is_sorted(xs) || list::sum(xs) != a || len(xs) != n) { ok = false; print("falha sort", kind, n); }\n            list::sort_by(ys, (p, q) => p > q);\n            list::reverse(ys);\n            for (i in 0..n) { if (xs[i] != ys[i]) { ok = false; } }\n        }\n    }\n    print(ok);\n}\n', 'true\n')


if __name__ == '__main__':
    program = unittest.main(exit=False, verbosity=2)
    print(f'ASSIS stdlib core: {base.INVOCATIONS} invocações; {base.COMPILER}')
    raise SystemExit(not program.result.wasSuccessful())
