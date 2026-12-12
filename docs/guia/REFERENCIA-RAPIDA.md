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
    let n = 2;
    while (n > 0) { n--; }
}
```

## Funções

```assis
fn dobro(x: int): int { return x * 2; }
fn mostrar(lista: Array<int>) { print(len(lista)); }
fn limpar(borrow mut lista: Array<int>) { lista.clear(); }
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
| `let l = x;` / `fn f(x: T)` | Empréstimo para leitura. Explícito: `borrow`. |
| `fn f(x: T) { x.campo = ...; }` | Empréstimo exclusivo deduzido. Explícito: `borrow mut` (obrigatório se só chama métodos). |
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
import "std/unicode.assis";

fn main() {
    let lista = [1, 2, 3];
    lista.push(4);
    let mapa = new HashMap<int, int>();
    mapa.set(1, 10);
    let s = new unicode::String();
    assert(s.append("total: "));
    s.append_int(len(lista));
    print(s, mapa.get_or(2, 0));
    write("sem quebra", "\n");
}
```

## Closures

```assis
fn main() {
    val k = 3;
    own vezes: closure(int): int = closure [val k: int = k](x: int): int {
        return x * k;
    };
    print(vezes(5));
}
```

## Erros

```assis
import "std/errors.assis";

fn dividir(a: int, b: int): Result<int, int> {
    if (b == 0) { return new Result<int, int>.Err(1); }
    return new Result<int, int>.Ok(a / b);
}

fn main() {
    match (dividir(6, 3)) {
        Ok(v) { print(v); }
        Err(e) { print("erro", e); }
    }
}
```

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
