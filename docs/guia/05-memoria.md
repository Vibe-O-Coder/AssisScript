# 5. Memória: donos, empréstimos e move

AssisScript não tem coletor de lixo e você não chama `free` em código seguro.
Em vez disso, cada recurso na memória (struct, classe, coleção, buffer) tem
**exatamente um dono**. Quando o dono sai de escopo, o recurso é liberado.

É a mesma ideia de Rust e dos `unique_ptr` de C++. A diferença é que, na
maior parte do código, você não escreve nada: o compilador deduz quem é dono e
quem só pegou emprestado. As palavras `own`, `borrow` e `move` existem para os
casos em que você quer (ou precisa) deixar isso explícito.

## A analogia do livro

Pense num livro:

- **Dono** (`own`): o livro é seu. Quando você vai embora (fim do bloco), ele
  é descartado.
- **Empréstimo** (`borrow`): alguém lê o livro enquanto você continua dono.
  Várias pessoas podem ler ao mesmo tempo, mas ninguém escreve nele.
- **Empréstimo para alterar** (`borrow mut`): uma pessoa pega o livro para
  anotar. Enquanto isso, mais ninguém, nem você, mexe nele.
- **Entregar** (`move`): você dá o livro para outra pessoa. Ele deixa de ser seu.

## O dono

```assis
struct Ponto { let x: int; let y: int; }

fn main() {
    let p = new Ponto(1, 2);
    print(p.x, p.y);
}
```

`let p = new Ponto(...)` cria o recurso, e `p` vira o dono porque o valor é
novo (vem de `new`, de uma lista `[...]`, de uma alocação, de uma função que
devolve um recurso novo ou de `move(...)`). No fim de `main`, `p` sai de escopo
e o `Ponto` é liberado. Isso vale para qualquer saída: `return`, `break`,
`continue` ou fim do bloco.

A forma explícita, equivalente, é `own p = new Ponto(1, 2);`.

## Emprestar para leitura

```assis
struct Ponto { let x: int; let y: int; }

fn mostrar(p: Ponto) {
    print(p.x, p.y);
}

fn main() {
    let p = new Ponto(1, 2);
    mostrar(p);
    mostrar(p);
}
```

Um parâmetro de recurso sem nada escrito é um **empréstimo**: `mostrar` só lê
o ponto, e `main` continua dona. O mesmo vale para variáveis: `let leitura = p;`
empresta `p` em vez de copiá-lo ou roubá-lo.

A forma explícita é `fn mostrar(borrow p: Ponto)`.

## Emprestar para alterar

```assis
struct Ponto { let x: int; let y: int; }

fn mover(p: Ponto, dx: int) {
    p.x += dx;
}

fn main() {
    let p = new Ponto(1, 2);
    mover(p, 10);
    print(p.x);
}
```

Como o corpo de `mover` altera `p.x`, o compilador deduz que o empréstimo é
exclusivo (`borrow mut`): enquanto ele existe, nenhum outro empréstimo nem o
próprio dono pode usar o recurso. Isso impede que duas partes do código alterem
o mesmo dado ao mesmo tempo.

O mesmo vale quando a alteração acontece por um método que muda o recurso
(`lista.push(...)`, `lista.clear()`, ou um método `mut self` de uma classe).
Para deixar isso visível na assinatura, escreva `mut` antes do nome:
`fn limpar(mut lista: Array<int>)`, que é o mesmo que `borrow mut lista`.

## Entregar: move

```assis
struct Ponto { let x: int; let y: int; }

fn guardar(p: Ponto): Ponto {
    return p;
}

fn main() {
    let a = new Ponto(1, 2);
    let b = guardar(move(a));
    print(b.x);
}
```

`move(a)` entrega o recurso. Depois disso, `a` não pode mais ser usado. Como
`guardar` devolve o parâmetro pelo nome, o compilador deduz que ela recebe a
posse (`own`). Uma função que fica com o recurso sem devolvê-lo declara isso:
`fn consumir(own p: Ponto)`.

Usar `a` depois do `move` dá `uso de proprietário movido ou liberado: a`:

<!-- check: fail -->
```assis
struct Ponto { let x: int; let y: int; }

fn main() {
    let a = new Ponto(1, 2);
    let b = move(a);
    print(a.x);
}
```

## Funções que devolvem recursos

```assis
struct Ponto { let x: int; let y: int; }

fn origem(): Ponto {
    let p = new Ponto(0, 0);
    return p;
}

fn main() {
    let p = origem();
    print(p.x);
}
```

`return p` com um dono local entrega o recurso sozinho; não precisa de `move`.
O retorno é deduzido como novo (`own`). Se a função devolver algo que pertence
a um parâmetro, o retorno é deduzido como empréstimo desse parâmetro.

## Até quando dura um empréstimo

Um empréstimo criado com `let` (`let leitura = p;`) dura até o **último uso**
da variável. Depois disso, o dono pode ser alterado ou movido de novo:

```assis
struct Ponto { let x: int; let y: int; }

fn main() {
    let p = new Ponto(1, 2);
    let leitura = p;
    print(leitura.x);       // último uso de leitura
    let outro = move(p);    // permitido: o empréstimo já acabou
    print(outro.y);
}
```

Se `leitura` fosse usada depois do `move`, o compilador recusaria com
`não é possível mover/liberar proprietário com borrow ativo`. O mesmo vale para
closures guardadas com `let f = x => ...`, que emprestam o que capturam.

Um empréstimo escrito com tipo (`borrow leitura: Ponto = p;`) dura até o fim do
bloco, como nas versões anteriores. Para encerrá-lo antes, coloque-o num bloco
`{ }`:

```assis
struct Ponto { let x: int; let y: int; }

fn main() {
    let p = new Ponto(1, 2);
    {
        borrow leitura: Ponto = p;
        print(leitura.x);
    }
    let outro = move(p);
    print(outro.y);
}
```

## O que não precisa de nada disso

Valores simples são copiados: `int`, `f64`, `bool`, `byte`, `value struct` e
enums sem recursos.

## Resumo

| Você quer... | Escreva | Forma explícita |
|---|---|---|
| Criar e ser dono | `let x = new Tipo(...);` | `own x = ...` |
| Emprestar para ler | `let l = x;` / `fn f(x: Tipo)` | `borrow` |
| Alterar numa função | `fn f(x: Tipo) { x.campo = ...; }` | `mut x: Tipo` ou `borrow mut` |
| Entregar | `f(move(x))` | `fn f(own x: Tipo)` se `f` não devolve `x` |
| Devolver um recurso novo | `fn criar(): Tipo { let x = ...; return x; }` | `: own Tipo` |

Para retornos emprestados com vida explícita (`borrow(self) Tipo`), `defer` e
memória manual, consulte [MEMORIA-OWNERSHIP.md](../MEMORIA-OWNERSHIP.md) e
[OWNERSHIP-FUNCOES.md](../OWNERSHIP-FUNCOES.md).

## Próximo passo

[Structs, enums e classes](06-tipos-compostos.md).
