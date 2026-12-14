# std/web — AssisWeb API v1 para scripts de página

Biblioteca opcional para páginas do AssisBrowser. Compile com
`--target page-asv2`; a saída é ASV3 ([contrato](ecossistema/PERFIL-PAGINA-ASV3.md)).
O compilador usa sempre a cópia embutida do SDK. Nomes em inglês, snake_case.

```assis
import "std/web.assis";

fn main() {
    state::set_int("count", 0);
    document::require_by_id("count").set_number(0);
}

fn increment(event: Event) {
    state::set_int("count", state::get_int("count") + 1);
    document::require_by_id("count").set_number(state::get_int("count"));
}
```

```htdl
<div type="button" on:click="increment">Add one</div>
```

Exemplo completo: [web-counter.assis](../exemplos/pages/web-counter.assis) e
[web-counter.htdl](../exemplos/pages/web-counter.htdl).

## Handlers

`main` roda uma vez, no evento Load. Qualquer função `fn nome(event: Event)`
pode ser ligada a um nó com `on:click="nome"`. Um `on:click` que não aponta
para um handler faz o host recusar a página ao carregar.

## Tipos (fora de namespace)

| Tipo | Uso |
|---|---|
| `Node` | Um nó do documento. `set_text(texto)`, `set_number(int)`, `set_hidden(bool)`, `set_disabled(bool)`, `is_hidden()`, `is_disabled()`, `is_checked()`, `focus()`, `kind(): NodeKind` |
| `Event` | O evento atual, válido só dentro do handler. `kind(): EventKind`, `target(): Node`, `prevent_default()` |
| `EventKind` | `Load`, `Click`, `Input`, `Change`, `Submit`, `Key`, `Focus`, `Blur`, `Toggle`, `Visibility` (fase 1 entrega Load e Click) |
| `NodeKind` | Tipos semânticos do HTDL 0.1 e 0.2 (`Button`, `Paragraph`, `Input`...); `Other` para tipos desconhecidos |

`set_text` nunca interpreta marcação: `"<div>"` aparece como texto.
`set_disabled` vale para botões, campos, `Select` e `Textarea`; `focus` também
para `Link`.

## Namespaces

| Namespace | Funções |
|---|---|
| `document` | `require_by_id(id): Node` |
| `state` | `get_int`, `set_int`, `get_bool`, `set_bool`, `remove` |
| `console` | `log`, `warn`, `error`, `log_number` |

O estado é lido pelo FluxStyle (`input x = state("count", 0)`); o SansSCript
anima a mudança. A página não mexe em geometria nem em estilo: ela muda
estado, texto e marcações, e o FS/SSC decidem a aparência e o movimento.

## Erros

Na fase 1, uso errado para a página com um motivo (NotFound, NodeGone,
WrongKind, InvalidValue, QuotaExceeded, NotAllowed) em vez de devolver código.
Ver o [contrato](ecossistema/PERFIL-PAGINA-ASV3.md#falhas-de-contrato).
