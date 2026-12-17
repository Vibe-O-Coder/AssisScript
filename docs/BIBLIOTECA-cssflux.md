# CSS para FluxStyle

`std/cssflux.assis` lê folhas CSS comuns e escreve estilos FluxStyle
0.3. É a metade de estilos do conversor de páginas de
[`std/htmlstatic.assis`](BIBLIOTECA-htmlstatic.md), que resolve a
cascata e chama este módulo; ele também pode ser usado sozinho.

## Leitura: `Sheet`

`Sheet(max_rules, max_text)` guarda até `max_rules` regras e
`max_text` bytes de seletores e valores. `add(css)` lê uma folha e
`add_inline(css, node)` lê um atributo `style`, com especificidade
acima de qualquer seletor. Regras com vírgula viram uma regra por
seletor. Comentários são ignorados; blocos `@` (`@media`, `@font-face`,
`@import`) são pulados e contados em `dropped_rules()`.

Seletores aceitos: tipo, `*`, `.classe`, `#id`, `[atributo]`,
`[atributo=valor]`, `[atributo~=valor]`, `:first-child`,
`:last-child`, `:not(simples)`, descendente e filho (`>`). Um seletor
com `+`, `~`, pseudo-elementos ou estados (`:hover`, `:focus`) é
descartado inteiro, porque não descreve a página parada.

Cada declaração vira um par (posição, valor). Propriedades lidas:

| CSS | FluxStyle |
| --- | --- |
| `width`, `height`, `min-*`, `max-*` | `width`, `height`, `minWidth`… |
| `padding`, `margin` (primeiro valor, sem negativos) | `padding`, `margin` |
| `color`, `background`, `background-color` | `color`, `background` |
| `border`, `border-width`, `border-color`, `border-radius` | `borderWidth`, `borderColor`, `radius` |
| `opacity` | `opacity` (0 a 1) |
| `font`, `font-size`, `font-weight`, `line-height`, `text-align` | `fontSize`, `fontWeight`, `lineHeight`, `textAlign` |
| `display: flex/grid`, `flex-direction`, `gap`, `grid-template-columns` | `children: row(...)`, `column(...)`, `grid(columns: n, ...)` |
| `justify-content`, `align-items`, `flex-wrap`, `flex-grow`, `overflow` | `justify`, `align`, `wrap`, `grow`, `overflow` |
| `transform: translate/scale/rotate` | `offsetX`, `offsetY`, `scale`, `rotate` |

Comprimentos aceitam `px`, `em` e `rem` (16 px), `pt` e zero sem
unidade, em Q16.16. Cores aceitam `#rgb`, `#rgba`, `#rrggbb`,
`#rrggbbaa`, `rgb()`, `rgba()` e nomes CSS. Valores que o FS 0.3
recusaria são descartados e contados em `dropped_declarations()`:
tamanhos negativos, `scale` acima de 16, `text-align: justify` vira
`start`, rotação passa a ficar entre -360 e 360.

## Escrita: `Output`

`Output(capacity)` monta o texto FS: `header()`, `open_class(n)` para
`style .fsN {`, `property(posição, valor)`, `children(...)` e
`close()`. `failed()` informa estouro de capacidade e `content()`
empresta o resultado.

## Limites

Uma `Sheet` vem de quem a cria (o conversor de páginas usa 8 192
regras). `Output` aceita até 64 KiB. O FluxStyle 0.3 aceita 60 blocos
`style` e 480 saídas; quem gera os blocos deve ficar dentro disso.
