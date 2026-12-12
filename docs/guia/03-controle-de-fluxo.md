# 3. Controle de fluxo

## if / else

```assis
fn main() {
    val nota = 7;
    if (nota >= 9) {
        print("ótimo");
    } else if (nota >= 6) {
        print("aprovado");
    } else {
        print("reprovado");
    }
}
```

Parênteses na condição e chaves no corpo são obrigatórios, mesmo para uma linha.

## while

Repete enquanto a condição for verdadeira:

```assis
fn main() {
    let n = 3;
    while (n > 0) {
        print("faltam", n);
        n--;
    }
}
```

## for

O `for` tem três partes, como em C: início, condição e passo.

```assis
fn main() {
    for (let i = 0; i < 5; i++) {
        if (i == 1) { continue; }
        if (i == 4) { break; }
        print("volta", i);
    }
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
