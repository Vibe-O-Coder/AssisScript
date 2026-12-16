# std/binary.assis

Dados binários em código **safe**. Importe `import "std/binary.assis";` e use
o prefixo `binary::`.

`binary::Buffer` é dono de uma sequência de bytes, como `unicode::String`,
mas aceita qualquer byte (inclusive 0 e UTF-8 inválido). É o tipo de saída
de `std/hash` e `std/codec` e serve para montar arquivos e mensagens de rede.
`as_slice()` empresta os bytes para qualquer função que receba `slice<byte>`.

```assis
import "std/binary.assis";

fn main() {
    own pacote = new binary::Buffer();
    pacote.push_u16_be(0xcafe);     // cabeçalho em ordem de rede
    pacote.push_u32_le(1234);       // campo little endian
    pacote.append("dados");
    print(pacote.size(), binary::u16_be(pacote.as_slice(), 0));
}
```

## binary::Buffer

| Método | Efeito |
|---|---|
| `size()` / `is_empty()` | quantidade de bytes / se está vazio |
| `push(b)` | acrescenta um byte, O(1) amortizado |
| `append(dados)` | acrescenta todos os bytes de um `slice<byte>` |
| `fill(b, n)` | acrescenta `n` cópias de `b` |
| `get(i)` / `set(i, b)` / `pop()` | acesso com verificação de limites |
| `truncate(n)` / `clear()` | encurta / esvazia (a capacidade fica) |
| `reserve(n)` | garante capacidade para `n` bytes |
| `push_u16_be`, `push_u32_be`, `push_u64_be` | inteiro sem sinal em big endian |
| `push_u16_le`, `push_u32_le`, `push_u64_le` | o mesmo em little endian |
| `append_int(n)` / `append_uint(n)` | inteiro em decimal ASCII (`-42`, `18446744073709551615`), sem `String` intermediária |
| `append_padded(n, largura, preenchimento)` | decimal com pelo menos `largura` bytes; com `'0'` o sinal vem antes dos zeros (`-0042`) |
| `append_hex(n, dígitos)` | `u64` em hexadecimal minúsculo com pelo menos `dígitos` dígitos (`00ff`) |
| `as_slice()` / `range(início, n)` | visão emprestada (vale até a próxima alteração) |

## Funções

| Função | Resultado |
|---|---|
| `from_slice(dados)` | `Buffer` novo com cópia dos bytes |
| `equals_constant_time(a, b)` | igualdade com tempo que só depende do tamanho; use para comparar hashes e tokens |
| `u16_be`, `u32_be`, `u64_be`, `u16_le`, `u32_le`, `u64_le` `(dados, offset)` | lê inteiro sem sinal; offset fora do limite encerra com erro |

As versões de 64 bits usam `u64`; as demais devolvem `int`.
