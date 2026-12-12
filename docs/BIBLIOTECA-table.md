# std/table.assis

CSV, TSV e outros dados separados por um caractere ASCII, em código **safe**.
Importe `import "std/table.assis";`. A entrada é `slice<byte>` (literal,
`unicode::String.as_slice()` ou um arquivo lido com `fs::read_text`).

```assis
import "std/table.assis";
import "std/fs.assis";
import "std/unicode.assis";

fn main(): int {
    let texto = new unicode::String();
    if (!fs::read_text("vendas.csv", texto)) { print("não abriu"); return 1; }
    own t = table::parse_csv(texto.as_slice(), ';');
    if (!t.ok()) { print("CSV inválido no byte", t.error_at()); return 2; }
    val preco = t.column_of("preço");
    for (linha in 1..t.rows()) { print(t.field(linha, 0), t.field(linha, preco)); }
    return 0;
}
```

| Função ou método | Resultado |
|---|---|
| `parse_csv(entrada, separador)` | `own Table`. RFC 4180: aspas com `""` para aspas, quebra de linha dentro de aspas, LF ou CRLF, campos vazios preservados, `\n` final sem linha vazia. |
| `t.ok()` / `t.error_at()` | Se a entrada era válida; offset do primeiro erro (aspas no meio de campo sem aspas, aspas sem fechar, CR sozinho). Separador inválido dá erro 0. |
| `t.rows()` / `t.columns(linha)` | Quantidade de linhas e de campos da linha (cada linha pode ter um número diferente). |
| `t.field(linha, coluna)` | Campo sem aspas, como recorte `borrow` da tabela; vazio se não existe. |
| `t.column_of(nome)` | Coluna cujo cabeçalho (linha 0) é `nome`, ou `-1`. |
| `append_csv_field(out, campo, separador)` | Acrescenta o campo em `out`, entre aspas só se precisar. |
| `CsvWriter(separador)` | `field(campo)`, `end_row()` (CRLF), `ok()`, `output()`. Uma linha com um único campo vazio sai como `""`. |

```assis
import "std/table.assis";

fn main() {
    own w = new table::CsvWriter(',');
    w.field("nome"); w.field("cidade"); w.end_row();
    w.field("Ana"); w.field("São Paulo, SP"); w.end_row();
    print(w.output());   // nome,cidade / Ana,"São Paulo, SP"
}
```

O separador precisa ser ASCII e não pode ser aspas, CR nem LF: `','` para
CSV, `';'` (comum em planilhas em português) ou `'\t'` para TSV. Os testes
conferem leitura e escrita contra o módulo `csv` do Python.

O módulo antigo [csv](BIBLIOTECA-csv.md) (`read_csv`, `CsvDocument` com
`text`) continua disponível para código legado.
