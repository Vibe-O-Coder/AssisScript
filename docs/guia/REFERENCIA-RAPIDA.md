# Referência rápida

Toda a sintaxe atual (3.3.0-alpha.17) em uma página. Explicações no
[guia](README.md).

## Programa

```assis
safe fn main(): int {
    print("olá");
    return 0;
}
```

## Valores

```assis
const MAXIMO: int = 100;

safe fn main(): int {
    let contador: int = 0;
    val nome: text = "Ana";
    contador += 1;
    val real: f64 = f64(contador) * 1.5;
    val pequeno: byte = byte(contador);
    print(nome, contador, pequeno, real > 1.0, MAXIMO);
    return 0;
}
```

Tipos: `int i8 i16 i32 i64 byte u8 u16 u32 u64 f32 f64 bool text void`.

## Controle

```assis
safe fn main(): int {
    for (let i: int = 0; i < 3; i++) {
        if (i == 1) { continue; }
        print(i);
    }
    let n: int = 2;
    while (n > 0) { n--; }
    return 0;
}
```

## Funções

```assis
pure fn dobro(x: int): int { return x * 2; }
safe fn mostrar(borrow lista: Array<int>): void { print(len(lista)); }
safe fn limpar(borrow mut lista: Array<int>): void { lista.clear(); }
pure fn primeiro<T>(a: T, b: T): T { return a; }
fn legado(x: int): int { return x; }

safe fn main(): int {
    own lista: Array<int> = [1, 2];
    mostrar(lista);
    limpar(lista);
    print(dobro(2), primeiro::<int>(1, 2));
    unsafe { print(legado(3)); }
    return 0;
}
```

## Memória

| Forma | Significado |
|---|---|
| `own x: T = new T(...)` | `x` é dono; libera no fim do bloco. |
| `borrow x: T` | Leitura emprestada. |
| `borrow mut x: T` | Alteração exclusiva emprestada. |
| `move(x)` | Transfere a posse; `x` não pode mais ser usado. |
| `fn f(): own T` | Devolve um recurso novo. |
| `try_alloc<T>(n)`, `try_new T(...)` | Alocação que devolve `null` em vez de falhar. |

## Tipos compostos

```assis
struct Pessoa { let idade: int; }
value struct Ponto { let x: int; let y: int; }
enum Forma { Circulo(int); Vazio; }

class Conta {
    private let saldo: int;
    fn init(borrow mut self, inicial: int): void { self.saldo = inicial; }
    fn consultar(borrow self): int { return self.saldo; }
}

pure fn area(f: Forma): int {
    match (f) {
        Circulo(r) { return 3 * r * r; }
        Vazio { return 0; }
    }
}

safe fn main(): int {
    own p: Pessoa = new Pessoa(30);
    val q: Ponto = new Ponto(1, 2);
    own c: Conta = new Conta(10);
    print(p.idade, q.x, c.consultar(), area(new Forma.Circulo(2)));
    return 0;
}
```

Herança: `class Gato extends Animal`, `super.init(...)`, `obj is Tipo`,
`obj as Tipo`, `final class`, `fn drop(borrow mut self): void`.

## Coleções e texto

```assis
import "std/unicode.assis";

safe fn main(): int {
    own lista: Array<int> = [1, 2, 3];
    lista.push(4);
    own mapa: HashMap<int, int> = new HashMap<int, int>();
    mapa.set(1, 10);
    own s: unicode::String = new unicode::String();
    assert(s.append("total: "));
    s.append_int(len(lista));
    print(s, mapa.get_or(2, 0));
    write("sem quebra", "\n");
    return 0;
}
```

## Closures

```assis
safe fn main(): int {
    val k: int = 3;
    own vezes: closure(int): int = closure [val k: int = k](x: int): int {
        return x * k;
    };
    print(vezes(5));
    return 0;
}
```

## Erros

```assis
import "std/errors.assis";

pure fn dividir(a: int, b: int): Result<int, int> {
    if (b == 0) { return new Result<int, int>.Err(1); }
    return new Result<int, int>.Ok(a / b);
}

safe fn main(): int {
    match (dividir(6, 3)) {
        Ok(v) { print(v); }
        Err(e) { print("erro", e); }
    }
    return 0;
}
```

## Módulos

```text
namespace medidas;                    // primeira linha do arquivo de biblioteca
public pure fn dobro(n: int): int {}  // exportado
import "medidas.assis";               // no consumidor
medidas::dobro(21)                    // uso qualificado
```

## Testes

```assis
safe fn test_soma(): bool { return 1 + 1 == 2; }
```

`assis test arquivo.assis` roda as funções `test_...`.
