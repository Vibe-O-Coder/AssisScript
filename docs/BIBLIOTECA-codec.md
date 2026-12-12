# std/codec.assis

Codificações entre bytes e texto, em código **safe**. Importe
`import "std/codec.assis";` (traz `std/binary.assis` e `std/unicode.assis`)
e use o prefixo `codec::`.

- **Codificar** devolve um `unicode::String` novo (`*_encode`) ou acrescenta a
  um existente (`*_append`).
- **Decodificar** acrescenta os bytes a um `binary::Buffer` e devolve `-1` em
  sucesso ou o offset do primeiro byte inválido. Em erro, o buffer pode ter
  recebido um prefixo parcial.

```assis
import "std/codec.assis";

fn main() {
    own b64 = codec::base64_encode("olá");
    print(b64);                                   // b2zDoQ==
    own volta = new binary::Buffer();
    if (codec::base64_decode(b64.as_slice(), volta) < 0) { print(volta.as_slice()); }
    own url = codec::percent_encode("busca com espaço");
    print(url);                                   // busca%20com%20espa%C3%A7o
}
```

| Função | Resultado |
|---|---|
| `hex_encode(dados)` / `hex_append(dados, saída)` | hexadecimal minúsculo |
| `hex_decode(texto, saída)` | hexadecimal estrito (tamanho par, qualquer caixa, sem `0x`) |
| `hex_value(c)` | valor de um dígito hexadecimal ou -1 |
| `base64_encode` / `base64_append` | Base64 padrão (`+/`, com `=`) |
| `base64_decode(texto, saída)` | Base64 padrão estrito: múltiplo de 4, padding e bits finais canônicos, sem espaços |
| `base64url_encode(dados)` | Base64 para URL (`-_`, sem `=`), como em JWT |
| `base64url_decode(texto, saída)` | Base64 URL; `=` opcional |
| `percent_encode` / `percent_append` | `%XX` em todo byte fora de `A-Z a-z 0-9 - . _ ~` (RFC 3986) |
| `percent_decode(texto, mais_vira_espaço, saída)` | desfaz `%XX`; com `true`, `+` vira espaço (formulários HTML) |
| `url_unreserved(c)` | se o byte fica sem escape na URL |

`std/encoding.assis` (antigo, `text` e ponteiros) continua disponível para
código legado; em código novo use `codec`.
