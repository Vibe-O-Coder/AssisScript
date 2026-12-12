# 4. Funções e efeitos

## Declarar uma função

```assis
pure fn dobro(x: int): int {
    return x * 2;
}

safe fn somar(a: int, b: int): int {
    return a + b;
}

safe fn main(): int {
    print(dobro(21), somar(1, 2));
    return 0;
}
```

A forma geral é `modificador fn nome(parametro: Tipo, ...): TipoDeRetorno { ... }`.
Funções que não devolvem nada usam `: void` e `return;` (ou só terminam).

## safe, pure e unsafe: o que a função pode fazer

Cada função declara o tipo de **efeito** que pode ter. O compilador verifica
essa promessa.

| Modificador | Pode | Não pode | Uso típico |
|---|---|---|---|
| `pure fn` | Calcular com os parâmetros | Imprimir, ler arquivos, alocar memória, usar ponteiros | Cálculos, regras de negócio, funções matemáticas |
| `safe fn` | Imprimir, ler/escrever arquivos, alocar, tudo que o compilador consegue verificar | Chamar código sem garantias fora de `unsafe { }` | O programa em geral, incluindo `main` |
| `fn` (sem modificador) | Tudo, sem verificação de memória | — | Código legado e integração com C |

Por que isso existe? Uma função `pure` sempre devolve o mesmo resultado para os
mesmos argumentos, então é fácil de testar e o compilador pode otimizá-la. Uma
função `safe` não corrompe memória. Assim, ao ler `pure fn calcular_imposto`,
você já sabe que ela não imprime nem altera nada.

`pure` chamando `print` é erro:

<!-- check: fail -->
```assis
pure fn errado(x: int): int {
    print(x);
    return x;
}
```

O compilador responde `efeito não permitido em pure: print`.

### unsafe: a fronteira explícita

Uma função sem modificador (código legado) só pode ser chamada a partir de
`safe` dentro de um bloco `unsafe { }`. O bloco marca, de forma visível, o
ponto em que as garantias dependem de você:

```assis
fn legado(x: int): int { return x + 1; }

safe fn main(): int {
    unsafe {
        print(legado(41));
    }
    return 0;
}
```

`unsafe` não desliga a checagem de tipos, privacidade nem `pure`; ele só
permite chamar operações legadas. Mantenha esses blocos pequenos.

## Parâmetros com dono ou emprestados

Em funções `safe`, parâmetros que apontam para dados na memória (structs,
classes, coleções, fatias) precisam dizer se a função **pega emprestado** ou
**recebe a posse**:

```assis
safe fn soma(borrow numeros: Array<int>): int {
    let total: int = 0;
    for (let i: int = 0; i < len(numeros); i++) { total += numeros[i]; }
    return total;
}

safe fn saudar(borrow nome: slice<byte>): void {
    print("Olá,", nome);
}

safe fn main(): int {
    own lista: Array<int> = [1, 2, 3];
    print(soma(lista));
    saudar("Hugo");
    return 0;
}
```

Números e `bool` não precisam disso. O [capítulo 5](05-memoria.md) explica
`own`, `borrow` e `move` em detalhes.

> Texto como parâmetro em `safe` usa `borrow nome: slice<byte>`; um literal
> `"Hugo"` é aceito ali automaticamente. Esta é uma das partes da sintaxe em
> revisão (veja [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md)).

## Funções como valores

Funções podem ser guardadas em variáveis e passadas como argumento. O tipo
repete o efeito: `pure fn(int): int` é "uma função pura que recebe `int` e
devolve `int`".

```assis
pure fn dobro(x: int): int { return x * 2; }
pure fn aplicar(f: pure fn(int): int, x: int): int { return f(x); }

safe fn main(): int {
    val f: pure fn(int): int = dobro;
    print(aplicar(f, 5));
    return 0;
}
```

Funções globais não guardam estado. Para uma função que leva dados junto,
use uma [closure](08-closures.md).

## Generics

Uma função genérica funciona para vários tipos. O parâmetro de tipo fica entre
`< >` depois do nome. Na chamada, informe o tipo com `::<Tipo>`:

```assis
pure fn primeiro<T>(a: T, b: T): T { return a; }

safe fn main(): int {
    print(primeiro::<int>(3, 7));
    return 0;
}
```

O compilador gera uma versão especializada para cada tipo usado, sem custo em
tempo de execução. Detalhes em [GENERICS.md](../GENERICS.md).

## Recursão

Funções podem chamar a si mesmas. Em `pure`, a recursão de cauda é otimizada
para um laço no modo otimizado.

```assis
pure fn fatorial(n: int): int {
    if (n < 2) { return 1; }
    return n * fatorial(n - 1);
}
```

## Próximo passo

[Memória: own, borrow e move](05-memoria.md).
