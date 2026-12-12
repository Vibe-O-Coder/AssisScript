# Alterações da extensão AssisScript

## Próxima versão (String e traits)

- Cores para `"${...}"` dentro de textos (a expressão interna é colorida como
  código), para o escape `\$` e para `trait`, `implements` e `String`.
- Hover e autocompletar de `String`, `trait` e `implements`.
- Snippets `trait`, `implements` (classe com trait) e `interp` (texto montado).
- Explicações para os erros de texto montado em condição, `${` sem `}`,
  método de trait faltando e restrição `<T: Trait>` não cumprida.

## 3.3.0-alpha.17 (bibliotecas novas da stdlib)

- Snippets `stringmap`, `sha256`, `agora` e `deque` para as bibliotecas
  novas `std/collections`, `std/hash` + `std/codec` e `std/date`.
- Hover das bibliotecas `binary`, `collections`, `hash`, `codec`, `path` e
  `date` vem dos comentários `///` dos fontes; o guia (capítulo 7 e
  referência rápida) ganhou as seções correspondentes.

## Revisão da linguagem (dezembro de 2026): controle de fluxo

- Hover e autocompletar de `if`, `match` e `defer` explicam `if` como valor,
  `match` por valor (listas, intervalos, `_`) e `defer` com qualquer instrução.
- Snippets novos: `matchv` (match por valor), `ifv` (if como valor) e `defer`.
- Erros do operador `?` ganham explicação e link para os erros comuns.

## 3.3.0-alpha.17 (continuação de documentação)

- Hover de palavras-chave com explicação simples, exemplo que compila,
  detalhes técnicos e link para o capítulo do guia.
- Autocompletar de palavras-chave com o mesmo conteúdo do hover.
- Erros comuns do compilador ganham "Como resolver" e link para a página de
  erros comuns; dicas genéricas repetidas foram removidas desses casos.
- Correções rápidas: `let` → `own`, `val` → `let`, `safe fn main` e envolver
  chamada legada em `unsafe { }`.
- Snippets reescritos: todos com descrição, prefixos em português e inglês e
  código que compila no perfil `safe` atual.
- Passo a passo **Primeiros passos com AssisScript**.
- Comando **AssisScript: Escolher capítulo do guia**; **Abrir guia da
  linguagem** abre o novo guia em `docs/guia`.
- Sintaxe nova: tipo `(int) -> int`, empréstimo com `let` até o último uso,
  closures curtas (`x => ...`, `move (x) => ...`) nos snippets
  `closure`, `closurebloco` e `closuremut`, hover de `closure`/`mut`/`move`
  atualizado, `mut nome: T` no snippet `fnmut`, explicações para os erros de
  closure e correção rápida que anota o tipo do parâmetro.
- Página da extensão em português, com tudo o que ela faz.
- Configuração `assisscript.explainErrors`.
- Textos do manifesto corrigidos ("Compilar e executar", "Arquivo de entrada").
- O servidor LSP (`tools/assis-lsp.js`) também mostra as explicações de
  palavras-chave no hover.

## Sintaxe com inferência (PR 26)

- Guia, hover, passo a passo e snippets usam a sintaxe nova: tipos de
  variáveis deduzidos, genéricos sem `::<...>`, `fn main()` sem retorno e
  `safe`/`pure` deduzidos (escritos, viram promessa); `unsafe fn` para código
  de baixo nível.
- Novos snippets `safe`, `unsafefn`; `fn` e `test` não exigem marcador.
- Erro "X não é safe; causa em ..." ganha explicação; a correção rápida de
  `main` remove um `unsafe` explícito.

## Donos e empréstimos deduzidos (PR 26, fase 3)

- Capítulo 5 reescrito: `let` sobre valor novo é dono, sobre recurso existente
  é empréstimo; parâmetros sem modo são empréstimos (exclusivos quando
  atribuídos, posse quando devolvidos); `return dono` entrega sozinho.
- Métodos usam `self` / `mut self`; hover, snippets e referência rápida atualizados.
- Erro "retorno borrow sem origem é ambíguo" explicado.
