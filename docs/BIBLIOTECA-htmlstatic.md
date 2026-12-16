# Importação de HTML estático local

Para converter páginas reais (HTML tolerante, com CSS) use
[`webimport`](BIBLIOTECA-webimport.md). `htmlstatic` continua como
importador estrito para HTDL 0.1.

`std/htmlstatic.assis` converte um subconjunto de HTML UTF-8 em um
candidato HTDL 0.1. O Frame valida esse candidato com o catálogo comum
antes de publicar leitura, layout e acessibilidade. Os offsets do HTDL
referem-se ao resultado convertido.

Use tags emparelhadas com `html`, `head`, `title` e `body` explícitos.
O perfil reconhece `div`, `p`, `span`, `h1` a `h6`, `main`,
`section`, `header`, `footer`, `nav`, `a`, `ul`, `ol` e `li`.
Nos itens de lista, coloque texto dentro de `p`. Links do catálogo
ocupam sua própria caixa em um contêiner, com `href="#identificador"`.
Os atributos aceitos são `lang` na raiz, `id` no corpo e seus
elementos e `href` nos links. Os valores de atributos usam aspas.
Comentários, BOM UTF-8 e `<!doctype html>` são opcionais. Sem
`lang`, o candidato usa `und`. As entidades seguem o catálogo HTDL.

`Candidate(source, capacity)` aceita até 64 KiB de entrada, 48 níveis
e no máximo 256 KiB de saída. `status()` retorna 0 para um candidato
convertido, 1 para entrada recusada ou 2 para cota ou alocação.
`offset()` aponta onde a conversão parou, em bytes da origem.
`content()` empresta o resultado apenas quando o status é zero.
Passe o conteúdo a `htdl::stage_catalog` ou a `Session.prepare`
com `framehost::reading_versions()`. A publicação depende do
sucesso da validação HTDL e da preparação do Frame.

O visualizador lê o HTML fornecido pelo usuário pela entrada padrão.

```text
assis build exemplos/63_catalog_reader_window.assis -o catalogo.exe
catalogo.exe --html-smoke
catalogo.exe --html < pagina.html
```

Use a DLL Windows x64 do mesmo build. O perfil rejeita scripts, CSS,
atributos de eventos e URLs externas. Imagens, edição HTML e recuperação
da gramática HTML ampla continuam na fila do visualizador local.
