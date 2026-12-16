# Converter páginas da web: `std/webimport.assis`

`webimport` traz uma página da web atual (HTML com CSS) para o formato do
ecossistema: **HTDL 0.2** para a estrutura e **FluxStyle 0.2** para o estilo.
É a primeira entrega da fase 5 do roadmap (conversão da web atual).

Diferente de [`htmlstatic`](BIBLIOTECA-htmlstatic.md), que só aceita um
subconjunto estrito e recusa o resto, `webimport` lê HTML real como um
navegador lê: tags sem fechar, fechamentos soltos, atributos sem aspas,
entidades sem `;`, bytes inválidos. O resultado **sempre** passa no catálogo
HTDL 0.2 e o FluxStyle gerado **sempre** compila (conferido nos testes com
milhares de páginas aleatórias).

Nada é baixado nem executado: scripts somem, `<link rel=stylesheet>` só é
contado, imagens e links só guardam o endereço.

## Uso

```assis
import "std/webimport.assis";

fn main(): int {
    own c = new webimport::Converter();
    c.set_base("https://exemplo.org");          // opcional: completa "/caminho"
    c.add_css(folha_externa);                   // opcional, antes dos <style>
    c.load_html(pagina);
    if (c.convert("pagina.fxs") != 0) { return 1; }
    fs::write_binary("pagina.htdl", c.htdl());
    fs::write_binary("pagina.fxs", c.fluxstyle());
    val r = c.summary();
    print(r.elements, r.dropped, r.styles);
    return 0;
}
```

Pronto para usar na linha de comando:

```text
assis build exemplos/76_html_para_htdl.assis -o html-para-htdl
./html-para-htdl pagina.html saida --css estilo.css --base https://exemplo.org
./assisbrowser saida.htdl --estilo saida.fxs --janela
```

| Método | O que faz |
| --- | --- |
| `set_base(origem)` | Origem `https://` usada para `/caminho` e `//host/x`. Sem ela, esses endereços são descartados. |
| `add_css(texto)` | Folha externa, aplicada antes dos `<style>` da página (até 1 MiB cada). |
| `load_html(bytes)` | Lê a página (até 4 MiB). Uma vez por conversor. |
| `convert(nome_fxs)` | Gera os dois resultados. `nome_fxs` vira o `presentation` do `head` ("" para não ligar). Devolve `status()`. |
| `htdl()`, `fluxstyle()` | Resultados, emprestados do conversor. `fluxstyle()` fica vazio quando não há estilo. |
| `status()` | 0 convertido; 1 entrada recusada; 2 resultado acima de 1 MiB. |
| `summary()` | `Report`: elementos lidos, descartados, ocultos, regras CSS, declarações aplicadas, declarações sem equivalente, blocos `style`, nós que ficaram sem estilo pelo limite e folhas externas não baixadas. |

## HTML → HTDL 0.2

O leitor segue as regras de fechamento implícito do HTML: `<p>` fecha com o
próximo bloco, `<li>`, `<dt>`/`<dd>`, `<tr>`, `<td>`/`<th>`, `<option>` fecham
o irmão anterior, uma legenda aberta fecha quando a tabela continua,
fechamentos sem par são ignorados, `<a>` e `<button>` não se aninham. Depois a
árvore é ajustada ao modelo de conteúdo do HTDL, que é estrito:

- texto solto entre blocos vira `paragraph`;
- bloco dentro de texto (um `div` num `a`, uma lista num `span`) sobe para o
  nível de bloco;
- elemento sem equivalente (`span` comum, `font`, `center`, `tbody`...) é
  transparente: o conteúdo entra no pai. Com `id`, classe ou estilo próprio ele
  vira `span` dentro do texto ou `container` entre blocos.

| HTML | HTDL |
| --- | --- |
| `div`, `dl`, `dd`, `address`, `fieldset`, `center` | `container` |
| `p`, `dt`, `legend` | `paragraph` |
| `h1`..`h6` | `heading level=1..6` |
| `main` (o primeiro, fora de header/footer/nav) | `main` (os outros viram `container`) |
| `section`, `header`, `footer`, `nav`, `article`, `aside` | os mesmos |
| `ul`, `ol`, `menu`, `li` | `list`, `list ordered=true`, `item` (filho solto ganha `item`) |
| `a href` | `link` (sem endereço válido, só o texto fica) |
| `em`, `i`, `cite`, `dfn`, `var` / `strong`, `b` / `code`, `kbd`, `samp`, `tt` | `emphasis` / `strong` / `code` |
| `br`, `hr`, `blockquote`, `pre` | `break`, `separator`, `quote`, `preformatted` |
| `table`, `caption`, `tr`, `td`, `th` | `table`, `caption`, `row`, `cell`, `header-cell` (`colspan`/`rowspan` viram `columns`/`rows`) |
| `figure`, `figcaption`, `details`, `summary` | os mesmos (`details` sem `summary` ganha "Details") |
| `img src` | `image` com `alt` (sem endereço válido, só o `alt` fica no texto) |
| `form`, `input` (text, number, checkbox, submit, reset, button), `button`, `select`, `option`, `textarea`, `label` | `form`, `input`, `button`, `select`, `option`, `textarea`; `label` vira texto e dá nome ao controle |

Endereços: só `https://`, relativos e `#id`. `http://` vira `https://`;
`javascript:`, `data:`, `mailto:` e outros esquemas são removidos. Espaços e
aspas viram `%20`/`%22`.

