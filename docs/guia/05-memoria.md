# 5. Memória: own, borrow e move

AssisScript não tem coletor de lixo e você não chama `free` em código seguro.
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

fn main() {
    own p = new Ponto(1, 2);
    print(p.x, p.y);
}
```

`new` cria o recurso e `own` guarda o dono. No `return`, `p` sai de escopo e o
`Ponto` é liberado. Isso vale para qualquer saída: `return`, `break`,
`continue` ou fim do bloco.

Recursos precisam de `own` ou `borrow`. Usar `let` para guardar um `new` é
erro (`safe exige own/borrow`); a correção rápida do VS Code troca `let` por `own`.

## borrow: emprestar para leitura

```assis
struct Ponto { let x: int; let y: int; }

fn mostrar(borrow p: Ponto) {
    print(p.x, p.y);
}

fn main() {
    own p = new Ponto(1, 2);
    mostrar(p);
    mostrar(p);
}
```

`mostrar` só lê o ponto. Na chamada você passa `p` normalmente; o empréstimo
termina quando a função retorna, e `main` continua dona.

## borrow mut: emprestar para alterar

```assis
struct Ponto { let x: int; let y: int; }

fn mover(borrow mut p: Ponto, dx: int) {
    p.x += dx;
}

fn main() {
    own p = new Ponto(1, 2);
    mover(p, 10);
    print(p.x);
}
```

Um `borrow mut` é exclusivo: enquanto ele existe, nenhum outro empréstimo nem
o próprio dono pode usar o recurso. Isso impede que duas partes do código
alterem o mesmo dado ao mesmo tempo.

## move: transferir a posse

```assis
struct Ponto { let x: int; let y: int; }

fn consumir(own p: Ponto): int {
    return p.x + p.y;
}

fn main() {
    own a = new Ponto(1, 2);
    own b = move(a);
    print(consumir(move(b)));
}
```

Depois de `move(a)`, `a` não pode mais ser usado. Tentar usar dá
`uso de proprietário movido ou liberado: a`:

<!-- check: fail -->
```assis
struct Ponto { let x: int; let y: int; }

fn main() {
    own a: Ponto = new Ponto(1, 2);
    own b: Ponto = move(a);
    print(a.x);
}
```

## Funções que devolvem recursos

Quem cria um recurso dentro de uma função e o devolve usa `own` no retorno:

```assis
struct Ponto { let x: int; let y: int; }

fn origem(): own Ponto {
    return new Ponto(0, 0);
}

fn main() {
    own p = origem();
    print(p.x);
}
```

## Empréstimos e blocos

Um empréstimo guardado numa variável dura até o fim do bloco. Enquanto ele
existir, o dono não pode ser movido nem alterado. Para encerrar um empréstimo
cedo, coloque-o num bloco `{ }`:

```assis
struct Ponto { let x: int; let y: int; }

fn main() {
    own p = new Ponto(1, 2);
    {
        borrow leitura = p;
        print(leitura.x);
    }
    own outro = move(p);
    print(outro.y);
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
| Criar e ser dono | `own x = new Tipo(...);` |
| Só ler numa função | `fn f(borrow x: Tipo)` |
| Alterar numa função | `fn f(borrow mut x: Tipo)` |
| Entregar para sempre | `f(move(x))` com `fn f(own x: Tipo)` |
| Devolver um recurso novo | `fn criar(): own Tipo` |

> As palavras `own`/`borrow`/`borrow mut` em toda declaração são uma das
> partes da sintaxe em revisão; o objetivo é o compilador deduzir os casos
> óbvios. Veja [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md).

Para retornos emprestados com vida explícita (`borrow(self) Tipo`), `defer` e
memória manual, consulte [MEMORIA-OWNERSHIP.md](../MEMORIA-OWNERSHIP.md) e
[OWNERSHIP-FUNCOES.md](../OWNERSHIP-FUNCOES.md).

## Próximo passo

[Structs, enums e classes](06-tipos-compostos.md).
