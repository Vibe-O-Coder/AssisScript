# 3. Controle de fluxo

## if / else

```assis
safe fn main(): int {
    val nota: int = 7;
    if (nota >= 9) {
        print("ótimo");
    } else if (nota >= 6) {
        print("aprovado");
    } else {
        print("reprovado");
    }
    return 0;
}
```

Parênteses na condição e chaves no corpo são obrigatórios, mesmo para uma linha.

## while

Repete enquanto a condição for verdadeira:

```assis
safe fn main(): int {
    let n: int = 3;
    while (n > 0) {
        print("faltam", n);
        n--;
    }
    return 0;
}
```

## for

O `for` tem três partes, como em C: início, condição e passo.

```assis
safe fn main(): int {
    for (let i: int = 0; i < 5; i++) {
        if (i == 1) { continue; }
        if (i == 4) { break; }
        print("volta", i);
    }
    return 0;
}
```

- `continue` pula para a próxima volta.
- `break` sai do laço.
- `i++`, `i--`, `++i` e `--i` são **instruções**, não expressões: `print(i++)`
  é recusado. Escreva `i++;` numa linha própria (ou no passo do `for`).
- Operadores compostos: `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=`.

## Operadores

| Tipo | Operadores |
|---|---|
| Aritméticos | `+ - * / %` |
| Comparação | `== != < <= > >=` |
| Lógicos | `&& \|\| !` |
| Bits | `& \| ^ ~ << >>` |

## match

`match` escolhe um caminho para cada variante de um `enum`. Ele aparece no
[capítulo 6](06-tipos-compostos.md#enum-e-match), junto com os enums.

## Próximo passo

[Funções e efeitos](04-funcoes-e-efeitos.md).
