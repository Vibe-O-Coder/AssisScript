# 8. Closures

Uma closure é uma função que **leva dados junto**. Funções comuns só enxergam
seus parâmetros; uma closure também enxerga os valores que você "capturou" ao
criá-la.

## Lendo uma closure peça por peça

```assis
fn main() {
    val bonus = 10;
    let somar_bonus = closure [val bonus: int = bonus](x: int): int {
        return x + bonus;
    };
    print(somar_bonus(5));
}
```

A linha longa tem quatro partes:

```text
let somar_bonus  =  closure [val bonus: int = bonus]  (x: int): int  { return x + bonus; };
└ 1. variável ─┘    └───── 2. capturas ──────────┘  └ 3. parâmetros ┘ └──── 4. corpo ────┘
```

1. **Variável.** A closure é um recurso novo, e a variável vira sua dona. O tipo
   (`closure(int): int`, "recebe `int` e devolve `int`") vem do valor; escreva-o
   quando quiser, como em `own somar_bonus: closure(int): int = ...` (com tipo escrito, use `own`). Ele é
   obrigatório em parâmetros de função.
2. **Capturas.** Entre `[ ]` ficam os dados que a closure leva. Cada captura
   tem nome, tipo e valor inicial: `val bonus: int = bonus` copia o `bonus` de
   fora para dentro. Não há captura automática: o que não está aqui não é
   visível no corpo.
3. **Parâmetros e retorno**, como numa função comum.
4. **Corpo.** Termine a declaração com `;` depois da `}`.

Uma dica para ler melhor: quebre a linha antes do corpo, como no exemplo, e
use o snippet `closure` do VS Code, que já insere essa estrutura.

## Sem capturas

```assis
fn main() {
    let dobrar = closure [](x: int): int { return x * 2; };
    print(dobrar(21));
}
```

Se não precisa capturar nada, uma função comum costuma ser mais simples:
veja [funções como valores](04-funcoes-e-efeitos.md#funções-como-valores).

## Tipos de captura

| Captura | Significado |
|---|---|
| `[val n: int = expr]` | Copia um valor simples. Dentro da closure, `n` não muda. |
| `[own r: Tipo = move(dono)]` | A closure passa a ser dona do recurso. |
| `[borrow r: Tipo = dono]` | A closure só lê o recurso; ela não pode sair do escopo do dono. |

## Passar uma closure para uma função

```assis
fn aplicar(f: closure(int): int, x: int): int {
    return f(x);
}

fn main() {
    let triplo = closure [](x: int): int { return x * 3; };
    print(aplicar(triplo, 7));
}
```

## closure mut: closures com estado

`closure mut` pode alterar os dados dos recursos que capturou. É útil para
contadores e acumuladores:

```assis
fn main() {
    own contador: closure mut(): int = closure mut [own caixa: *int = alloc<int>(1)](): int {
        caixa[0] += 1;
        return caixa[0];
    };
    print(contador(), contador());
}
```

Quem recebe uma `closure mut` como parâmetro usa `borrow mut f: closure mut(): int`.

> A sintaxe de closures é a principal candidata a simplificação (tipo
> repetido dos dois lados, capturas com tipo explícito). Veja
> [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md). O contrato completo está em
> [CAPTURAS-E-VARIANTES-MOVE.md](../CAPTURAS-E-VARIANTES-MOVE.md).

## Próximo passo

[Erros e resultados](09-erros.md).
