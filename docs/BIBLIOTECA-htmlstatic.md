# Importação de HTML estático local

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

Use a DLL Windows x64 do mesmo build. O perfil `Candidate` rejeita
scripts, CSS, atributos de eventos e URLs externas.

## Páginas reais: `Page` (HTDL 0.3 e FluxStyle 0.3)

`Page(html, css, base, style_name, capacity)` aceita HTML como os
navegadores encontram na web e gera dois arquivos: um documento HTDL
0.3 e uma folha FluxStyle 0.3. Nada é recusado por estar malformado:
o conversor repara a árvore como um navegador e mantém o texto.

```assis
own page:htmlstatic::Page=try_new htmlstatic::Page(html,css,
    utf8("https://exemplo.com"),utf8("pagina.fs"),htmlstatic::page_output_limit());
if(page!=null && page.status()==0){
    // page.content(): HTDL 0.3; page.style(): FS 0.3 (vazio sem estilos)
}
```

- `html`: até 4 MiB em qualquer estado. Tags sem fechamento, `<p>` e
  `<li>` implícitos, tabelas com conteúdo fora das células, entidades
  sem `;` e UTF-8 inválido (vira U+FFFD) são tratados como no navegador.
  A árvore passa de 120 níveis achatando o excedente.
- `css`: folha externa opcional, até 1 MiB. Os blocos `<style>` da
  página (sem `media` ou com `all`/`screen`) e os atributos `style`
  entram depois dela, na ordem do documento.
- `base`: origem `https://` usada em endereços que começam com `/`.
- `style_name`: nome de arquivo gravado no `presentation` do
  documento quando há estilos.
- `capacity`: limite do HTDL gerado, até 8 MiB.

`status()` retorna 0 ou 2 (cota ou alocação). `content()` e `style()`
emprestam os resultados. Contadores: `source_text()` e `kept_text()`
(bytes visíveis de texto na origem e no resultado),
`dropped_elements()`, `style_blocks()`, `dropped_rules()`,
`dropped_declarations()` e `dropped_styles()`.

### O que é convertido

Cabeçalhos, parágrafos, listas, tabelas com
`colspan`/`rowspan`, citações, código e `pre`, imagens (`src` ou
`data-src`, com `alt`), links, ênfase, destaque, `abbr`, `time`,
`sub`/`sup`, `kbd`, e os marcos `main`, `header`, `footer`, `nav`,
`section`, `article`, `aside` e `form`. O título vem de `<title>`
ou do primeiro `h1`; a descrição, de `<meta name=description>`.
Elementos sem equivalente viram contêineres ou texto.

### O que fica de fora

- `noscript`, `template`, `iframe`, `svg`, `canvas`, vídeo, áudio e
  controles de formulário (`input`, `select`, `textarea`…); botões
  são convertidos (veja "JavaScript" abaixo);
- conteúdo com `hidden` ou `display: none`;
- `@media` (exceto `screen`), estados como `:hover`, seletores com
  `+` e `~`, e propriedades sem equivalente em FluxStyle;
- links `javascript:`, `mailto:` e outros esquemas: o texto fica.

Endereços `http://` passam a `https://`, `//host` ganha `https:`
e espaços viram `%20`. Ids repetidos ficam só no primeiro elemento.

### Estilos

A cascata é resolvida na conversão: especificidade, ordem,
`!important`, `style` e herança de cor, fonte, alinhamento e
altura de linha. Cada elemento recebe até duas classes geradas
(`fs0`, `fs1`…), uma para texto e outra para caixa, com os valores
finais; elementos iguais dividem a mesma classe. `display: flex` e
`grid` viram `children: row(...)`, `column(...)` ou `grid(...)`.
O FluxStyle 0.3 aceita 60 blocos: os 60 primeiros estilos distintos,
na ordem do documento, saem na folha e os demais contam em
`dropped_styles()`. A tradução
de cada propriedade está em [cssflux](BIBLIOTECA-cssflux.md).

### JavaScript

Os `<script>` da página (sem `src`, de tipo JavaScript ou `module`) e
os atributos `onclick` viram uma página AssisWeb
([API web](BIBLIOTECA-web.md)): código AssisScript com
`import "std/web.assis"`, que se compila com
`assis build pagina.assis --target page-asv2`.

- `page.script()`: a página AssisWeb (vazia quando não há nada
  aproveitável). Grave com o nome `page.script_name()`: o nome da
  folha com `.assis` no lugar de `.fs` (`script.assis` sem folha). O
  HTDL ganha `<div type=script src="./nome.assis" format=source>`.
