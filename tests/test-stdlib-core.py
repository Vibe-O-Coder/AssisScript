"""Core standard library usable from safe code: std/math (integers and f64)
and std/str (text over slice<byte>). Runs in the default safe profile."""
import importlib
import math
import subprocess
import unittest

base = importlib.import_module('test-evolution')


class StdlibCore(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted
    rejected = base.Evolution.rejected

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


if __name__ == '__main__':
    program = unittest.main(exit=False, verbosity=2)
    print(f'ASSIS stdlib core: {base.INVOCATIONS} invocações; {base.COMPILER}')
    raise SystemExit(not program.result.wasSuccessful())
