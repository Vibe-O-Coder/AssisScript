# std/io.assis

Entrada do programa em código **safe**. Importe `import "std/io.assis";`.
Os textos chegam num `unicode::String` do chamador, que é limpo antes.

```assis
import "std/io.assis";
import "std/unicode.assis";

fn main() {
    let linha = new unicode::String();
    let n = 0;
    while (io::read_line(linha)) {
        n++;
        print(n, linha);
    }
    if (io::argv(1, linha)) { print("primeiro argumento:", linha); }
    if (io::env("HOME", linha)) { print("HOME =", linha); }
}
```

| Função | Resultado |
|---|---|
| `read_line(out)` | Próxima linha de stdin, sem `\n` nem o `\r` de `\r\n`. `false` no fim da entrada (sem bytes) ou em erro. Lê um byte por chamada ao sistema; para muitas linhas use `cli::Stdin`. |
| `argc()` | Quantidade de argumentos, contando o programa (índice 0). |
| `argv(i, out)` | Argumento `i` em `out`; `false` se não existe. |
| `env(nome, out)` | Variável de ambiente em `out`; `false` se não existe ou se o nome tem `=` ou byte zero. Linux e Windows (UTF-8). No macOS ainda devolve sempre `false`. |

Para terminar com um código de saída, use `fn main(): int` e `return codigo;`.
