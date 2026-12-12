# 8. Closures

Uma closure é uma função que **leva dados junto**. Funções comuns só enxergam
seus parâmetros; uma closure também enxerga os valores que você "capturou" ao
criá-la.

## Lendo uma closure peça por peça

```assis
safe fn main(): int {
    val bonus: int = 10;
    own somar_bonus: closure(int): int = closure [val bonus: int = bonus](x: int): int {
        return x + bonus;
    };
    print(somar_bonus(5));
    return 0;
}
```

A linha longa tem quatro partes:

```text
own somar_bonus: closure(int): int  =  closure [val bonus: int = bonus]  (x: int): int  { return x + bonus; };
└────── 1. variável e tipo ──────┘     └───── 2. capturas ──────────┘  └ 3. parâmetros ┘ └──── 4. corpo ────┘
```

1. **Variável e tipo.** `closure(int): int` é "uma closure que recebe `int` e
   devolve `int`". Closures são recursos, por isso a variável é `own`.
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
safe fn main(): int {
    own dobrar: closure(int): int = closure [](x: int): int { return x * 2; };
    print(dobrar(21));
    return 0;
}
```

Se não precisa capturar nada, uma função `pure` comum costuma ser mais simples:
veja [funções como valores](04-funcoes-e-efeitos.md#funções-como-valores).

## Tipos de captura

| Captura | Significado |
|---|---|
| `[val n: int = expr]` | Copia um valor simples. Dentro da closure, `n` não muda. |
| `[own r: Tipo = move(dono)]` | A closure passa a ser dona do recurso. |
| `[borrow r: Tipo = dono]` | A closure só lê o recurso; ela não pode sair do escopo do dono. |

## Passar uma closure para uma função

```assis
safe fn aplicar(borrow f: closure(int): int, x: int): int {
    return f(x);
}

safe fn main(): int {
    own triplo: closure(int): int = closure [](x: int): int { return x * 3; };
    print(aplicar(triplo, 7));
    return 0;
}
```

## closure mut: closures com estado

`closure mut` pode alterar os dados dos recursos que capturou. É útil para
contadores e acumuladores:

```assis
safe fn main(): int {
    own contador: closure mut(): int = closure mut [own caixa: *int = alloc<int>(1)](): int {
        caixa[0] += 1;
        return caixa[0];
    };
    print(contador(), contador());
    return 0;
}
```

Quem recebe uma `closure mut` como parâmetro usa `borrow mut f: closure mut(): int`.

> A sintaxe de closures é a principal candidata a simplificação (tipo
> repetido dos dois lados, capturas com tipo explícito). Veja
> [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md). O contrato completo está em
> [CAPTURAS-E-VARIANTES-MOVE.md](../CAPTURAS-E-VARIANTES-MOVE.md).

## Próximo passo

[Erros e resultados](09-erros.md).