- `page.script_dropped()`: trechos sem equivalente (cada um vira um
  comentário `// js (linha N): ...` na página), scripts externos,
  atributos `on...` que não são `onclick` e cliques sem elemento que
  os receba.
- `page.script_warnings()`: lugares onde o sentido pode mudar, listados
  no topo da página (`/` vira divisão inteira, por exemplo).

O que é convertido:

| JavaScript | AssisWeb |
|---|---|
| `let`/`var` global de número ou booleano | chave de `state` (`clickCount` vira `click_count`), lida pelo FluxStyle também |
| `const` e globais nunca reatribuídas com literal | o valor entra direto onde é usado |
| `function f(a, b)` | `fn f(a: int, b: int): int`, tipos deduzidos das chamadas e dos `return` |
| `onclick="f()"`, `addEventListener('click', f)`, `el.onclick = f` | `on:click` no HTDL e `fn f(event: Event)` |
| `() => {...}` e `function () {...}` como ouvintes | `fn on_<id>_click(event: Event)` |
| `onclick="count++; show(); return false"` | `fn on_click_N(event: Event)` |
| `DOMContentLoaded`, `load`, `window.onload` | chamadas no fim do `main` |
| `document.getElementById('x')`, `querySelector('#x')` | `document::require_by_id("x")` |
| `textContent`, `innerText`, `innerHTML` sem tags | `set_text`, `set_number`, `set_text_from(make_text()...)` |
| `'a' + n`, `` `a ${n}` ``, `String(n)` | `make_text().add("a").add_number(n)` |
| `hidden`, `disabled`, `style.display`, `setAttribute('hidden')` | `set_hidden`, `set_disabled` |
| `checked`, `hidden`, `disabled` lidos; `focus()` | `is_checked()`, `is_hidden()`, `is_disabled()`, `focus()` |
| `event.preventDefault()`, `event.target`, `this` no `onclick` | `event.prevent_default()`, `event.target()` |
| `console.log/info/warn/error` | `console::log/warn/error` e `log_number`, um valor por linha |
| `if`, `while`, `for (let i...)`, `break`, `continue`, `return`, `a ? b : c` | equivalentes |
| `Math.floor/trunc/round/ceil/abs/min/max` | inteiros e funções `jsw_*` |
| `(function () { ... })()` | o corpo roda no `main`; suas funções viram funções da página |

Os elementos clicáveis viram `<div type=button>` (o HTDL só aceita
`on:click` em botões e links): `<button>`, `<input type=button|submit|reset>`,
`<a>` sem endereço e elementos com `role=button` que tenham ouvinte.
Um `<p>` com botão dentro vira contêiner. Um elemento com `hidden`
que o script procura pelo id fica no HTDL com `hidden=true`.

Fica de fora (vira comentário): rede (`fetch`, `XMLHttpRequest`),
`localStorage`, `setTimeout`/`setInterval`, `classList` e outros
estilos, `createElement`/`innerHTML` com tags, seletores que não são
`#id`, arrays, objetos, texto guardado entre eventos, números
decimais, `alert`, closures que capturam variáveis, `switch`, `try` e
eventos que não são clique (o host `webpage` entrega carregamento e
clique). A página tem os limites do [perfil ASV3](ecossistema/PERFIL-PAGINA-ASV3.md):
24 locais e 8 parâmetros por função, 16 `Text` por evento.

`Script` (mesmo módulo) faz a conversão sem o HTML:
`add_script(código)`, `add_onclick(código)` (devolve o número do
trecho), `convert()`, `content()`, `inline_name(trecho)`,
`handler_for(id)`, `dropped()`, `warnings()`.

Os testes `tests/test-jsweb.py` convertem páginas, compilam o script
para ASV3 e rodam no host `webpage`, com cliques.

### Linha de comando

`exemplos/76_html_para_htdl.assis` usa `Page` para converter um
arquivo:

```sh
assis build exemplos/76_html_para_htdl.assis -o html-para-htdl
./html-para-htdl pagina.html saida --css estilo.css --base https://site.org
```

Grava `saida.htdl` e, quando há estilo aproveitável, `saida.fs`, já
ligada no head. Quando a página tem JavaScript aproveitável, grava
também `saida.assis`, ligada no head como script. Nada é baixado:
folhas externas entram com `--css` (pode repetir).

Os testes `tests/test-htmlpage.py` carregam o HTDL no catálogo e
avaliam a folha em cada elemento, com HTML quebrado de propósito.
