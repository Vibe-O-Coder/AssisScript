# Referência rápida

Toda a sintaxe atual (3.3.0-alpha.17) em uma página. Explicações no
[guia](README.md).

## Programa

```assis
fn main() {
    print("olá");
}
```

## Valores

```assis
const MAXIMO: int = 100;

fn main() {
    let contador = 0;
    val nome = "Ana";
    contador += 1;
    val real = f64(contador) * 1.5;
    val pequeno = byte(contador);
    print(nome, contador, pequeno, real > 1.0, MAXIMO);
}
```

Tipos: `int i8 i16 i32 i64 byte u8 u16 u32 u64 f32 f64 bool text void`.

## Controle

```assis
fn main() {
    for (let i = 0; i < 3; i++) {
        if (i == 1) { continue; }
        print(i);
    }
    for (i in 0..3) { print(i); }
    for (x in [10, 20]) { print(x); }
    let n = 2;
    while (n > 0) { n--; }
    val sinal = if (n == 0) 1 else -1;            // if como valor
    match (sinal) { 1 { print("um"); } -1, -2 { print("negativo"); } _ { } }
    defer print("fim do main");                    // roda ao sair do bloco
}
```

## Funções

```assis
fn dobro(x: int): int { return x * 2; }
fn mostrar(lista: Array<int>) { print(len(lista)); }
fn limpar(lista: Array<int>) { lista.clear(); }   // empréstimo exclusivo deduzido
fn primeiro<T>(a: T, b: T): T { return a; }
unsafe fn legado(x: int): int { return x; }

fn main() {
    let lista = [1, 2];
    mostrar(lista);
    limpar(lista);
    print(dobro(2), primeiro(1, 2));
    unsafe { print(legado(3)); }
}
```

## Memória

| Forma | Significado |
|---|---|
| `let x = new T(...)` | `x` é dono (valor novo); libera no fim do bloco. Explícito: `own`. |
| `let r = x` | Empréstimo até o último uso de `r`. `borrow r: T = x` dura até o fim do bloco. |
| `let l = x;` / `fn f(x: T)` | Empréstimo para leitura. Explícito: `borrow`. |
| `fn f(x: T) { x.campo = ...; }` | Empréstimo exclusivo deduzido. Também por métodos que mudam (`push`, `clear`, `mut self`). Explícito: `mut x: T` ou `borrow mut`. |
| `move(x)` | Transfere a posse; `x` não pode mais ser usado. |
| `fn f(): T { let x = ...; return x; }` | Devolve um recurso novo. Explícito: `: own T`. |
| `try_alloc<T>(n)`, `try_new T(...)` | Alocação que devolve `null` em vez de falhar. |

## Tipos compostos

```assis
struct Pessoa { let idade: int; }
value struct Ponto { let x: int; let y: int; }
enum Forma { Circulo(int); Vazio; }

class Conta {
    private let saldo: int;
    fn init(mut self, inicial: int) { self.saldo = inicial; }
    fn consultar(self): int { return self.saldo; }
}

fn area(f: Forma): int {
    match (f) {
        Circulo(r) { return 3 * r * r; }
        Vazio { return 0; }
    }
}

fn main() {
    let p = new Pessoa(30);
    val q = new Ponto(1, 2);
    let c = new Conta(10);
    print(p.idade, q.x, c.consultar(), area(new Forma.Circulo(2)));
}
```

Herança: `class Gato extends Animal`, `super.init(...)`, `obj is Tipo`,
`obj as Tipo`, `final class`, `fn drop(mut self)`. Métodos recebem `self` (ou `mut self`).

## Coleções e texto

```assis
fn main() {
    let lista = [1, 2, 3];
    lista.push(4);
    let mapa = new HashMap<int, int>();
    mapa.set(1, 10);
    val n = len(lista);
    let s = "total: ${n}";                     // String, sem import
    s += "; dobro " + n * 2;
    let nomes: Array<String> = ["Ana", "Bia"];
    print(s, mapa.get_or(2, 0), nomes[0] == "Ana");
    write("sem quebra", "\n");
}
```

`String`: `+`, `+=`, `==`/`<`, `len(s)`, `s.contains(x)`, `s.find(x)`,
`s.copy()`; campo `own nome: String`; entra onde se espera `slice<byte>`.
Literais vizinhos se juntam (`"abc" "def"`); `b"\x89PNG"` é `slice<byte>` de
bytes crus; `fn nome(): borrow(static) slice<byte>` devolve um literal.

