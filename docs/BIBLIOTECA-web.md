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
pode ser ligada a um nó com `on:click="nome"` no HTDL, ou em tempo de execução
com `node.on_click(nome)` (e desligada com `node.clear_click()`). Handlers são
valores do tipo `fn(Event): void`; closures com captura não são aceitas, e o
contexto fica em `state`. Um `on:click` que não aponta
para um handler faz o host recusar a página ao carregar.

## Tipos (fora de namespace)

| Tipo | Uso |
|---|---|
| `Node` | Um nó do documento. `on_click(handler)`, `clear_click()`, `set_text(texto)`, `set_number(int)`, `set_hidden(bool)`, `set_disabled(bool)`, `is_hidden()`, `is_disabled()`, `is_checked()`, `focus()`, `kind(): NodeKind` |
| `Event` | O evento atual, válido só dentro do handler. `kind(): EventKind`, `target(): Node`, `prevent_default()`; em `NetDone`: `request()`, `status()`, `body_to(Text): int` |
| `EventKind` | `Load`, `Click`, `Input`, `Change`, `Submit`, `Key`, `Focus`, `Blur`, `Toggle`, `Visibility`, `NetDone` (entregues hoje: Load, Click e NetDone) |
| `NodeKind` | Tipos semânticos do HTDL 0.1 e 0.2 (`Button`, `Paragraph`, `Input`...); `Other` para tipos desconhecidos |
| `Text` | Texto montado pela página: `add(literal)`, `add_number(int)`, `add_text(Text)`, `length()`, `clear()`, `equals(literal)`. Criado com `make_text()`; vale até o fim do evento |
| `Option<T>` | `None` ou `Some(valor)` |
| `Result<T, E>` | `Ok(valor)` ou `Err(erro)` |
| `WebError` | `NotFound`, `NodeGone`, `WrongKind`, `InvalidValue`, `QuotaExceeded`, `NotAllowed` |

`node.set_text_from(t)` mostra um `Text`:

```assis
let line = make_text().add("Clicked ").add_number(state::get_int("count")).add(" times");
document::require_by_id("count").set_text_from(line);
```

`set_text` nunca interpreta marcação: `"<div>"` aparece como texto.
`set_disabled` vale para botões, campos, `Select` e `Textarea`; `focus` também
para `Link`.

## Namespaces

| Namespace | Funções |
|---|---|
| `document` | `find_by_id(id): Option<Node>`, `require_by_id(id): Node` |
| `state` | `get_int`, `set_int`, `get_bool`, `set_bool`, `remove` |
| `console` | `log`, `warn`, `error`, `log_number` |
| `net` | `get(url, handler): int`, `post(url, body: Text, handler): int`, `cancel(request)` |
| `storage` | `set_text(key, Text)`, `get_text(key, into: Text): bool`, `set_int`, `get_int` (0 se faltar), `remove` |

O estado é lido pelo FluxStyle (`input x = state("count", 0)`); o SansSCript
anima a mudança. A página não mexe em geometria nem em estilo: ela muda
estado, texto e marcações, e o FS/SSC decidem a aparência e o movimento.

## Rede e armazenamento

```assis
fn main() {
    storage::set_int("visits", storage::get_int("visits") + 1);
    net::get("/data.txt", loaded);
}

fn loaded(event: Event) {
    if (event.status() == 200) {
        let body = make_text();
        event.body_to(body);
        document::require_by_id("out").set_text_from(body);
    }
}
```

O navegador decide se o pedido sai (permissões por origem); recusado, o
handler recebe `status()` -1. -2 é erro de rede. A resposta chega como evento
`NetDone` e o corpo tem até 4096 bytes. No máximo 8 pedidos abertos e URLs de
até 2048 bytes; passar disso para a página (`QuotaExceeded`, `InvalidValue`).
`storage` é da origem da página: até 64 chaves de até 4096 bytes, e o
navegador grava as mudanças depois de cada evento.

## Erros, Option e Result

Quando a página pode reagir, a API devolve `Option` ou `Result`, e `?` devolve
cedo o `None` ou o `Err`:

```assis
fn rename(id: slice<byte>): Option<Node> {
    val node = document::find_by_id(id)?;
    node.set_text("Renamed");
    return new Option<Node>.Some(node);
}
```

As funções da própria página também podem devolver `Option` e `Result` de um
valor de um registrador (`int`, `bool`, `Node`, um enum sem dados). Uso errado
da API (um nó de outra geração, `focus` fora de um evento do usuário) continua
parando a página com o motivo no console. Ver o
[contrato](ecossistema/PERFIL-PAGINA-ASV3.md#falhas-de-contrato).
