# 5. Memória: own, borrow e move

AssisScript não tem coletor de lixo e você não chama `free` em código `safe`.
Em vez disso, cada recurso na memória (struct, classe, coleção, buffer) tem
**exatamente um dono**. Quando o dono sai de escopo, o recurso é liberado.

É a mesma ideia de Rust e dos `unique_ptr` de C++, com palavras-chave
explícitas em vez de símbolos.

## A analogia do livro

Pense num livro:

- **`own`**: o livro é seu. Quando você vai embora (fim do bloco), ele é
  descartado.
- **`borrow`**: alguém lê o livro enquanto você continua dono. Várias pessoas
  podem ler ao mesmo tempo, mas ninguém escreve nele.
- **`borrow mut`**: uma pessoa pega o livro para anotar. Enquanto isso, mais
  ninguém, nem você, mexe nele.
- **`move`**: você dá o livro para outra pessoa. Ele deixa de ser seu.

## own: o dono

```assis
struct Ponto { let x: int; let y: int; }

safe fn main(): int {
    own p: Ponto = new Ponto(1, 2);
    print(p.x, p.y);
    return 0;
}
```

`new` cria o recurso e `own` guarda o dono. No `return`, `p` sai de escopo e o
`Ponto` é liberado. Isso vale para qualquer saída: `return`, `break`,
`continue` ou fim do bloco.

Em `safe`, recursos precisam de `own` ou `borrow`. Usar `let` para guardar um
`new` é erro (`safe exige own/borrow`).

## borrow: emprestar para leitura

```assis
struct Ponto { let x: int; let y: int; }

safe fn mostrar(borrow p: Ponto): void {
    print(p.x, p.y);
}

safe fn main(): int {
    own p: Ponto = new Ponto(1, 2);
    mostrar(p);
    mostrar(p);
    return 0;
}
```

`mostrar` só lê o ponto. Na chamada você passa `p` normalmente; o empréstimo
termina quando a função retorna, e `main` continua dona.

## borrow mut: emprestar para alterar

```assis
struct Ponto { let x: int; let y: int; }

safe fn mover(borrow mut p: Ponto, dx: int): void {
    p.x += dx;
}

safe fn main(): int {
    own p: Ponto = new Ponto(1, 2);
    mover(p, 10);
    print(p.x);
    return 0;
}
```

Um `borrow mut` é exclusivo: enquanto ele existe, nenhum outro empréstimo nem
o próprio dono pode usar o recurso. Isso impede que duas partes do código
alterem o mesmo dado ao mesmo tempo.

## move: transferir a posse

```assis
struct Ponto { let x: int; let y: int; }

safe fn consumir(own p: Ponto): int {
    return p.x + p.y;
}

safe fn main(): int {
    own a: Ponto = new Ponto(1, 2);
    own b: Ponto = move(a);
    print(consumir(move(b)));
    return 0;
}
```

Depois de `move(a)`, `a` não pode mais ser usado. Tentar usar dá
`uso de proprietário movido ou liberado: a`:

<!-- check: fail -->
```assis
struct Ponto { let x: int; let y: int; }

safe fn main(): int {
    own a: Ponto = new Ponto(1, 2);
    own b: Ponto = move(a);
    print(a.x);
    return 0;
}
```

## Funções que devolvem recursos

Quem cria um recurso dentro de uma função e o devolve usa `own` no retorno:

```assis
struct Ponto { let x: int; let y: int; }

safe fn origem(): own Ponto {
    return new Ponto(0, 0);
}

safe fn main(): int {
    own p: Ponto = origem();
    print(p.x);
    return 0;
}
```

## Empréstimos e blocos

Um empréstimo guardado numa variável dura até o fim do bloco. Enquanto ele
existir, o dono não pode ser movido nem alterado. Para encerrar um empréstimo
cedo, coloque-o num bloco `{ }`:

```assis
struct Ponto { let x: int; let y: int; }

safe fn main(): int {
    own p: Ponto = new Ponto(1, 2);
    {
        borrow leitura: Ponto = p;
        print(leitura.x);
    }
    own outro: Ponto = move(p);
    print(outro.y);
    return 0;
}
```

Sem o bloco, `move(p)` daria `não é possível mover/liberar proprietário com
borrow ativo`.

## O que não precisa de own/borrow

Valores simples são copiados: `int`, `f64`, `bool`, `byte`, `value struct` e
enums sem recursos. Para eles use `let`, `val` ou parâmetros comuns.

## Resumo

| Você quer... | Escreva |
|---|---|
| Criar e ser dono | `own x: Tipo = new Tipo(...);` |
| Só ler numa função | `safe fn f(borrow x: Tipo)` |
| Alterar numa função | `safe fn f(borrow mut x: Tipo)` |
| Entregar para sempre | `f(move(x))` com `safe fn f(own x: Tipo)` |
| Devolver um recurso novo | `safe fn criar(): own Tipo` |

> As palavras `own`/`borrow`/`borrow mut` em toda declaração são uma das
> partes da sintaxe em revisão; o objetivo é o compilador deduzir os casos
> óbvios. Veja [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md).

Para retornos emprestados com vida explícita (`borrow(self) Tipo`), `defer` e
memória manual, consulte [MEMORIA-OWNERSHIP.md](../MEMORIA-OWNERSHIP.md) e
[OWNERSHIP-FUNCOES.md](../OWNERSHIP-FUNCOES.md).

## Próximo passo

[Structs, enums e classes](06-tipos-compostos.md).
