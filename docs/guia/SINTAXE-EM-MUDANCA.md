# Sintaxe em revisão

Algumas partes da sintaxe atual estão sendo revistas para deixar o código mais
legível. Esta página registra **o que deve mudar** e **onde atualizar** a
documentação e a extensão quando a mudança entrar no compilador.

## Como atualizar quando a sintaxe mudar

1. Altere o compilador e os testes.
2. Rode `python tools/check-guide-examples.py`. Ele compila todos os exemplos
   do guia e da ajuda do VS Code e lista cada um que quebrou, com arquivo e linha.
3. Atualize os exemplos apontados. Os textos ficam em:
   - `docs/guia/*.md`: o guia.
   - `vscode-assisscript/src/guide.json`: explicação e exemplo de cada
     palavra-chave, mostrados no hover e no autocompletar.
   - `vscode-assisscript/snippets/assis.json`: modelos inseridos pelo editor.
   - `vscode-assisscript/src/diagnostics.json`: explicações de erros e
     correções rápidas, ligadas ao texto das mensagens do compilador.
4. Rode `node --test vscode-assisscript/test/*.test.js` e gere o VSIX.

Se uma mensagem de erro do compilador mudar de texto, atualize o padrão
correspondente em `diagnostics.json` e a seção de [Erros comuns](ERROS-COMUNS.md).

## Já mudou

| Mudança | Desde | Onde foi refletida |
|---|---|---|
| Tipo de `let`/`val`/`own`/`borrow` deduzido do valor inicial | PR 26 | Todo o guia, `guide.json`, snippets |
| Argumentos genéricos deduzidos (`primeiro(3, 7)` em vez de `primeiro::<int>(3, 7)`) | PR 26 | Cap. 4, snippets |
| `safe`/`pure` deduzidos; marcador escrito vira promessa; `unsafe fn` para baixo nível | PR 26 | Cap. 1, 4; `guide.json` (`fn`, `safe`, `pure`, `unsafe`); erro `e-nao-safe` |
| `fn main() { }` sem retorno; `: void` opcional | PR 26 | Todo o guia, snippets |
| `let` sobre recurso novo = dono; sobre recurso existente = empréstimo; parâmetro sem modo = empréstimo (exclusivo se atribui, posse se devolve); `return dono` move sozinho | PR 26 (fase 3) | Cap. 4, 5, 6, 7; `guide.json` (`own`, `borrow`, `mut`, `move`); snippets |
| `self` / `mut self` em vez de `borrow self` / `borrow mut self` | PR 26 (fase 3) | Cap. 6; `guide.json` (`self`, `class`, `init`, `drop`); snippets de classe |
| Mutação por método (`push`, `clear`, `mut self`) deduzida; `mut nome: T` = `borrow mut` | PR 26 (fase 4) | Cap. 5, 7; `guide.json` (`mut`); snippet `fnmut`; referência rápida |
| Closures curtas `x => ...`, `(a, b) => ...`, `move (x) => ...`, capturas implícitas, tipos do destino | PR 26 (fase 4) | Cap. 8; `guide.json` (`closure`, `move`); snippets `closure`, `closurebloco`, `closuremut`; erros `e-deduzir-tipo`, `e-captura-fn`, `e-captura-self` |
| Tipo `(int) -> int` = `closure(int): int`; `move x => ...` leva os parâmetros que usa | PR 26 (fase 5) | Cap. 8; `guide.json` (`closure`); referência rápida |
| Empréstimo com `let` dura até o último uso (`borrow x: T = ...` escrito continua até o fim do bloco) | PR 26 (fase 5) | Cap. 5 ("Até quando dura um empréstimo"); erro `e-borrow-ativo`; `guide.json` (`borrow`) |
| Operador `?` para `Result`/`Option`; `match` por valor (números, caracteres, texto, listas, intervalos) e `_`; `if` como valor; `defer` com qualquer instrução | revisão da linguagem (dez/2026) | Cap. 3, 6, 9; `guide.json` (`if`, `match`, `defer`); snippets `matchv`, `ifv`, `defer`; referência rápida; erros `e-interrogacao-retorno`, `e-interrogacao-lugar`; `docs/GRAMATICA.ebnf` |
| `for (x in lista)`, `for (i in 0..n)`; códigos de erro por categoria (`A100` a `A500`) | PR 30 | Cap. 3, 11; `guide.json` (`for`, `in`); erros comuns (`#codigos`); extensão mostra a categoria quando não há explicação específica |
| `String` sem import, `+` e `"${...}"`, `Array<String>`, `trait`/`implements` | PR 35 | Cap. 7, 12; `guide.json` (`String`, `trait`, `implements`); snippets `interp`, `trait`, `implements` |
| `print` de `f64` em decimal; `HashMap<String, V>`; traits genéricos (`trait Comparavel<T>`) | PR 41 | Cap. 2, 7, 12; `guide.json` (`print`, `HashMap`, `trait`) |
| Iteração de `HashMap` em safe: `for (k in mapa)`, `keys()`/`values()` devolvem `own Array` | PR do fechamento de lacunas | Cap. 7; `docs/COLECOES.md` |
| Biblioteca padrão safe: `io`, `fs` (pastas e binário), `fmt`, `math`, `list` (introsort), `str`, `json` (árvore e `Writer`), `table` (CSV), `random::system_*`, `binary`, `collections`, `hash`, `codec`, `path`, `date` | PRs 32 a 39 | Cap. 7 e 13; referência rápida; snippets `lerlinha`, `args`, `lerarquivo`, `gravar`, `pasta`, `json`, `csv`, `ordenar`, `sortear`, `casas` |

## Pontos em revisão

| Tema | Hoje | Onde aparece |
|---|---|---|
| Texto em parâmetros | `borrow nome: slice<byte>` | Cap. 4, 7; `guide.json` (`text`, `slice`). |
| Stdlib legada | `std/strings`, `std/memory`, `std/csv`, `std/encoding`, `std/convert` só funcionam em `unsafe`; os substitutos safe (`String`, `str`, `table`, `codec`, `parse`) já existem | Cap. 10, 13. |

Quando um ponto mudar, mova a linha para "Já mudou" no mesmo PR.
