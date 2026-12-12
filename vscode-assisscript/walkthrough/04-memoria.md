# Donos, empréstimos e move

Não há coletor de lixo. Cada recurso tem **um dono** e é liberado quando o dono
sai do bloco. Na maior parte do código o compilador deduz quem é dono e quem só
pegou emprestado; as palavras abaixo deixam isso explícito.

| Palavra | Pense em um livro |
|---|---|
| `own` | O livro é seu. |
| `borrow` | Alguém lê o livro; você continua dono. |
| `borrow mut` | Alguém anota no livro; ninguém mais mexe enquanto isso. |
| `move` | Você dá o livro; ele deixa de ser seu. |

```assis
struct Ponto { let x: int; let y: int; }

fn mostrar(p: Ponto) { print(p.x, p.y); }

fn main() {
    let p = new Ponto(1, 2);
    mostrar(p);
}
```

Mais no capítulo 5 do guia.
