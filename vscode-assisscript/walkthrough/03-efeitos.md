# safe, pure e unsafe

Toda função diz o que pode fazer, e o compilador confere:

| Modificador | Pode | Não pode |
|---|---|---|
| `pure fn` | Calcular | Imprimir, ler arquivos, alocar memória |
| `safe fn` | Efeitos verificados (print, arquivos, memória) | Chamar código legado fora de `unsafe { }` |
| `fn` | Tudo, sem verificação | — |

```assis
pure fn dobro(x: int): int { return x * 2; }

safe fn main(): int {
    print(dobro(21));
    return 0;
}
```

Ao ler `pure fn`, você já sabe que a função não imprime nem altera nada.
Mais no capítulo 4 do guia.
