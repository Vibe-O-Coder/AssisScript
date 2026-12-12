# Alterações da extensão AssisScript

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