Atributos mantidos: `lang` (no documento), `id` (o primeiro de cada valor),
classes válidas no HTDL, `data-*` com nome válido, `aria-label` (como
`a11y-label` em seções, tabelas, figuras e controles), `open`, `selected`,
`checked`, `disabled`, `required`, `name` (único por formulário),
`placeholder`, `value`. Eventos (`onclick`...) e `style` nunca passam.

Removidos com o conteúdo: `script`, `style`, `template`, `noscript`,
`iframe`, `object`, `embed`, `svg`, `math`, `canvas`, `video`, `audio`,
`picture`, `map`, campos `radio`, `file`, `image` e `hidden`, e todo elemento
com `hidden` ou `display: none`.

O título vem de `<title>`; sem ele, do primeiro `h1`; sem os dois, "Untitled".
A descrição vem de `<meta name=description>`.

## CSS → FluxStyle 0.2

O FluxStyle não tem cascata nem herança implícita: cada propriedade de cada nó
tem um produtor só. Por isso o conversor **resolve a cascata inteira aqui**,
como o navegador faria, e grava o resultado final:

1. lê as folhas (`add_css`, depois os `<style>` em ordem) e o atributo `style`;
2. para cada elemento e cada propriedade escolhe a declaração vencedora:
   `!important` em linha > `!important` de folha > `style` em linha >
   especificidade (ids, classes/atributos/pseudo-classes, tipos) > ordem;
3. propaga as propriedades herdadas do CSS (`color`, `font-size`,
   `font-weight`, `text-align`, `line-height`) para os descendentes;
4. agrupa os nós com o mesmo resultado num `style` e liga cada um por uma
   classe gerada `css_N`:

```fxs
fluxstyle 0.2;
style .css_1 { background: #f6f5fb; color: #1f2430; margin: 0px; }
style .css_2 { padding: 16px; background: #7454d8; color: #ffffff; }
```

Seletores aceitos: tipo, `*`, `.classe`, `#id`, `[attr]`, `[attr=v]`,
`~=`, `|=`, `^=`, `$=`, `*=`, `:first-child`, `:last-child`, `:only-child`,
`:root`, `:link`, `:any-link`, `:checked`, `:disabled`, `:not(composto)` e os
combinadores espaço, `>`, `+`, `~`. Um seletor com qualquer outra coisa
(`:hover`, `::before`, `:is()`...) é descartado inteiro, porque estados de
interação no FS são entradas (`self.hovered`), não seletores.

At-rules: `@media` vale quando combina com uma tela de 1024×768 clara
(`print`, `prefers-color-scheme: dark` e larguras incompatíveis ficam de fora);
`@supports` é aceito; o resto é ignorado. Variáveis `--x` definidas em regras
que valem para `html` ou `body` (`:root`, `html`, `body`) são expandidas em
`var(--x, padrão)`.

| CSS | FluxStyle |
| --- | --- |
| `width`, `height`, `min-*`, `max-*` | `width`, `height`, `minWidth`... (só `px`, `em`, `rem`, `pt`, `vw`, `vh`; `%` e `auto` ficam de fora) |
| `padding`, `margin` (1 a 4 valores) | `padding`, `margin` (o FS tem um valor só: usa o menor lado; margem negativa fica de fora) |
| `display: flex` + `flex-direction` + `gap` | `children: row(gap: ...)` ou `column(...)` |
| `display: grid` + `grid-template-columns` | `children: grid(columns: n, gap: ...)` |
| `align-items`, `justify-content`, `flex-wrap`, `flex-grow`/`flex` | `align`, `justify`, `wrap`, `grow` |
| `overflow` | `overflow` (`hidden`/`clip` → `clip`, `auto`/`scroll` → `scroll`) |
| `background-color`, `background` (a cor), `color`, `opacity` | `background`, `color`, `opacity` |
| `border`, `border-width`, `border-color`, `border-style: none`, `border-radius` | `borderWidth`, `borderColor`, `radius` |
| `font-size`, `font-weight`, `font`, `line-height`, `text-align` | `fontSize`, `fontWeight`, `lineHeight` (multiplicador), `textAlign` |

Cores: `#rgb`, `#rgba`, `#rrggbb`, `#rrggbbaa`, `rgb()`/`rgba()`, `hsl()`/`hsla()`,
`transparent` e 63 nomes comuns. Medidas em `em` usam o tamanho de fonte do
elemento; `rem` usa 16px.

Ajustes para o motor do AssisBrowser:

- `row` só é usado quando todos os filhos têm largura própria e não há texto
  solto; senão vira `column` (o motor ainda não calcula largura automática em
  linha);
- trechos em linha (`strong`, `span`, links dentro de texto) recebem só fundo,
  cor e peso;
- tamanho de fonte entre 1 e 256px, borda até 1024px, margem até 16384px,
  altura de linha até 16.

**Limite de blocos.** O conversor gera no máximo `webimport::style_limit()`
(40) blocos `style`, escolhendo os resultados usados por mais nós. Os nós
restantes ficam com o estilo padrão do navegador e entram em
`summary().merged`. O FS 0.2 aceita 60 flows, mas o `Program` atual estoura
depois do 42º (a tabela de flows reserva 4 inteiros por flow e usa 6); o
limite sobe quando isso for corrigido no repositório do FluxStyle.

## O que ainda não converte

- Animações e transições CSS (para SansSCript) e JavaScript (para AssisWeb):
  próximas etapas da fase 5.
- Larguras em `%`, `calc()`, `position`, `float`, `transform`, sombras,
  gradientes, imagens de fundo e fontes.
- Rádios, `input` de arquivo, `iframe` e mídia, que o HTDL 0.2 não tem.
- Modo leitura para páginas que não convertem bem.

Testes: `python3 tests/test-webimport.py`.