## Traits

```assis
trait Forma {
    fn area(self): int;
    fn nome(self): String { return "forma"; }    // método padrão
}

class Quadrado implements Forma {
    let lado: int;
    fn init(mut self, lado: int) { self.lado = lado; }
    fn area(self): int { return self.lado * self.lado; }
}

fn maior<T: Forma>(a: T, b: T): int { return a.area() + b.area(); }

fn main() {
    let formas: Array<Forma> = [];
    formas.push(new Quadrado(2));
    for (f in formas) { print(f.nome(), f.area()); }
}
```

## Mais bibliotecas

```assis
import "std/collections.assis";
import "std/hash.assis";
import "std/codec.assis";
import "std/date.assis";

fn main() {
    own nomes = new collections::StringMap<int>();
    nomes.set("ana", 30);
    own fila = new collections::Deque<int>();
    fila.push_back(1);
    own h = hash::sha256("abc");
    own hex = codec::hex_encode(h.as_slice());
    own agora = date::iso(date::now_utc());
    print(nomes.get("ana"), fila.pop_front(), hex, agora);
}
```

```assis
import "std/io.assis";
import "std/fs.assis";
import "std/fmt.assis";
import "std/list.assis";
import "std/json.assis";

fn main(): int {
    let s = new String();
    if (io::argv(1, s)) { print("arg:", s); }
    if (!fs::write_text("x.txt", "oi\n")) { return 1; }
    fs::read_text("x.txt", s);
    fs::remove("x.txt");
    let xs = [3, 1, 2];
    list::sort(xs);
    s.clear();
    fmt::append_fixed(s, 2.0 / 3.0, 2);
    own doc = json::parse("{\"n\": 5}");
    print(xs[0], s, doc.int_or(doc.get(doc.root(), "n"), 0));
    return 0;
}
```

Mais: `std/binary` (bytes), `std/path` (caminhos), `std/str` (texto sem
alocar), `std/random` (sorteio, inclusive seguro com `random::system_range`),
`std/table` (CSV), `std/math` (`sqrt`, `pow`, `PI`). `io::exit(n)` encerra
de qualquer função. Tudo explicado no [capítulo 13](13-biblioteca-padrao.md).

## Closures

```assis
fn main() {
    val k = 3;
    let vezes = (x: int) => x * k;            // captura k sozinha
    let somar = (a: int, b: int) => a + b;
    let xs = [5, 6];
    let ler = move (i: int) => xs[i];         // move: a closure vira dona de xs
    print(vezes(5), somar(2, 3), ler(1));
}
```

Com tipo no destino, os parâmetros dispensam anotação:
`map_own(xs, n => n * 2)`, `fold_borrow(xs, 0, (a, b) => a + b)`.
Corpo em bloco: `(x: int): int => { ...; return ...; }`.
Estado: `own c: closure mut(): int = move (): int => { ... };`.
Tipo: `(int, bool) -> int` é o mesmo que `closure(int, bool): int`.

## Erros

```assis
import "std/errors.assis";

fn dividir(a: int, b: int): Result<int, int> {
    if (b == 0) { return new Result<int, int>.Err(1); }
    return new Result<int, int>.Ok(a / b);
}

fn metade_da_divisao(a: int, b: int): Result<int, int> {
    val q = dividir(a, b)?;                    // Err sai da função na hora
    return new Result<int, int>.Ok(q / 2);
}

fn main() {
    match (metade_da_divisao(12, 3)) {
        Ok(v) { print(v); }
        Err(e) { print("erro", e); }
    }
}
```

Códigos do compilador: `A100` sintaxe, `A200` nomes, `A300` safe/pure,
`A400` ownership, `A500` tipos ([tabela](ERROS-COMUNS.md#codigos)).

## Módulos

```text
namespace medidas;                    // primeira linha do arquivo de biblioteca
public fn dobro(n: int): int {}       // exportado
import "medidas.assis";               // no consumidor
medidas::dobro(21)                    // uso qualificado
```

## Testes

```assis
fn test_soma(): bool { return 1 + 1 == 2; }
```

`assis test arquivo.assis` roda as funções `test_...`.

## Desempenho

`assis build` já otimiza. `--no-ssa` usa o gerador antigo (para comparar),
`--no-opt` desliga otimizações e `ASSIS_SSA_WHY=1` mostra o que ficou fora do
gerador SSA ([capítulo 11](11-ferramentas.md#desempenho)).
