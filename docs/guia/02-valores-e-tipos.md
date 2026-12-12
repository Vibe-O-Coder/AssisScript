# 2. Valores e tipos

## Três formas de dar nome a um valor

```assis
const LIMITE: int = 10;

fn main() {
    let pontos = 0;
    pontos += 5;
    val nome = "Miyabi";
    print(nome, pontos, LIMITE);
}
```

| Palavra | Pode mudar? | Quando usar |
|---|---|---|
| `let` | Sim | Contadores, acumuladores, qualquer coisa que muda. |
| `val` | Não | Valores calculados que não devem mudar depois. Prefira `val` sempre que possível. |
| `const` | Não, e é calculada na compilação | Números, `bool` e textos fixos, como limites e configurações. |

O tipo vem do valor inicial: em `let pontos = 0;`, `pontos` é `int`. Quando
quiser deixar o tipo visível, ou o valor inicial não deixar claro, escreva-o
depois do nome: `let pontos: int = 0;`. Constantes (`const`) sempre levam tipo.

Uma `const` pode ficar no topo do arquivo (visível em todo ele) ou dentro de um
bloco (visível dali até o fim do bloco). Use `public const` para exportá-la de
um módulo ([capítulo 10](10-modulos-e-pacotes.md)).

## Tipos básicos

| Tipo | O que guarda |
|---|---|
| `int` (ou `i64`) | Inteiro com sinal de 64 bits. |
| `i8`, `i16`, `i32` | Inteiros com sinal menores. |
| `byte` (ou `u8`), `u16`, `u32`, `u64` | Inteiros sem sinal. |
| `f32`, `f64` | Números reais (ponto flutuante IEEE). |
| `bool` | `true` ou `false`. |
| `text` | Texto UTF-8 fixo, como `"olá"`. |
| `void` | "Nada": usado só como retorno de funções que não devolvem valor. |

Aqui os tipos estão escritos para ficarem visíveis; o compilador chegaria às
mesmas conclusões sem eles.

```assis
fn main() {
    val preco: f64 = 19.90;
    val ativo: bool = true;
    val letra: byte = 'A';
    val grande: int = 1_000_000;
    val mascara: int = 0xFF;
    print(ativo, letra, grande, mascara, preco > 10.0);
}
```

- `'A'` é um **byte** (o número 65), não um texto. Caracteres com acento
  ocupam mais de um byte e precisam ser texto: `"é"`.
- `_` pode separar dígitos: `1_000_000`. Prefixos `0x` e `0b` funcionam.

## Conversões são sempre explícitas

O compilador nunca converte números sozinho. Use o nome do tipo como função:

```assis
fn main() {
    val total = 300;
    val pequeno = i32(total);
    val baixo = byte(total);
    val real = f64(total) / 7.0;
    print(pequeno, baixo, real > 42.0);
}
```

`byte(300)` resulta 44: conversões para tipos menores guardam os bits de baixo.
Aritmética inteira "dá a volta" no estouro (overflow modular) e a divisão
inteira corta a parte decimal em direção a zero.

Condições também precisam de `bool`: `if (x)` com `x: int` é erro; escreva
`if (x != 0)`.

## Imprimir números reais

`print` mostra um `f64` no menor decimal que, lido de volta, dá exatamente o
mesmo número: `print(0.1 + 0.2)` mostra `0.30000000000000004`, `print(1.5)`
mostra `1.5`, `print(3.0)` mostra `3` e `print(1e300)` mostra `1e+300` (o
mesmo formato do JavaScript). Nada se perde: o texto é exato. Para um número
fixo de casas (`3.14`), use `fmt::append_fixed`; veja
[std/fmt](../BIBLIOTECA-fmt.md).

## Comentários

`// até o fim da linha` e `/* bloco */`. Blocos podem ser aninhados.
`///` logo acima de uma função vira documentação: aparece ao passar o mouse
no VS Code e no `assis doc`.

## Próximo passo

[Controle de fluxo](03-controle-de-fluxo.md).
