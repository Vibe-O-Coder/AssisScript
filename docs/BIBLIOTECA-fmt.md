# std/fmt.assis

Formatação de números em código **safe**. Importe `import "std/fmt.assis";`.
Tudo escreve no fim de um `unicode::String` (o dono do texto) e devolve
`false` só se a memória acabar.

```assis
import "std/fmt.assis";
import "std/unicode.assis";

fn main() {
    let s = new unicode::String();
    fmt::append_f64(s, 0.1 + 0.2);       // 0.30000000000000004
    s.append(" | ");
    fmt::append_fixed(s, 3.14159, 2);    // 3.14
    s.append(" | ");
    fmt::append_padded(s, 7, 3, '0');    // 007
    print(s);
}
```

| Função | Resultado |
|---|---|
| `append_f64(out, x)` | O menor decimal que, lido de volta, dá exatamente o mesmo `f64`: `1.5`, `0.1`, `100`, `1e+21`, `-2.5e-8`, `5e-324`. Notação comum para 1e-7 <= abs(x) < 1e21, científica fora disso. `NaN`, `inf`, `-inf`, `-0`. |
| `append_fixed(out, x, casas)` | Exatamente `casas` (0 a 17) dígitos após o ponto, arredondando o valor binário exato para o mais próximo (metade vai para o par): `append_fixed(s, 0.125, 2)` dá `0.12`, `append_fixed(s, 2.5, 0)` dá `2`. |
| `append_padded(out, n, largura, preenchimento)` | Inteiro com pelo menos `largura` caracteres; com `'0'` o sinal vem antes dos zeros (`-0042`). |
| `f64_text(x)` | Novo `own unicode::String` com `append_f64(x)`. Guarde em `own`: `own t = fmt::f64_text(x);`. |

`append_f64` calcula a expansão decimal exata com inteiros grandes e confere
cada candidato com `parse::parse_f64`; custa alguns microssegundos por número.
`print(x)` com `f64` mostra o mesmo decimal de `append_f64`; use `append_fixed` para casas fixas.
