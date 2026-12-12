# std/hash.assis

Funções de hash em código **safe**, sem libc. Importe
`import "std/hash.assis";` (traz `std/binary.assis`) e use o prefixo `hash::`.

| Uso | Funções |
|---|---|
| Tabelas, deduplicação, checagem rápida | `fnv1a_32`, `fnv1a_64`, `crc32` / `Crc32` (o CRC do zip, gzip e PNG) |
| Integridade, cache por conteúdo, assinaturas | `sha256` / `Sha256`, `hmac_sha256` |
| Protocolos legados (WebSocket, git) | `sha1` / `Sha1` — SHA-1 não é mais seguro contra colisões |

Os resumos saem como `binary::Buffer` (32 bytes no SHA-256, 20 no SHA-1).
Para mostrar em hexadecimal use `codec::hex_encode`. Para comparar um resumo
com outro recebido de fora use `binary::equals_constant_time`.

```assis
import "std/hash.assis";
import "std/codec.assis";

fn main() {
    own resumo = hash::sha256("abc");
    own texto = codec::hex_encode(resumo.as_slice());
    print(texto);   // ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
    print(hash::crc32("123456789"));   // 3421780262
}
```

## Uso incremental

Para arquivos grandes ou dados que chegam em partes, crie o objeto, chame
`update` quantas vezes quiser e `finish` uma vez:

```assis
import "std/hash.assis";

fn main() {
    own s = new hash::Sha256();
    s.update("primeira parte, ");
    s.update("segunda parte");
    own resumo = new binary::Buffer();
    s.finish(resumo);
    print(resumo.size());   // 32
}
```

`reset()` prepara o mesmo objeto para outra mensagem. `Crc32` tem `update`,
`value()` (pode ser lido a qualquer momento) e `reset()`; reutilize o objeto
para muitos arquivos pequenos, porque a tabela de 256 entradas é montada uma
vez por objeto.

## Funções

| Função | Resultado |
|---|---|
| `fnv1a_32(dados): int` | FNV-1a de 32 bits (0..2^32-1) |
| `fnv1a_64(dados): u64` | FNV-1a de 64 bits |
| `crc32(dados): int` | CRC-32 IEEE (0..2^32-1) |
| `sha256(dados): own binary::Buffer` | SHA-256 (FIPS 180-4) |
| `hmac_sha256(chave, mensagem): own binary::Buffer` | HMAC-SHA-256 (RFC 2104), qualquer tamanho de chave |
| `sha1(dados): own binary::Buffer` | SHA-1 |

## Desempenho

Blocos completos são processados direto da entrada, sem cópia. As palavras de
32 bits ficam em `int` com máscara: no gerador de código atual isso é cerca de
2x mais rápido que aritmética `u32`. Medido em Linux x86-64, 32 MiB:
SHA-256 em 0,42 s (C -O2 de referência: 0,11 s). A versão anterior desta
implementação levava 1,57 s.
