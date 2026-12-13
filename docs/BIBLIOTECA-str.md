# std/str.assis

Texto em código **safe**. Importe `import "std/str.assis";` e chame com o
prefixo `str::`.

Todas as funções recebem `slice<byte>` emprestado. Entram direto, sem cópia:
literais (`"abc"`), constantes `val nome = "abc";` e `unicode::String.as_slice()`.
Offsets e tamanhos são em bytes UTF-8. Recortes devolvidos (`trim`, `piece`)
emprestam do texto de entrada. Nenhuma função aloca memória.

```assis
import "std/str.assis";

fn main() {
    val linha = "  nome, idade ,cidade ";
    let c = 0;
    while (c >= 0) {
        val p = str::split_next(linha, ",", c);
        print(str::trim(str::piece(linha, p)));
        c = p.next;
    }
    print(str::starts_with("assis", "as"), str::find("banana", "na"));
}
```

| Função | Resultado |
|---|---|
| `equals(a, b)` / `equals_ignore_case(a, b)` | mesmos bytes (o segundo ignora maiúsculas ASCII; para todo o Unicode, veja [casing](BIBLIOTECA-casing.md)) |
| `compare(a, b)` | -1, 0 ou 1, em ordem de bytes (= ordem de code points) |
| `starts_with(s, p)` / `ends_with(s, p)` | prefixo / sufixo |
| `find(s, parte)` / `find_from(s, parte, inicio)` / `find_last(s, parte)` | offset ou -1 |
| `contains(s, parte)` / `count(s, parte)` | presença / ocorrências sem sobreposição |
| `trim(s)` / `trim_start(s)` / `trim_end(s)` | recorte sem espaços ASCII nas pontas |
| `split_next(s, sep, cursor)` | `Piece { start, count, next }`; `next` é -1 no último pedaço |
| `piece(s, p)` / `count_pieces(s, sep)` | recorte de um pedaço / quantos pedaços |
| `is_space`, `is_digit`, `is_alpha`, `is_alnum`, `upper`, `lower` | classificação e caixa de um byte ASCII (pure) |

`find` é O(n·m) no pior caso. Para texto que precisa crescer, use
`unicode::String` ([unicode](BIBLIOTECA-unicode.md)) e passe `s.as_slice()`
para estas funções. Para converter números, use [parse](BIBLIOTECA-parse.md).

`std/strings.assis` (API antiga, em `text`) continua disponível, mas só em
`unsafe`.
