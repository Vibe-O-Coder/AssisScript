"""Readability inference (3.3 alpha.18): local types, generic arguments,
inferred safe/pure, unsafe fn and main without a return type.
Runs in the default safe profile, without --legacy."""
import importlib
import subprocess
import unittest

base = importlib.import_module('test-evolution')


class Readability(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted
    rejected = base.Evolution.rejected

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=30)

    def test_local_types_are_inferred(self):
        self.accepted('fn main(): int { let x = 2; val s = "Assis"; x += 3; print(x, s); return 0; }', '5 Assis\n')
        self.accepted('struct P { let x: int; let y: int; }'
                      'fn main(): int { own p = new P(1, 2); own xs = [10, 20, 30]; print(p.x + p.y, len(xs), xs[2]); return 0; }',
                      '3 3 30\n')
        self.rejected('fn main(): int { let n = null; return 0; }', 'inferir o tipo de null')
        self.rejected('fn main(): int { own xs = []; return 0; }', '[] vazio')
        self.rejected('fn main(): int { let x = 2; x = "a"; return 0; }', 'não é possível usar')

    def test_generic_arguments_are_inferred(self):
        self.accepted('import "std/algorithms.assis";\n'
                      'fn double(n: int): int { return n * 2; }\n'
                      'fn even(n: int): bool { return n % 2 == 0; }\n'
                      'fn add(a: int, b: int): int { return a + b; }\n'
                      'fn main(): int { own xs = [1, 2, 3, 4]; own f = filter_own(xs, even); own ys = map_own(f, double);'
                      ' print(ys[1], fold_borrow(ys, 0, add)); return 0; }', '8 12\n')
        self.rejected('fn f<T>(): int { return 0; } fn main(): int { print(f()); return 0; }', 'não foi possível deduzir T')

    def test_pure_and_safe_are_inferred(self):
        # double is inferred pure, so it is accepted where pure fn is required.
        self.accepted('fn double(v: int): int { return v * 2; }'
                      'pure fn apply(f: pure fn(int): int, v: int): int { return f(v); }'
                      'fn main(): int { print(apply(double, 21)); return 0; }', '42\n')
        self.accepted('fn fact(n: int): int { if (n < 2) { return 1; } return n * fact(n - 1); }'
                      'fn show(x: int) { print("valor", x); }'
                      'fn main(): int { show(fact(5)); return 0; }', 'valor 120\n')
        # An explicit pure contract still rejects effects.
        self.rejected('fn noisy(n: int): int { print(n); return n; } pure fn p(n: int): int { return noisy(n); }'
                      'fn main(): int { return 0; }', 'pure não permite função com efeitos')

    def test_unsafe_functions_name_the_cause(self):
        raw = 'fn raw(): int { let p: *int = alloc<int>(1); p[0] = 3; let v: int = p[0]; free(p); return v; }'
        self.rejected(raw + 'fn main(): int { print(raw()); return 0; }', 'raw não é safe; causa em')
        self.rejected(raw + 'fn middle(): int { return raw(); } fn main(): int { print(middle()); return 0; }',
                      'middle não é safe porque chama raw')
        self.accepted('unsafe ' + raw + 'fn main(): int { unsafe { print(raw()); } return 0; }', '3\n')
        self.rejected('unsafe fn main(): int { return 0; }', '--safe exige entrada')

    def test_own_and_borrow_are_inferred_for_locals(self):
        self.accepted('struct Ponto { let x: int; let y: int; }'
                      'fn main() { let p = new Ponto(10, 20); { let r = p; print(r.x, r.y); } p.x += 1;'
                      ' let d = move(p); let xs = [d.x, d.y]; print(len(xs), xs[0]); }', '10 20\n2 11\n')
        # Returning a local owner moves it.
        self.accepted('fn make(): own Array<int> { let xs = [1, 2]; return xs; } fn main() { let a = make(); print(len(a)); }', '2\n')
        self.rejected('struct P { let x: int; } fn main() { let p = new P(1); let r = p; r.x = 2; }', 'mutação exige acesso exclusivo')

    def test_parameter_and_receiver_modes_are_inferred(self):
        self.accepted('class Counter { let n: int; fn init(mut self, n: int) { self.n = n; }'
                      ' fn value(self): int { return self.n; } fn add(self, k: int) { self.n += k; } }'
                      'fn main() { let c = new Counter(1); c.add(4); print(c.value()); }', '5\n')
        self.accepted('fn total(xs: Array<int>): int { let t = 0; for (let i: int = 0; i < len(xs); i += 1) { t += xs[i]; } return t; }'
                      'fn double(xs: Array<int>) { for (let i: int = 0; i < len(xs); i += 1) { xs[i] *= 2; } }'
                      'fn main() { let xs = [1, 2, 3]; double(xs); print(total(xs)); }', '12\n')
        self.accepted('struct Report { own values: Array<int>; let total: int; }'
                      'fn inspect(r: Report): borrow Array<int> { return r.values; }'
                      'fn make(xs: Array<int>): Report { return new Report(move(xs), 0); }'
                      'fn main() { let xs = [1, 2]; let r = make(move(xs)); { let v = inspect(r); print(len(v)); } }', '2\n')
        self.rejected('fn f(a: Array<int>, b: Array<int>): borrow Array<int> { return a; } fn main() { }', 'ambíguo')

    def test_short_closures(self):
        self.accepted('fn main() { val k = 3; let f = (x: int) => x * k; print(f(5)); }', '15\n')
        self.accepted('import "std/algorithms.assis";\n'
                      'fn main() { let xs = [1, 2, 3, 4]; let ev = filter_own(xs, n => n % 2 == 0);'
                      ' let ys = map_own(ev, n => n * 10); print(ys[1], fold_borrow(ys, 0, (a, b) => a + b)); }', '40 60\n')
        self.accepted('import "std/iterators.assis";\n'
                      'fn main() { val offset = 2; print(iterators::reduce_with(new iterators::Range(0, 3, 1), 0,'
                      ' x => x + offset, x => x < 4, (sum, x) => sum + x)); }', '5\n')
        self.accepted('fn apply(borrow f: closure(int): int, v: int): int { return f(v); }'
                      'fn main() { let xs = [5, 6]; print(apply(i => xs[i] * 2, 1)); }', '12\n')
        self.accepted('fn main() { let xs = [5, 6]; let f = move (i: int) => xs[i]; print(f(0)); }', '5\n')
        self.accepted('fn each(borrow f: closure(int): void) { f(1); f(2); } fn main() { each(x => print("item", x)); }',
                      'item 1\nitem 2\n')
        self.rejected('fn main() { let f = x => x; }', 'não foi possível deduzir o tipo de x')
        self.rejected('pure fn apply(f: pure fn(int): int): int { return f(1); }'
                      'fn main() { val k = 2; print(apply(x => x + k)); }', 'destino exige fn sem capturas')

    def test_mut_parameter_and_mutating_methods(self):
        self.accepted('fn clear(list: Array<int>) { list.clear(); } fn add(mut list: Array<int>, v: int) { list.push(v); }'
                      'fn main() { let xs = [1, 2]; clear(xs); add(xs, 7); print(len(xs), xs[0]); }', '1 7\n')

    def test_inferred_borrows_end_at_last_use(self):
        self.accepted('struct P { let x: int; } fn main() { let p = new P(10); let r = p; print(r.x); p.x += 1;'
                      ' let d = move(p); print(d.x); }', '10\n11\n')
        self.rejected('struct P { let x: int; } fn main() { let p = new P(1); let r = p; p.x += 1; print(r.x); }', 'borrow ativo')
        self.rejected('struct P { let x: int; } fn main() { let p = new P(1); let r = p; let s = r; p.x = 2; print(s.x); }', 'borrow ativo')
        # Explicit borrow keeps the loan until the end of the block.
        self.rejected('struct P { let x: int; } fn main() { let p = new P(1); borrow r: P = p; print(r.x); p.x = 2; }', 'borrow ativo')
        self.accepted('fn main() { own data: *int = alloc<int>(1); data[0] = 4; let f = move (): int => data[0]; print(f()); }', '4\n')

    def test_arrow_closure_types(self):
        self.accepted('fn apply(f: (int) -> int, v: int): int { return f(v); }'
                      'fn twice(f: (int) -> int): (int) -> int { return move x => f(f(x)); }'
                      'fn main() { val k = 3; print(apply(x => x + k, 1)); let g = twice(x => x + k); print(g(1)); }', '4\n7\n')

    def test_short_examples_match_their_original_syntax(self):
        # exemplos/ use the short syntax; tests/fixtures/syntax-v1 keeps the
        # originals, which must keep compiling and printing the same output.
        for old in sorted((base.ROOT / 'tests/fixtures/syntax-v1').glob('*.assis')):
            with self.subTest(example=old.name):
                original = self.invoke('run', old, '--debug')
                self.assertEqual(original.returncode, 0, original.stderr)
                new = (base.ROOT / 'exemplos' / old.name).read_text(encoding='utf-8')
                self.accepted(new, original.stdout)

    def test_main_without_return_type(self):
        self.accepted('fn main() { print("Assis, mundo."); let x = 40; print("Resposta:", x + 2); }',
                      'Assis, mundo.\nResposta: 42\n')


    def test_legacy_callers_and_classes_keep_working(self):
        # Classes without receiver contracts stay plain pointers, and a deduced
        # borrow still accepts the unmanaged pointer of a legacy caller.
        self.accepted('class C { let v: int; fn init(x: int): void { self.v = x; } fn get(): int { return self.v; } }'
                      'fn read(c: C): int { return c.get(); }'
                      'struct P { let x: int; } fn sq(p: P): int { return p.x * p.x; }'
                      'safe fn main(): int { unsafe { let c: C = new C(5); let p: P = new P(3); print(read(c), sq(p)); free(c); free(p); } return 0; }',
                      '5 9\n')

    def test_for_in_over_ranges_and_collections(self):
        self.accepted('fn main() { for (i in 0..3) { print(i); } }', '0\n1\n2\n')
        self.accepted('fn main() { let s = 0; for (i in 1..10) { if (i == 5) { continue; } if (i == 8) { break; } s += i; } print(s); }', '23\n')
        self.accepted('fn soma(xs: Array<int>): int { let t = 0; for (x in xs) { t += x; } return t; }'
                      'fn main() { let v = [4, 5, 6]; print(soma(v)); for (x in v) { print(x); } v.push(7); print(len(v)); }',
                      '15\n4\n5\n6\n4\n')
        self.accepted('fn lista(): Array<int> { return [7, 8]; } fn main() { for (x in lista()) { print(x); } }', '7\n8\n')
        self.accepted('fn bytes_somados(s: slice<byte>): int { let t = 0; for (b in s) { t += int(b); } return t; }'
                      'fn main() { print(bytes_somados("ab")); }', '195\n')
        self.accepted('fn main() { let i = 9; for (i in 0..2) { print(i); } print(i); }', '0\n1\n9\n')
        self.accepted('fn main() { val in = 3; print(in); }', '3\n')
        self.rejected('fn main() { let xs = [1, 2]; for (x in xs) { xs.push(x); } }', 'há borrow ativo')
        self.rejected('fn main() { for (x in 0..2) { x = 5; } }', 'imutável')
        self.accepted('fn main() { let m = new HashMap<int, int>(); m.set(3, 4); for (k in m) { print(k, m.get(k)); } }', '3 4\n')
        self.rejected('fn main() { let x = 3; for (k in x) { print(k); } }', 'len recebe')

    def test_diagnostic_codes_and_hints_by_category(self):
        import json
        cases = [
            ('fn main() { val x = 1 }', 'A100', 'ponto e vírgula'),
            ('fn main() { print(nada); }', 'A200', 'grafia'),
            ('fn f(s: text): int { return len(s); } fn main() { print(f("a")); }', 'A300', 'slice<byte>'),
            ('fn main() { let xs = [1]; let r = xs; xs.push(2); print(r[0]); }', 'A400', None),
            ('fn main() { let x = 2; x = "a"; }', 'A500', 'tipos'),
        ]
        for text, code, hint in cases:
            with self.subTest(text=text):
                result = self.invoke('check', self.source(text), '--diagnostics=json')
                self.assertEqual(result.returncode, 1, result.stderr)
                diagnostic = json.loads(result.stderr)
                self.assertEqual(diagnostic['code'], code, diagnostic)
                if hint:
                    self.assertIn(hint, diagnostic['hint'], diagnostic)
                self.assertNotIn('Encerre o empréstimo', diagnostic['hint'] if code != 'A400' else '')


if __name__ == '__main__':
    program = unittest.main(exit=False, verbosity=2)
    print(f'ASSIS readability: {base.INVOCATIONS} invocações; {base.COMPILER}')
    raise SystemExit(not program.result.wasSuccessful())
