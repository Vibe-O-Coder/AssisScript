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
| `Node` | Um nó do documento. `set_text(texto)`, `get_text(): String`, `value(): String` e `set_value(texto)` (só `Input` e `Textarea`), `set_number(int)`, `set_hidden(bool)`, `set_disabled(bool)`, `is_hidden()`, `is_disabled()`, `is_checked()`, `focus()`, `kind(): NodeKind` |
| `Event` | O evento atual, válido só dentro do handler. `kind(): EventKind`, `target(): Node`, `prevent_default()` |
| `EventKind` | `Load`, `Click`, `Input`, `Change`, `Submit`, `Key`, `Focus`, `Blur`, `Toggle`, `Visibility` (fase 1 entrega Load e Click) |
| `NodeKind` | Tipos semânticos do HTDL 0.1 e 0.2 (`Button`, `Paragraph`, `Input`...); `Other` para tipos desconhecidos |
| `Option<T>` | `None` ou `Some(valor)` |
| `Result<T, E>` | `Ok(valor)` ou `Err(erro)` |
| `String` | Texto montado durante o evento (fase 3). `push`, `push_int`, `push_bool`, `size`, `is_empty`, `equals`, `compare`, `find`, `contains`, `starts_with`, `ends_with`. Vale onde a API pede texto |
| `WebError` | `NotFound`, `NodeGone`, `WrongKind`, `InvalidValue`, `QuotaExceeded`, `NotAllowed` |

`set_text` nunca interpreta marcação: `"<div>"` aparece como texto.
`set_disabled` vale para botões, campos, `Select` e `Textarea`; `focus` também
para `Link`.

## Namespaces

| Namespace | Funções |
|---|---|
| `document` | `find_by_id(id): Option<Node>`, `require_by_id(id): Node` |
| `state` | `get_int`, `set_int`, `get_bool`, `set_bool`, `get_text`, `set_text`, `remove` |
| `console` | `log`, `warn`, `error`, `log_number` |

O estado é lido pelo FluxStyle (`input x = state("count", 0)`); o SansSCript
anima a mudança. A página não mexe em geometria nem em estilo: ela muda
estado, texto e marcações, e o FS/SSC decidem a aparência e o movimento.

## Texto dinâmico (fase 3)

```assis
fn greet(event: Event) {
    val name = document::require_by_id("name").value();
    val n = state::get_int("visits") + 1;
    state::set_int("visits", n);
    document::require_by_id("hello").set_text("Hi, ${name}! Visit ${n}");
    let log: String = "visits: ";
    log += "${n}";
    console::log(log);
}
```

`+`, `+=` e `"${...}"` montam um `String`; `${}` aceita texto, `int` e `bool`.
Uma variável que vai receber `+=` precisa ser declarada `String`
(`let s: String = "..."`), como no AssisScript nativo. `get_text()` devolve o
último texto posto por `set_text`, ou o texto do documento (com o dos filhos).

Um `String` de página vale só durante o evento que o criou: o host guarda até
64 textos e 16 KiB por evento, até 4096 bytes cada, e passar disso para a
página com QuotaExceeded. Para guardar texto, use `set_text`, `set_value` ou
`state::set_text`, que aceita uma palavra curta (vazia ou `[a-z][a-z0-9-]*`,
até 64 bytes, como `home` ou `dark`); `set_int` na mesma chave apaga a
palavra.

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
