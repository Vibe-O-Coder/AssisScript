# safe, pure e unsafe

O compilador descobre sozinho o que cada função faz:

| Nível | A função... |
|---|---|
| `pure` | Só calcula: não imprime, não lê arquivos, não aloca memória. |
| `safe` | Tem efeitos verificados (print, arquivos, memória com dono). |
| `unsafe` | Faz operações manuais; só pode ser chamada dentro de `unsafe { }`. |

Escrever `pure fn` ou `safe fn` transforma o nível numa promessa que o
compilador cobra. Código de baixo nível é declarado com `unsafe fn`.

```assis
fn dobro(x: int): int { return x * 2; }

fn main() {
    print(dobro(21));
}
```

Ao ler `pure fn`, você já sabe que a função não imprime nem altera nada, e o
compilador garante que continue assim.
Mais no capítulo 4 do guia.
