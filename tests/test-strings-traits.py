"""String in the prelude (+, +=, comparisons, "${...}", Array<String>, fields)
and traits (implements, default methods, <T: Trait> bounds, Array<Trait>,
generic traits such as Comparavel<T>).
Runs in the default safe profile, also under --debug (leak check)."""
import importlib
import subprocess
import unittest

base = importlib.import_module('test-evolution')


class StringsTraits(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted
    rejected = base.Evolution.rejected

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=60)

    def both(self, text, stdout):
        """Accepted normally and under --debug, which reports leaks and double frees."""
        self.accepted(text, stdout)
        path = self.source(text)
        result = self.invoke('run', path, '--debug')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, stdout)

    def test_hashmap_with_string_keys(self):
        # HashMap<String, V> guarda uma cópia de cada chave: escalar vira
        # collections::StringMap<V>, valor com dono vira owned::OwnedStringMap<V>.
        self.both('trait Forma { fn area(self): f64; }\n'
                  'class Quadrado implements Forma { let l: f64; fn init(mut self, l: f64) { self.l = l; } fn area(self): f64 { return self.l * self.l; } }\n'
                  'fn contar(borrow texto: slice<byte>): HashMap<String, int> {\n'
                  '    let m = new HashMap<String, int>(); let inicio = 0;\n'
                  '    for (i in 0..len(texto) + 1) { if (i == len(texto) || texto[i] == \' \') {\n'
                  '        if (i > inicio) { val p = slice_of(texto, inicio, i - inicio); m.set(p, m.get_or(p, 0) + 1); } inicio = i + 1; } }\n'
                  '    return m;\n'
                  '}\n'
                  'fn main() {\n'
                  '    own m = contar("o rato roeu a roupa do rei de roma o rato");\n'
                  '    let chave: String = "ra" + "to";\n'
                  '    print(len(m), m.get(chave), m.get_or("gato", 0), m.has("rei"), m.remove("rei"), m.has("rei"), len(m));\n'
                  '    let nomes = new HashMap<String, String>();\n'
                  '    nomes.set("ana", "Ana Lima"); nomes.set("bia", "Beatriz"); nomes.set("ana", "Ana " + "Souza");\n'
                  '    print(len(nomes), nomes.get("ana"), nomes.has("bia"));\n'
                  '    print(nomes.remove("ana"));\n'
                  '    print(len(nomes), nomes.key_at(0), nomes.value_at(0));\n'
                  '    let formas = new HashMap<String, Forma>(); formas.set("q", new Quadrado(3.0));\n'
                  '    print(formas.get("q").area());\n'
                  '}\n',
                  '9 2 0 true true false 8\n2 Ana Souza true\ntrue\n1 bia Beatriz\n9\n')

    def test_hashmap_iteration_in_safe(self):
        # keys()/values() devolvem own Array; for (k in mapa) percorre uma
        # cópia das chaves, então o corpo pode alterar o mapa.
        self.both('safe fn soma(borrow m: HashMap<int, int>): int {\n'
                  '    let total = 0;\n'
                  '    for (k in m) { total += k * m.get(k); }\n'
                  '    for (v in m.values()) { total += v; }\n'
                  '    return total;\n'
                  '}\n'
                  'fn main() {\n'
                  '    let m = new HashMap<int, int>();\n'
                  '    m.set(2, 3); m.set(5, 7); m.set(-4, 10);\n'
                  '    print(soma(m));\n'
                  '    own ks: Array<int> = m.keys();\n'
                  '    let soma_chaves = 0;\n'
                  '    for (k in ks) { soma_chaves += k; }\n'
                  '    print(soma_chaves, len(ks));\n'
                  '    for (k in m.keys()) { if (k > 0) { m.remove(k); } }\n'
                  '    print(len(m), m.get(-4));\n'
                  '    let r = 0;\n'
                  '    while (r < 3000) { for (k in m) { m.set(k, m.get(k) + 1); } r += 1; }\n'
                  '    print(m.get(-4));\n'
                  '}\n', '21\n3 3\n1 10\n3010\n')
        self.rejected('fn main() { let m = new HashMap<int, int>(); m.set(1, 2); print(len(m.keys())); }',
                      'resultado own de keys() exige vínculo own local')
        self.rejected('fn main() { let m = new HashMap<int, int>(); let ks: Array<int> = m.values(); }',
                      'resultado own de values() exige vínculo own local')

    def test_print_f64_shortest_decimal(self):
        self.both('fn main() {\n'
                  '    print(1.5, 0.1 + 0.2, 1e300, 2.0 / 3.0, 3.0, 5e-324, -0.0);\n'
                  '    let x: f32 = f32(0.1); print(x);\n'
                  '    val z = 0.0; print(z / z, 1.0 / z, -1.0 / z);\n'
                  '    write(2.5, " ", 1e21); print("");\n'
                  '}\n',
                  '1.5 0.30000000000000004 1e+300 0.6666666666666666 3 5e-324 -0\n0.10000000149011612\nNaN inf -inf\n2.5 1e+21\n')

    def test_concat_interpolation_and_append(self):
        self.both('fn main() {\n'
                  '    val nome = "Ana" + " " + "Silva";\n'
                  '    val idade = 30;\n'
                  '    print("${nome} tem ${idade} anos; dobro ${idade * 2}; ok ${idade > 18}");\n'
                  '    let s = new String();\n'
                  '    for (i in 0..3) { s += "${i},"; }\n'
                  '    s += 9;\n'
                  '    print(s, len(s), s + "!" + 1 + true);\n'
                  '    print("a ${"b${1}"} c \\${literal} $ sozinho");\n'
                  '}\n',
                  'Ana Silva tem 30 anos; dobro 60; ok true\n0,1,2,9 7 0,1,2,9!1true\na b1 c ${literal} $ sozinho\n')

    def test_comparisons_and_methods(self):
        self.both('fn main() {\n'
                  '    val a = "abc" + "";\n'
                  '    val b: String = "abd";\n'
                  '    print(a == "abc", a != "abc", a < b, b > a, "abc" == a, a <= "abc", a >= "abd");\n'
                  '    print(a.contains("bc"), a.starts_with("ab"), a.ends_with("bc"), a.find("c"), a.is_empty());\n'
                  '    val c = a.copy();\n'
                  '    print(c, c.equals(a), c.compare("abb"));\n'
                  '}\n',
                  'true false true true true true false\ntrue true true 2 false\nabc true 1\n')

    def test_functions_fields_and_owned_parameters(self):
        self.both('struct Pessoa { own nome: String; let idade: int; }\n'
                  'fn rotulo(p: Pessoa): String { return p.nome + " (" + p.idade + ")"; }\n'
                  'fn tamanho(s: slice<byte>): int { return len(s); }\n'
                  'fn consome(own s: String): int { return len(s); }\n'
                  'fn saudar(nome: String): String { return "Olá, ${nome}!"; }\n'
                  'fn main() {\n'
                  '    let p = new Pessoa("Ana", 30);\n'
                  '    p.nome += " Silva";\n'
                  '    print(rotulo(p), tamanho(p.nome), tamanho("x${1}"), consome("abc${2}"));\n'
                  '    print(saudar(p.nome));\n'
                  '    p.nome = "Bia";\n'
                  '    print(p.nome);\n'
                  '}\n',
                  'Ana Silva (30) 9 2 4\nOlá, Ana Silva!\nBia\n')

    def test_array_of_strings(self):
        self.both('fn juntar(xs: Array<String>, sep: slice<byte>): String {\n'
                  '    let out = new String();\n'
                  '    for (i in 0..len(xs)) { if (i > 0) { out += sep; } out += xs[i]; }\n'
                  '    return out;\n'
                  '}\n'
                  'fn criar(): Array<String> { let r: Array<String> = ["x"]; r.push("y"); return r; }\n'
                  'class Turma { own nomes: Array<String>; fn init(mut self) { self.nomes = ["Ana", "Bia"]; } }\n'
                  'fn main() {\n'
                  '    let t = new Turma();\n'
                  '    t.nomes.push("Caio" + "!");\n'
                  '    print(juntar(t.nomes, ", "), len(t.nomes));\n'
                  '    for (nome in t.nomes) { print("- ${nome}"); }\n'
                  '    val c = criar();\n'
                  '    print(juntar(c, "+"), c[1] == "y");\n'
                  '}\n',
                  'Ana, Bia, Caio! 3\n- Ana\n- Bia\n- Caio!\nx+y true\n')

    def test_string_needs_no_import_and_legacy_string_still_wins(self):
        self.accepted('fn main() { let s = new String(); s += "ok"; print(s); }', 'ok\n')
        self.accepted('import "std/unicode.assis";\n'
                      'fn main() { let s = new unicode::String(); s.push("a"); val t: String = s.copy(); print(t == "a"); }',
                      'true\n')

    def test_rejections(self):
        self.rejected('fn main() { let i = 0; while ("${i}" != "3") { i++; } }', 'condição de um laço')
        self.rejected('fn main() { val ok = true; if (ok && "${1}" == "1") { print(1); } }', 'lado direito de &&')
        self.rejected('fn main() { print("abc ${ x"); }', 'interpolação ${ sem }')
        self.rejected('fn main() { print("abc ${}"); }', 'interpolação ${} vazia')
        self.rejected('fn f(): int { return 1; } fn main() { print("a${f}"); }', 'texto com + ou')

    def test_traits_dynamic_and_static(self):
        self.both('trait Forma {\n'
                  '    fn area(self): int;\n'
                  '    fn nome(self): String;\n'
                  '    fn descrever(self): String { return "${self.nome()} com área ${self.area()}"; }\n'
                  '}\n'
                  'class Quadrado implements Forma {\n'
                  '    let lado: int;\n'
                  '    fn init(mut self, lado: int) { self.lado = lado; }\n'
                  '    fn area(self): int { return self.lado * self.lado; }\n'
                  '    fn nome(self): String { return "quadrado"; }\n'
                  '}\n'
                  'class Circulo implements Forma {\n'
                  '    let raio: int;\n'
                  '    fn init(mut self, raio: int) { self.raio = raio; }\n'
                  '    fn area(self): int { return 3 * self.raio * self.raio; }\n'
                  '    fn nome(self): String { return "círculo"; }\n'
                  '    fn descrever(self): String { return "círculo de raio ${self.raio}"; }\n'
                  '}\n'
                  'fn total(formas: Array<Forma>): int { let soma = 0; for (f in formas) { soma += f.area(); } return soma; }\n'
                  'fn maior<T: Forma>(a: T, b: T): int { if (a.area() > b.area()) { return a.area(); } return b.area(); }\n'
                  'fn main() {\n'
                  '    let formas: Array<Forma> = [];\n'
                  '    formas.push(new Quadrado(2));\n'
                  '    formas.push(new Circulo(1));\n'
                  '    for (f in formas) { print(f.descrever()); }\n'
                  '    val q3 = new Quadrado(3); val q4 = new Quadrado(4);\n'
                  '    print(total(formas), maior(q3, q4));\n'
                  '    val f: Forma = new Quadrado(5);\n'
                  '    print(f.area(), f is Quadrado, f is Circulo);\n'
                  '}\n',
                  'quadrado com área 4\ncírculo de raio 1\n7 16\n25 true false\n')

    def test_trait_mut_self_params_and_owned_fields(self):
        self.both('trait Figura {\n'
                  '    fn area(self): int;\n'
                  '    fn escalar(mut self, fator: int);\n'
                  '    fn rotulo(self, prefixo: slice<byte>): String { return prefixo + ": " + self.area(); }\n'
                  '}\n'
                  'class Ret implements Figura {\n'
                  '    let w: int; let h: int;\n'
                  '    fn init(mut self, w: int, h: int) { self.w = w; self.h = h; }\n'
                  '    fn area(self): int { return self.w * self.h; }\n'
                  '    fn escalar(mut self, fator: int) { self.w *= fator; self.h *= fator; }\n'
                  '}\n'
                  'class Cena {\n'
                  '    own figuras: Array<Figura>;\n'
                  '    fn init(mut self) { self.figuras = []; }\n'
                  '    fn adicionar(mut self, own f: Figura) { self.figuras.push(move(f)); }\n'
                  '}\n'
                  'fn main() {\n'
                  '    let cena = new Cena();\n'
                  '    cena.adicionar(new Ret(2, 3));\n'
                  '    let r: Figura = new Ret(1, 1);\n'
                  '    r.escalar(4);\n'
                  '    print(r.rotulo("r"));\n'
                  '    cena.adicionar(move(r));\n'
                  '    for (f in cena.figuras) { print(f.rotulo("fig")); }\n'
                  '}\n',
                  'r: 16\nfig: 6\nfig: 16\n')

    GENERIC = ('trait Comparavel<T> {\n'
               '    fn compare(self, other: T): int;\n'
               '    fn maior_que(self, other: T): bool { return self.compare(other) > 0; }\n'
               '}\n')

    def test_generic_traits(self):
        # Cada uso Comparavel<X> vira um trait concreto; <T: Comparavel<T>>
        # confere na instanciação que a classe implementa Comparavel<ela mesma>.
        self.both(self.GENERIC +
                  'trait Par<A, B> { fn primeiro(self): A; fn segundo(self): B; }\n'
                  'class Ponto implements Comparavel<Ponto> { let x: int; fn init(mut self, x: int) { self.x = x; }\n'
                  '    fn compare(self, other: Ponto): int { return self.x - other.x; } }\n'
                  'class Nota implements Comparavel<int> { let v: int; fn init(mut self, v: int) { self.v = v; }\n'
                  '    fn compare(self, other: int): int { return self.v - other; } }\n'
                  'class Peso implements Comparavel<int>, Par<int, String> { let kg: int; fn init(mut self, kg: int) { self.kg = kg; }\n'
                  '    fn compare(self, other: int): int { return 2 * self.kg - other; }\n'
                  '    fn primeiro(self): int { return self.kg; } fn segundo(self): String { return "peso ${self.kg}"; } }\n'
                  'fn maior<T: Comparavel<T>>(a: T, b: T): int { if (a.compare(b) >= 0) { return 1; } return 2; }\n'
                  'fn acima(c: Comparavel<int>, limite: int): bool { return c.maior_que(limite); }\n'
                  'fn mostrar(p: Par<int, String>) { print(p.primeiro()); print(p.segundo()); }\n'
                  'fn main() {\n'
                  '    val p = new Ponto(3); val q = new Ponto(7);\n'
                  '    print(maior(p, q)); print(maior(q, p)); print(p.maior_que(q));\n'
                  '    val n = new Nota(9); print(acima(n, 5)); print(acima(n, 12));\n'
                  '    val lista: Array<Comparavel<int>> = [new Nota(5), new Peso(5)];\n'
                  '    for (c in lista) { print(c.compare(4)); }\n'
                  '    val w = new Peso(2); mostrar(w);\n'
                  '}\n',
                  '2\n1\nfalse\ntrue\nfalse\n1\n6\n2\npeso 2\n')

    def test_generic_traits_across_modules(self):
        # A instância mora no módulo do template; argumentos privados do
        # módulo que usa continuam válidos ali.
        self.source('namespace ordem;\npublic ' + self.GENERIC +
                    'public fn maior<T: Comparavel<T>>(a: T, b: T): int { if (a.compare(b) >= 0) { return 1; } return 2; }\n',
                    'ordem.assis')
        self.source('namespace app;\nimport "ordem.assis";\n'
                    'class Ponto implements ordem::Comparavel<Ponto> { let x: int; fn init(mut self, x: int) { self.x = x; }\n'
                    '    fn compare(self, other: Ponto): int { return self.x - other.x; } }\n'
                    'class Nota implements ordem::Comparavel<int> { let v: int; fn init(mut self, v: int) { self.v = v; }\n'
                    '    fn compare(self, other: int): int { return self.v - other; } }\n'
                    'public fn rodar() {\n'
                    '    val a = new Ponto(1); val b = new Ponto(2); print(ordem::maior(a, b));\n'
                    '    val c: ordem::Comparavel<int> = new Nota(3); print(c.compare(1)); print(c.maior_que(5));\n'
                    '}\n', 'app.assis')
        self.accepted('import "app.assis";\nfn main() { app::rodar(); }\n', '2\n2\nfalse\n')

    def test_generic_trait_rejections(self):
        nota = 'class Nota implements Comparavel<int> { let v: int; fn init(mut self, v: int) { self.v = v; }\n'
        self.rejected(self.GENERIC + nota + '    fn compare(self, other: int): int { return self.v - other; } }\n'
                      'fn maior<T: Comparavel<T>>(a: T, b: T): int { return a.compare(b); }\n'
                      'fn main() { val a = new Nota(1); val b = new Nota(2); print(maior(a, b)); }\n',
                      'maior exige T: Comparavel<Nota>, mas Nota não implementa Comparavel<Nota>')
        self.rejected(self.GENERIC + nota + '    fn compare(self, other: bool): int { return self.v; } }\nfn main() {}\n',
                      'parâmetro other de compare deve ser int como em Comparavel<int>')
        self.rejected(self.GENERIC + nota + '}\nfn main() {}\n', 'Nota não implementa Comparavel<int>.compare')
        self.rejected(self.GENERIC + 'class A implements Comparavel<int, int> { fn init(self) {} }\nfn main() {}\n',
                      'Comparavel espera 1 argumento(s) de tipo')
        self.rejected(self.GENERIC + 'class A implements Comparavel { fn init(self) {} }\nfn main() {}\n',
                      'trait genérico Comparavel exige argumentos de tipo')

    def test_generic_classes_implement_traits(self):
        # Caixa<int>, Caixa<f64> e Caixa<bool> implementam Forma e
        # Comparavel<int>; despacho por Array<Forma>, bounds e métodos padrão.
        self.both('trait Forma {\n    fn area(self): int;\n    fn nome(self): String { return "forma"; }\n    fn crescer(mut self, n: int);\n}\ntrait Comparavel<T> { fn compare(self, other: T): int; }\nclass Quadrado implements Forma {\n    let l: int;\n    fn init(mut self, l: int) { self.l = l; }\n    fn area(self): int { return self.l * self.l; }\n    fn nome(self): String { return "quadrado"; }\n    fn crescer(mut self, n: int) { self.l += n; }\n}\nclass Caixa<T> implements Forma, Comparavel<int> {\n    let v: T; let lado: int;\n    fn init(mut self, v: T, lado: int) { self.v = v; self.lado = lado; }\n    fn area(self): int { return self.lado * 2; }\n    fn crescer(mut self, n: int) { self.lado += n; }\n    fn compare(self, other: int): int { return self.lado - other; }\n    fn valor(self): T { return self.v; }\n}\nfn total(formas: Array<Forma>): int {\n    let t = 0;\n    for (f in formas) { t += f.area(); }\n    return t;\n}\nfn maior<T: Forma>(a: T, b: T): int { if (a.area() > b.area()) { return a.area(); } return b.area(); }\nfn comparar<T: Comparavel<int>>(x: T, y: int): int { return x.compare(y); }\nfn main() {\n    val formas: Array<Forma> = [];\n    formas.push(new Quadrado(3));\n    formas.push(new Caixa<int>(7, 5));\n    formas.push(new Caixa<f64>(1.5, 10));\n    print(total(formas));\n    for (f in formas) { print(f.nome()); }\n    print(total(formas));\n    val a = new Caixa<bool>(true, 4);\n    val b = new Caixa<bool>(false, 6);\n    a.crescer(10);\n    print(maior(a, b), comparar(a, 1), a.valor(), a.nome());\n}\n', '39\nquadrado\nforma\nforma\n39\n28 13 true forma\n')
        # Só uma classe genérica implementa, nunca instanciada ou instanciada uma vez.
        self.both('trait K { fn v(self): int; }\n'
                  'class G<T> implements K { let x: T; let n: int; fn init(mut self, x: T, n: int) { self.x = x; self.n = n; } fn v(self): int { return self.n; } }\n'
                  'fn ler(k: K): int { return k.v(); }\n'
                  'fn main() { val a = new G<int>(1, 40); val b = new G<f64>(0.5, 2); print(ler(a) + ler(b)); }\n', '42\n')
        self.both('trait K { fn v(self): int; }\n'
                  'class G<T> implements K { let n: int; fn init(mut self) { self.n = 1; } fn v(self): int { return self.n; } }\n'
                  'fn ler(k: K): int { return k.v(); }\n'
                  'fn main() { print(1); }\n', '1\n')
        self.rejected('trait K { fn v(self): int; }\nclass G<T> implements K { let x: T; fn init(mut self, x: T) { self.x = x; } }\nfn main() { print(1); }',
                      'G não implementa K.v')
        self.rejected('trait K { fn v(self): int; }\nclass G<T> implements K { let x: T; fn init(mut self, x: T) { self.x = x; } fn v(self): bool { return true; } }\n'
                      'fn main() { val g = new G<int>(1); print(g.v()); }', 'v deve retornar int como em K')
        self.rejected('trait Comparavel<T> { fn compare(self, other: T): int; }\n'
                      'class G<T> implements Comparavel<T> { let x: T; fn init(mut self, x: T) { self.x = x; } fn compare(self, other: T): int { return 0; } }\n'
                      'fn main() { print(1); }', 'ainda não implementa Comparavel<T> com o próprio parâmetro T')

    def test_generic_traits_use_other_generic_traits(self):
        # Comparavel<T> dentro de Ordem<T> e do próprio Comparavel<T>; um
        # parâmetro trait genérico depois de outro (b: Comparavel<int>) não é bound.
        self.both('trait Comparavel<T> {\n    fn compare(self, other: T): int;\n    fn igual(self, outro: Comparavel<T>, x: T): bool { return self.compare(x) == outro.compare(x); }\n}\ntrait Ordem<T> {\n    fn chave(self): int;\n    fn antes(self, outro: Comparavel<T>, x: T): bool { return outro.compare(x) > self.chave(); }\n}\nclass Nota implements Comparavel<int>, Ordem<int> {\n    let v: int;\n    fn init(mut self, v: int) { self.v = v; }\n    fn compare(self, other: int): int { return self.v - other; }\n    fn chave(self): int { return 0; }\n}\nfn diferenca(x: int, c: Comparavel<int>): int { return c.compare(x); }\nfn main() {\n    val n = new Nota(5);\n    val m = new Nota(5);\n    print(n.antes(n, 3), n.antes(n, 9), n.igual(m, 1), diferenca(2, n));\n}\n', 'true false true 3\n')

    def test_trait_rejections(self):
        self.rejected('trait N { fn nome(self): String; }\nclass A implements N { fn init(self) {} }\nfn main() {}', 'A não implementa N.nome')
        self.rejected('trait N { fn nome(self): String; }\nclass A implements N { fn init(self) {} fn nome(self): int { return 1; } }\nfn main() {}', 'nome deve retornar String como em N')
        self.rejected('trait N { fn f(self, x: int); }\nclass A implements N { fn init(self) {} fn f(self, x: bool) {} }\nfn main() {}', 'parâmetro x de f deve ser int')
        self.rejected('trait N { fn nome(self): String; }\nclass B { fn init(self) {} }\n'
                      'fn mostrar<T: N>(x: T) { print(x.nome()); }\nfn main() { val b = new B(); mostrar(b); }', 'mostrar exige T: N, mas B não implementa N')
        self.rejected('trait M { fn v(self): int; }\nstruct S implements M { let v: int; }\nfn main() {}', 'struct não tem métodos')
        self.rejected('class C implements Nada { fn init(self) {} }\nfn main() {}', 'trait desconhecido: Nada')
        self.rejected('class X { fn init(self) {} }\nclass C implements X { fn init(self) {} }\nfn main() {}', 'X não é um trait')
        self.rejected('trait K { fn inc(self); }\nclass A implements K { let n: int; fn init(self) {} fn inc(mut self) { self.n += 1; } }\nfn main() {}', 'escreva mut self no trait')
        self.rejected('trait K { fn a(self): int; }\nclass A { fn init(self) {} }\nfn main() { val k: K = new A(); }', 'não é possível usar A como K')
        self.rejected('trait K { fn a(self): int; }\nfn usar(k: K): int { return k.a(); }\nfn main() {}', 'nenhuma class implementa K')
        self.rejected('trait K { fn a(self): int; }\nclass A implements K { fn init(self) {} fn a(self): int { return 1; } }\n'
                      'fn usar(k: K): int { return k.b(); }\nfn main() {}', 'K não declara o método b')


if __name__ == '__main__':
    unittest.main()
