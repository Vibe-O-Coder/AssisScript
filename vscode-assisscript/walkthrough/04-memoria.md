# own, borrow e move

Não há coletor de lixo. Cada recurso tem **um dono** e é liberado quando o dono
sai do bloco.

| Palavra | Pense em um livro |
|---|---|
| `own` | O livro é seu. |
| `borrow` | Alguém lê o livro; você continua dono. |
| `borrow mut` | Alguém anota no livro; ninguém mais mexe enquanto isso. |
| `move` | Você dá o livro; ele deixa de ser seu. |

```assis
struct Ponto { let x: int; let y: int; }

safe fn mostrar(borrow p: Ponto): void { print(p.x, p.y); }

safe fn main(): int {
    own p: Ponto = new Ponto(1, 2);
    mostrar(p);
    return 0;
}
```

Mais no capítulo 5 do guia.
