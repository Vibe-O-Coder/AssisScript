# 8. Closures

Uma closure é uma função que **leva dados junto**. Funções comuns só enxergam
seus parâmetros; uma closure também enxerga as variáveis de fora que usa no
corpo.

## A forma curta

```assis
fn main() {
    val bonus = 10;
    let somar_bonus = (x: int) => x + bonus;
    print(somar_bonus(5));
}
```

Leia `(x: int) => x + bonus` como "recebe `x` e devolve `x + bonus`":

```text
let somar_bonus  =  (x: int)  =>  x + bonus;
└ 1. variável ─┘    └─ 2. ─┘      └─ 3. ──┘
```

1. **Variável.** A closure é um recurso novo, e a variável vira sua dona.
2. **Parâmetros.** Com um parâmetro só e tipo conhecido, os parênteses
   são opcionais: `x => x + 1`. Com dois ou mais: `(a, b) => a + b`.
3. **Corpo.** Uma expressão (o resultado) ou um bloco `{ ... }` com `return`.

O corpo enxerga `bonus` sem nenhuma declaração extra: a closure **captura**
o que usa.

## De onde vêm os tipos

O compilador deduz os tipos dos parâmetros e do resultado de três lugares,
nesta ordem:

1. **Do destino**, quando a closure vai direto para um parâmetro ou variável
   com tipo:

   ```assis
   fn aplicar(f: (int) -> int, x: int): int {
       return f(x);
   }

   fn main() {
       val k = 3;
       print(aplicar(x => x * k, 7));
   }
   ```

2. **Das anotações** que você escreve: `(x: int) => ...`,
   `(x: int): int => { ... }`.
3. **Do corpo-expressão**, para o tipo do resultado.

Sem nenhum desses, o compilador pede o tipo:
`let f = x => x;` dá "não foi possível deduzir o tipo de x; escreva x: Tipo".

## Corpo em bloco

Quando o corpo precisa de mais de uma linha, use `{ }` e `return`. Anote o
resultado depois dos parâmetros:

```assis
fn main() {
    let calcular = (x: int): int => {
        val dobro = x * 2;
        return dobro + 1;
    };
    print(calcular(4));
}
```

`print` e `write` também servem de corpo direto: `x => print("item", x)`.

## O que a closure captura

| O que é usado no corpo | Como é capturado |
|---|---|
| Valor simples (`int`, `bool`, `f64`...) | Copiado. Mudar a variável de fora depois não afeta a closure. |
| Recurso (`Array`, classe, texto...) | Emprestado. A closure não pode sair do escopo do dono. |
| Recurso, com `move` na frente | Movido. A closure vira dona e o nome de fora deixa de valer. |

```assis
fn main() {
    let xs = [5, 6];
    let ler = move (i: int) => xs[i];
    print(ler(1));
}
```

Depois do `move`, usar `xs` fora da closure é erro ("uso de proprietário movido ou liberado: xs").

## Com funções da biblioteca

As funções genéricas de `std/algorithms` e `std/iterators` deduzem os tipos
pela closure:

```assis
import "std/algorithms.assis";

fn main() {
    let xs = [1, 2, 3, 4];
    let pares = filter_own(xs, n => n % 2 == 0);
    let dez_vezes = map_own(pares, n => n * 10);
    print(dez_vezes[1], fold_borrow(dez_vezes, 0, (a, b) => a + b));
}
```

Algumas dessas funções pedem `fn` (função sem capturas). Uma closure que não
captura nada vira função comum automaticamente. Se ela capturar algo, o
compilador avisa: "closure curta captura k, mas o destino exige fn sem
capturas; use um tipo closure(...)".

## closure mut: closures com estado

Uma closure que altera o que capturou tem tipo `closure mut`. Mova o recurso
(uma lista ou um `own caixa: *int = alloc<int>(1)`) para dentro dela e escreva
o tipo na variável:

```assis
fn main() {
    let caixa = [0];
    own contador: closure mut(): int = move (): int => {
        caixa[0] += 1;
        return caixa[0];
    };
    print(contador(), contador());
}
```

Quem recebe uma `closure mut` como parâmetro usa `mut f: closure mut(): int`.

## Tipos de closure

| Tipo | Significado |
|---|---|
| `closure(int): int` | Recebe `int`, devolve `int`, pode capturar. |
| `closure mut(): int` | Pode alterar o que capturou. |
| `fn(int): int` | Função sem capturas. |
| `(int, bool) -> int` | Forma curta de `closure(int, bool): int`. |

O tipo é obrigatório em parâmetros de função e opcional em variáveis. Uma
função pode devolver uma closure; com `move`, ela leva junto os parâmetros
que usa:

```assis
fn duas_vezes(f: (int) -> int): (int) -> int {
    return move x => f(f(x));
}

fn main() {
    val k = 3;
    let somar_seis = duas_vezes(x => x + k);
    print(somar_seis(1));
}
```

## A forma longa

Código antigo e a biblioteca usam a forma com capturas escritas à mão. Ela
continua válida e é útil quando você quer deixar cada captura visível:

```assis
fn main() {
    val bonus = 10;
    let somar_bonus = closure [val bonus: int = bonus](x: int): int {
        return x + bonus;
    };
    print(somar_bonus(5));
}
```

| Captura | Significado |
|---|---|
| `[val n: int = expr]` | Copia um valor simples. |
| `[own r: Tipo = move(dono)]` | A closure passa a ser dona do recurso. |
| `[borrow r: Tipo = dono]` | A closure só lê o recurso. |

> Uma closure curta não captura `self`: copie o valor para uma variável
> antes. O contrato completo está em
> [CAPTURAS-E-VARIANTES-MOVE.md](../CAPTURAS-E-VARIANTES-MOVE.md).

## Próximo passo

[Erros e resultados](09-erros.md).
