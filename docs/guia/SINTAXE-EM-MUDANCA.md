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

## Pontos em revisão

| Tema | Hoje | Onde aparece |
|---|---|---|
| `own`/`borrow` em toda declaração | `own p: Ponto = new Ponto(...)`, `borrow p: Ponto` em todo parâmetro de recurso | Cap. 4, 5, 6, 7; `guide.json` (`own`, `borrow`, `mut`, `move`); snippets `classe`, `struct`, `fn`. |
| `borrow self` / `borrow mut self` em métodos | Obrigatório em todo método de classe | Cap. 6; `guide.json` (`self`, `class`, `init`); snippets de classe. |
| `safe` obrigatório | `safe fn main` e `safe` em toda função com efeitos | Cap. 1, 4; `guide.json` (`safe`, `main`); snippet `main`; erro `e-safe-main`. |
| `pure` | Explícito em funções sem efeitos | Cap. 4; `guide.json` (`pure`). |
| Closures | `own f: closure(int): int = closure [val k: int = k](x: int): int { ... };` | Cap. 8; `guide.json` (`closure`); snippets `closure`, `closuremut`. |
| Texto em parâmetros `safe` | `borrow nome: slice<byte>` | Cap. 4, 7; `guide.json` (`text`, `slice`). |
| Stdlib legada | `std/math`, `std/memory`, `std/csv`, `std/encoding`, `std/random` sem `safe`/`pure` | Cap. 10. |

Quando um ponto mudar, atualize a linha da tabela (ou remova-a) no mesmo PR.
