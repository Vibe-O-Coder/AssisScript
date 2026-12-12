# std/date.assis

Data e hora civil em **UTC**, no calendário gregoriano. Importe
`import "std/date.assis";` (traz `std/unicode.assis` e `std/parse.assis`) e
use o prefixo `date::`.

```assis
import "std/date.assis";

fn main() {
    val agora = date::now_utc();
    own texto = date::iso(agora);
    print(texto);                          // 2026-12-12T14:32:42.123Z

    val lido = date::parse_iso("2026-12-25T09:30:00-03:00");
    if (lido.ok) {
        val natal = lido.value;            // convertido para UTC: 12:30
        print(natal.hour, date::weekday(natal));   // 12 5 (sexta-feira)
        val dias = date::diff_ms(agora, natal) / date::MS_PER_DAY;
        print("faltam", dias, "dias");
    }
}
```

`DateTime` é um `value struct` com `year`, `month` (1..12), `day`,
`hour`, `minute`, `second` e `millisecond`. Crie com
`new date::DateTime(2026, 12, 25, 0, 0, 0, 0)`.

| Função | Resultado |
|---|---|
| `now_utc()` | agora, pelo relógio civil do sistema (`civil_ms()`); para medir intervalos use `monotonic_ms()` |
| `from_unix_ms(ms)` / `to_unix_ms(t)` | conversão com milissegundos desde 1970-01-01T00:00:00Z (aceita datas antes de 1970) |
| `is_valid(t)` | se os campos formam uma data/hora válida |
| `is_leap_year(ano)` / `days_in_month(ano, mês)` | calendário |
| `days_from_civil(ano, mês, dia)` | dias desde 1970-01-01 |
| `weekday(t)` | 1 = segunda ... 7 = domingo (ISO-8601) |
| `day_of_year(t)` | 1..366 |
| `add_days(t, n)` / `add_months(t, n)` | aritmética; `add_months` limita o dia ao fim do mês (31/jan + 1 mês = 29/fev em 2024) |
| `diff_ms(a, b)` | milissegundos de `a` até `b` |
| `iso(t)` / `format_iso(t, saída)` | `"AAAA-MM-DDTHH:MM:SSZ"`, com `.mmm` quando há milissegundos |
| `format_date(t, saída)` | `"AAAA-MM-DD"` |
| `format_http(t, saída)` | data do HTTP: `"Sun, 06 Nov 1994 08:49:37 GMT"` |
| `parse_iso(texto)` | `parse::Parsed<DateTime>`; aceita `AAAA-MM-DD`, hora `HH:MM[:SS[.fração]]` separada por `T`, `t` ou espaço, e zona `Z` ou `±HH:MM` (convertida para UTC). Erro: `code` 2 e `position` do byte inválido |

Constantes: `MS_PER_SECOND`, `MS_PER_MINUTE`, `MS_PER_HOUR`, `MS_PER_DAY`.

Não há tabela de fusos horários nem horário de verão; não há segundos
bissextos (como no tempo Unix).
