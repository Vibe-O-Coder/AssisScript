"""Control flow additions of the language review (December 2026): the `?`
operator, match on literals and `_`, `if` as an expression and general
`defer`. Runs in the default safe profile, without --legacy."""
import importlib
import subprocess
import unittest

base = importlib.import_module('test-evolution')

ERRORS = 'import "std/errors.assis";\n'
DIVIDE = ('fn dividir(a: int, b: int): Result<int, int> {\n'
          '    if (b == 0) { return new Result<int, int>.Err(1); }\n'
          '    return new Result<int, int>.Ok(a / b);\n}\n')
FIND = ('fn buscar(id: int): Option<int> {\n'
        '    if (id == 7) { return new Option<int>.Some(700); }\n'
        '    return new Option<int>.None();\n}\n')


class ControlFlow(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted
    rejected = base.Evolution.rejected

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=30)

    def built(self, text, target):
        file = self.source(text)
        binary = self.temp / ('saida-' + target)
        result = self.invoke('build', file, '--target', target, '-o', binary)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertGreater(binary.stat().st_size, 0)

    # ?
    def test_question_mark_propagates_err(self):
        program = (ERRORS + DIVIDE +
                   'fn conta(a: int, b: int, c: int): Result<int, int> {\n'
                   '    val x = dividir(a, b)?;\n'
                   '    val y = dividir(x, c)? + 1;\n'
                   '    return new Result<int, int>.Ok(y);\n}\n'
                   'fn mostrar(r: Result<int, int>) {\n'
                   '    match (r) { Ok(v) { print("ok", v); } Err(e) { print("erro", e); } }\n}\n'
                   'fn main() { mostrar(conta(100, 5, 2)); mostrar(conta(100, 0, 2)); mostrar(conta(100, 5, 0)); }\n')
        self.accepted(program, 'ok 11\nerro 1\nerro 1\n')
        for target in ['linux-arm64', 'macos-arm64']:
            self.built(program, target)

    def test_question_mark_propagates_none(self):
        self.accepted(ERRORS + FIND +
                      'fn dobro(id: int): Option<int> { return new Option<int>.Some(buscar(id)? * 2); }\n'
                      'fn main() {\n'
                      '    match (dobro(7)) { Some(v) { print(v); } None { print("nada"); } }\n'
                      '    match (dobro(3)) { Some(v) { print(v); } None { print("nada"); } }\n}\n',
                      '1400\nnada\n')

    def test_question_mark_in_conditions_returns_and_nested_calls(self):
        self.accepted(ERRORS +
                      'fn par(n: int): Result<int, int> { if (n % 2 == 0) { return new Result<int, int>.Ok(n); } return new Result<int, int>.Err(n); }\n'
                      'fn metade(n: int): Result<int, int> { return new Result<int, int>.Ok(n / 2); }\n'
                      'fn t(n: int): Result<int, int> {\n'
                      '    if (par(n)? > 2) { print("maior"); }\n'
                      '    print("valor", metade(par(n)?)?);\n'
                      '    match (par(n)? / 2) { 1 { print("um"); } _ { print("outro"); } }\n'
                      '    return metade(par(n)?);\n}\n'
                      'fn main() {\n'
                      '    match (t(4)) { Ok(v) { print("ok", v); } Err(e) { print("erro", e); } }\n'
                      '    match (t(3)) { Ok(v) { print("ok", v); } Err(e) { print("erro", e); } }\n}\n',
                      'maior\nvalor 2\noutro\nok 2\nerro 3\n')

    def test_question_mark_with_owned_result(self):
        self.accepted(ERRORS +
                      'struct Caixa { let valor: int; }\n'
                      'fn abrir(n: int): own OwnedResult<Caixa, int> {\n'
                      '    if (n < 0) { return new OwnedResult<Caixa, int>.Err(n); }\n'
                      '    return new OwnedResult<Caixa, int>.Ok(new Caixa(n));\n}\n'
                      'fn usar(n: int): own OwnedResult<Caixa, int> {\n'
                      '    val c = abrir(n)?;\n'
                      '    return new OwnedResult<Caixa, int>.Ok(new Caixa(c.valor * 2));\n}\n'
                      'fn main() {\n'
                      '    own a = usar(4);\n'
                      '    match (move(a)) { Ok(c) { print(c.valor); } Err(e) { print("erro", e); } }\n'
                      '    own b = usar(-3);\n'
                      '    match (move(b)) { Ok(c) { print(c.valor); } Err(e) { print("erro", e); } }\n}\n',
                      '8\nerro -3\n')

    def test_question_mark_errors(self):
        self.rejected(ERRORS + DIVIDE + 'fn main() { val x = dividir(1, 0)?; print(x); }',
                      'a função precisa devolver Result')
        self.rejected(ERRORS + FIND + DIVIDE +
                      'fn f(): Result<int, int> { val x = buscar(1)?; return dividir(x, 1); }\nfn main() { }',
                      'a função precisa devolver Option')
        self.rejected('fn main() { val x = 3?; }', '? exige Result ou Option')
        self.rejected(ERRORS + FIND + 'fn f(): Option<int> { while (buscar(1)? > 0) { } return buscar(2); }\nfn main() { }',
                      '? não pode ser usado aqui')
        self.rejected(ERRORS + FIND + 'fn f(): Option<int> { if (true && buscar(1)? > 0) { } return buscar(2); }\nfn main() { }',
                      '? não pode ser usado aqui')
        self.rejected(ERRORS + FIND + 'const K: int = buscar(1)?;\nfn main() { }', 'fora de uma função')

    # match
    def test_match_on_numbers_lists_ranges_and_wildcard(self):
        self.accepted('fn nome(n: int): int {\n'
                      '    match (n) {\n'
                      '        0 { return 100; }\n'
                      '        1, 2, 3 { return 200; }\n'
                      '        4..10 { return 300; }\n'
                      '        -1 { return 400; }\n'
                      '        _ { return 500; }\n    }\n}\n'
                      'fn main() { for (i in -2..12) { write(nome(i), " "); } print(""); }\n',
                      '500 400 100 200 200 200 300 300 300 300 300 300 500 500 \n')

    def test_match_on_chars_and_text(self):
        self.accepted('fn tipo(c: byte): int { match (c) { \'a\'..\'z\' { return 1; } \'0\'..\'9\' { return 2; } _ { return 0; } } }\n'
                      'fn main() {\n'
                      '    print(tipo(byte(\'q\')), tipo(byte(\'7\')), tipo(byte(\'#\')));\n'
                      '    unsafe { val cor = "verde";\n'
                      '    match (cor) { "azul" { print("a"); } "verde" { print("v"); } _ { print("?"); } } }\n}\n',
                      '1 2 0\nv\n')

    def test_match_wildcard_on_enum(self):
        program = ('enum Forma { Circulo(int); Retangulo(int, int); Vazio; }\n'
                   'fn lados(f: Forma): int { match (f) { Retangulo(a, b) { return 4; } _ { return 0; } } }\n'
                   'fn main() { print(lados(new Forma.Retangulo(2, 3)), lados(new Forma.Circulo(1)), lados(new Forma.Vazio())); }\n')
        self.accepted(program, '4 0 0\n')
        self.built(program, 'linux-arm64')

    def test_match_errors(self):
        self.rejected('fn main() { match (3) { 1 { } 1 { } } }', 'valor repetido em match')
        self.rejected('fn main() { match (3) { _ { } 1 { } } }', 'o braço _ precisa ser o último')
        self.rejected('enum E { A; B; } fn main() { match (new E.A()) { A { } 1 { } } }', 'mistura variantes')
        self.rejected('fn main() { match (3) { } }', 'match vazio')
        self.rejected('fn main() { unsafe { match ("x") { "a".."z" { } } } }', 'intervalo em match exige números')

    # if as an expression
    def test_if_expression(self):
        program = ('fn main() {\n'
                   '    val x = 7;\n'
                   '    val par = if (x % 2 == 0) 1 else 0;\n'
                   '    val faixa = if (x > 100) { 3 } else if (x > 5) { 2 } else { 1 };\n'
                   '    val metade = if (x > 0) 0.5 else 1.5;\n'
                   '    val pronto = if (faixa == 2) true else false;\n'
                   '    print(par, faixa, pronto, metade < 1.0, 10 + if (pronto) 5 else 0);\n'
                   '}\n')
        self.accepted(program, '0 2 true true 15\n')
        for target in ['linux-arm64', 'macos-arm64']:
            self.built(program, target)

    def test_if_expression_evaluates_one_side(self):
        self.accepted('fn conta(n: int): int { print("avaliou", n); return n; }\n'
                      'fn main() { val a = if (true) conta(1) else conta(2); print(a); }\n',
                      'avaliou 1\n1\n')

    def test_if_expression_errors(self):
        self.rejected('fn main() { val x = if (true) 1; }', 'exige else')
        self.rejected('fn main() { unsafe { val x = if (true) 1 else "a"; } }', 'mesmo tipo')
        self.rejected('fn main() { val x = if (1) 1 else 2; }', 'condição do if deve ser bool')

    # defer
    def test_defer_runs_at_every_exit(self):
        self.accepted(ERRORS +
                      'fn passo(n: int): Result<int, int> { if (n < 0) { return new Result<int, int>.Err(n); } return new Result<int, int>.Ok(n); }\n'
                      'fn trabalho(n: int): Result<int, int> {\n'
                      '    defer print("fim", n);\n'
                      '    defer { print("limpa"); }\n'
                      '    val v = passo(n)?;\n'
                      '    if (v == 5) { return new Result<int, int>.Ok(50); }\n'
                      '    print("meio", v);\n'
                      '    return new Result<int, int>.Ok(v + 1);\n}\n'
                      'fn mostrar(r: Result<int, int>) { match (r) { Ok(v) { print("ok", v); } Err(e) { print("erro", e); } } }\n'
                      'fn main() { defer print("tchau"); mostrar(trabalho(2)); mostrar(trabalho(-1)); mostrar(trabalho(5)); }\n',
                      'meio 2\nlimpa\nfim 2\nok 3\nlimpa\nfim -1\nerro -1\nlimpa\nfim 5\nok 50\ntchau\n')

    def test_defer_in_loops_and_return_values(self):
        self.accepted('fn laco(): int {\n'
                      '    let total = 0;\n'
                      '    for (i in 0..5) {\n'
                      '        defer total += 1;\n'
                      '        if (i == 1) { continue; }\n'
                      '        if (i == 3) { break; }\n'
                      '        total += 10;\n'
                      '    }\n'
                      '    return total;\n}\n'
                      'fn conta(): int { let n = 1; defer n = 99; return n * 2; }\n'
                      'fn main() { print(laco(), conta()); }\n',
                      '24 2\n')

    def test_defer_errors(self):
        self.rejected('fn main() { defer return; }', 'defer exige uma ação')
        self.rejected('fn main() { defer let x = 1; }', 'defer exige uma ação')
        self.rejected('fn main() { while (true) { defer { break; } } }', 'defer não pode sair do laço')


if __name__ == '__main__':
    program = unittest.main(exit=False, verbosity=2)
    print(f'ASSIS control-flow: {base.INVOCATIONS} invocações; {base.COMPILER}')
    raise SystemExit(not program.result.wasSuccessful())
