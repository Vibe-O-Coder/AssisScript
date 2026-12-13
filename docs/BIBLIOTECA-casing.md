# std/casing.assis

Maiúsculas, minúsculas e comparação sem caixa para **todo o Unicode 17**, em
código **safe**. Importe `import "std/casing.assis";` (traz
`std/unicode.assis`) e use o prefixo `casing::`.

Para só ASCII, `std/str` (`str::upper`, `str::equals_ignore_case`) continua
sendo o caminho mais leve. `casing` cobre acentos, grego, cirílico, armênio,
georgiano, letras com mapeamento de vários caracteres (`ß` → `SS`, `ﬁ` → `FI`)
e a dobra de caixa usada em busca.

```assis
import "std/casing.assis";

fn main() {
    own a = casing::to_upper("Olá, straße");
    print(a);                                          // OLÁ, STRASSE
    own b = casing::to_lower("ΟΔΥΣΣΕΥΣ");
    print(b);                                          // οδυσσευς (Σ final vira ς)
    print(casing::equals_ignore_case("AÇÃO", "ação"));  // true
    print(casing::equals_ignore_case("STRASSE", "Straße")); // true
}
```

| Função | Resultado |
|---|---|
| `to_upper(s)` | `own unicode::String` em maiúsculas, com os mapeamentos completos do Unicode |
| `to_lower(s)` | `own unicode::String` em minúsculas; `Σ` que fecha palavra vira `ς` |
| `fold(s)` | dobra de caixa completa (CaseFolding C+F): a forma para comparar e indexar |
| `equals_ignore_case(a, b)` | `true` se `fold(a) == fold(b)` |
| `compare_ignore_case(a, b)` | -1, 0 ou 1 comparando as formas dobradas byte a byte |
| `upper_code(cp)` / `lower_code(cp)` / `fold_code(cp)` | mapeamento simples (1 para 1) de um code point (`pure`) |
| `has_case(cp)` | `true` se o code point muda com alguma conversão de caixa (`pure`) |

## Contrato

- Entrada: `borrow slice<byte>` com UTF-8 válido (literais, `String` e
  recortes entram direto). UTF-8 inválido encerra o programa (status 70);
  valide antes com `unicode::error(s)` se o texto vier de fora.
- O tamanho em bytes pode mudar (`ß` → `SS`, `İ` → `i̇`).
- Sem regras de idioma: o `i` turco (`I` → `ı`) e as regras do lituano não
  são aplicadas. O `Σ` final usa uma regra simplificada: vem depois de uma
  letra com caixa e não antes de outra (marcas combinantes entre elas não são
  puladas).
- Não normaliza (NFC/NFD): `é` composto e `e` + acento combinante continuam
  diferentes.
- Custo O(n) bytes; ASCII não consulta tabela. A biblioteca acrescenta cerca de
  50 KB ao executável que a importa.

## Dados

As tabelas são geradas por `tools/generate-case-data.py` a partir de
`UnicodeData.txt`, `SpecialCasing.txt` e `CaseFolding.txt` do Unicode 17.0.0,
fixados com SHA-256 em `tests/fixtures/unicode-17.0.0/PROVENANCE.json`
(licença: [UNICODE-LICENSE](licenses/UNICODE-LICENSE.txt)). O teste
`tests/test-casing.py` confere todos os code points contra esses arquivos.
