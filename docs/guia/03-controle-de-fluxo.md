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

## if como valor

`if` também pode **produzir um valor**. Assim não é preciso declarar uma
variável vazia e preenchê-la em cada lado:

```assis
fn main() {
    val idade = 20;
    val preco = if (idade < 12) 10 else 25;
    val faixa = if (idade < 12) { 1 } else if (idade < 60) { 2 } else { 3 };
    print(preco, faixa);
    print(if (idade >= 18) "adulto" else "menor");
}
```

- O `else` é obrigatório: o valor precisa existir nos dois casos.
- Os dois lados têm o mesmo tipo: número, `bool` ou `text`. Para objetos e
  outros recursos, use o `if` comum com instruções.
- Só o lado escolhido é calculado.
- As chaves são opcionais e, quando aparecem, envolvem só o valor.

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

## for (x in ...)

Para percorrer um intervalo ou uma coleção, sem contador manual:

```assis
fn main() {
    for (i in 0..3) {
        print("volta", i);       // 0, 1, 2: o fim não entra
    }
    let notas = [7, 9, 10];
    let total = 0;
    for (nota in notas) {
        total += nota;
    }
    print(total);
}
```

- `a..b` vai de `a` até `b - 1`. `a` e `b` são avaliados uma vez.
- Funciona com `Array<T>`, `slice<byte>` e, em `unsafe`, com `text` (bytes).
- A variável do laço é nova a cada volta e não pode ser reatribuída.
- A coleção fica emprestada durante o laço: `notas.push(...)` dentro dele é
  recusado, para o laço não crescer para sempre.
- Com `HashMap`, `for (chave in mapa)` percorre as chaves, em ordem não
  especificada. O laço usa uma cópia delas, então o corpo pode alterar o mapa
  (capítulo 7).

## Operadores

| Tipo | Operadores |
|---|---|
| Aritméticos | `+ - * / %` |
| Comparação | `== != < <= > >=` |
| Lógicos | `&& \|\| !` |
| Bits | `& \| ^ ~ << >>` |

## match

`match` escolhe um caminho pelo valor. Cada braço é um valor, uma lista de
valores ou um intervalo, seguido do bloco que roda:

```assis
fn dia(n: int) {
    match (n) {
        1, 7 { print("fim de semana"); }
        2..7 { print("dia útil"); }
        _ { print("inválido"); }
    }
}

fn main() {
    dia(1);
    dia(3);
    dia(9);
    val letra = 'q';
    match (letra) {
        'a', 'e', 'i', 'o', 'u' { print("vogal"); }
        'a'..'z' { print("consoante"); }
        _ { print("outro"); }
    }
}
```

- Funciona com `int`, `byte` (e caracteres como `'a'`), `bool` e `text`.
- `a..b` vai de `a` até `b - 1`, como no `for`.
- Os braços são testados de cima para baixo; o primeiro que combinar roda.
- `_` pega todo o resto e precisa ser o último braço. Sem `_`, um valor que
  não combina com nenhum braço simplesmente não roda nada.
- Repetir o mesmo valor em dois braços é erro.

Com um `enum`, `match` tem um braço para cada variante e recebe os dados dela.
Isso aparece no [capítulo 6](06-tipos-compostos.md#enum-e-match); lá `_`
também serve para "todas as outras variantes".

## defer

`defer` guarda uma ação para quando o bloco terminar, seja pelo fim, por um
`return`, `break`, `continue` ou por um `?` que devolve um erro
([capítulo 9](09-erros.md#o-operador-)). É o jeito simples de não esquecer a
limpeza em nenhum caminho:

```assis
fn processar(n: int): int {
    print("abrindo");
    defer print("fechando");
    if (n < 0) { return 0; }
    print("trabalhando", n);
    return n * 2;
}

fn main() {
    print(processar(5));
    print(processar(-1));
}
```

- Vários `defer` rodam do último para o primeiro.
- O valor de `return` é calculado **antes** do `defer` rodar.
- Para mais de uma instrução, use um bloco: `defer { print("a"); print("b"); }`.
- A ação não pode declarar variáveis nem sair do bloco (`return`, `break`,
  `continue` ou `?` dentro do `defer` são recusados).
- Dentro de um laço, o `defer` roda ao fim de cada volta.
- `defer free(x);` continua valendo no código manual (`unsafe`).

## Próximo passo

[Funções e efeitos](04-funcoes-e-efeitos.md).
