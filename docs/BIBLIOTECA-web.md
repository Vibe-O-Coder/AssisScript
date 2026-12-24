# std/web — AssisWeb API v1 para scripts de página

Biblioteca para páginas do AssisBrowser. Há dois jeitos de escrever uma
página, e os dois geram o mesmo ASV3 ([contrato](ecossistema/PERFIL-PAGINA-ASV3.md)):

- **AssisWeb (`.aw`)**, o jeito recomendado: um script parecido com JS,
  sem `fn main` e com a API em camelCase.
- **AssisScript de página (`.assis`)**: `import "std/web.assis"`, `fn main`
  e nomes snake_case. Continua aceito.

```assis
// contador.aw — o código no topo roda quando a página carrega.
state.setInt("count", 0);

function increment(event) {
    state.setInt("count", state.getInt("count") + 1);
    document.requireById("count").setNumber(state.getInt("count"));
}
```

```htdl
<div type="button" on:click="increment">Add one</div>
```

`assis build contador.aw -o contador.asv3` já compila para página (o
`--target page-asv2` é implícito). Exemplos completos:
[web-counter.aw](../exemplos/pages/web-counter.aw),
[web-counter.assis](../exemplos/pages/web-counter.assis) e
[web-counter.htdl](../exemplos/pages/web-counter.htdl).

## AssisWeb (`.aw`)

O compilador traduz o `.aw` para AssisScript de página antes de analisar,
então tipos, limites e falhas são os mesmos. O que muda:

| AssisWeb | Equivale a |
|---|---|
| código no topo do arquivo | corpo de `fn main` (evento Load); ter os dois é erro |
| `function f(a: int): int` | `fn f(a: int): int` |
| `function h(event)` (também `e`, `ev`, `evt`) | `fn h(event: Event)`; outros parâmetros pedem tipo |
| `const x = ...` dentro de funções e no topo | `val x = ...` |
| `const LIMIT = 5;` ou `= true;` no topo | constante global `int` ou `bool`, vista pelas funções |
| `===`, `!==` | `==`, `!=` |
| `document.requireById(id)`, `state.getInt(k)`, `console.log(t)`, `net.get(...)`, `storage.setInt(...)` | `document::require_by_id(id)`... |
| métodos em camelCase: `setText`, `setTextFrom`, `onClick`, `bodyTo`, `preventDefault`, `makeText`, `addNumber`... | os nomes snake_case abaixo |
| `import "std/web.assis"` | implícito |

`var` não existe (use `let` ou `const`). Valores que precisam durar entre
eventos ficam em `state`, como no resto da API: um `let` no topo é local do
carregamento. Ficam de fora, como no `.assis`: closures com captura,
objetos, arrays, `this`, `async` e `try`.

As tabelas abaixo usam os nomes snake_case; no `.aw` cada um vale também
em camelCase (`require_by_id` → `requireById`).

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
| `Node` | Um nó do documento. `on_click(handler)`, `clear_click()`, `set_text(texto)`, `set_number(int)`, `set_hidden(bool)`, `set_disabled(bool)`, `is_hidden()`, `is_disabled()`, `is_checked()`, `focus()`, `kind(): NodeKind`; classes: `add_class`, `remove_class`, `toggle_class(): bool`, `has_class(): bool`; estado do nó: `set_state(chave, int)`, `get_state(chave): int`, `remove_state(chave)` |
| `NodeList` | Resultado de `document::query_all`: `length()`, `at(i): Node`. Vale até o fim do evento |
| `Event` | O evento atual, válido só dentro do handler. `kind(): EventKind`, `target(): Node`, `prevent_default()`; em `NetDone`: `request()`, `status()`, `body_to(Text): int`; em `Timer`: `request()` é o id |
| `EventKind` | `Load`, `Click`, `Input`, `Change`, `Submit`, `Key`, `Focus`, `Blur`, `Toggle`, `Visibility`, `NetDone`, `Timer` (entregues hoje: Load, Click, NetDone e Timer) |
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
| `document` | `find_by_id(id): Option<Node>`, `require_by_id(id): Node`, `query_all(".classe" \| "#id" \| "*"): NodeList` |
| `state` | `get_int`, `set_int`, `get_bool`, `set_bool`, `remove` |
| `console` | `log`, `warn`, `error`, `log_number` |
| `net` | `get(url, handler): int`, `post(url, body: Text, handler): int`, `cancel(request)` |
| `timers` | `after(ms, handler): int`, `every(ms, handler): int` (ms ≥ 16), `cancel(id)` |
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

## Classes, estado por nó e temporizadores

```assis
// lista.aw
timers.every(1000, tick);

function select(event) {
    const items = document.queryAll(".item");
    for (let i = 0; i < items.length(); i++) { items.at(i).removeClass("selected"); }
    event.target().addClass("selected");
    event.target().setState("clicks", event.target().getState("clicks") + 1);
}

function tick(event) { state.setInt("seconds", state.getInt("seconds") + 1); }
```

As classes são as mesmas que os seletores `.nome` do FluxStyle usam, e o
estado do nó é lido com `state(chave, padrão, scope: node)`. A página não
muda estilo: o FS decide a aparência a partir das classes e do estado.
Limites: 16 classes e 8 chaves de estado por nó, 4 listas por evento, 16
temporizadores ([contrato](ecossistema/PERFIL-PAGINA-ASV3.md)).

## Criar e remover nós

```assis
// itens.aw (o head declara <div type="component" name="x-item" base="article">)
function add(event) {
    const item = document.requireById("list").append("x-item");
    item.addClass("fresh");
}

function clear(event) {
    const rows = document.queryAll(".fresh");
    for (let i = 0; i < rows.length(); i++) { rows.at(i).remove(); }
}
```

`node.append("x-nome")` põe uma cópia do componente como último filho e
devolve o nó novo; `node.remove()` tira o nó e o que está dentro dele. A
página nunca monta marcação: o navegador aplica a mudança no documento e o
HTDL revalida tudo. O conteúdo do nó novo aparece a partir do próximo evento.
Um `Node` guardado continua valendo quando outros nós entram ou saem; usar um
nó removido para a página (NodeGone).

## Cenas 3D: clique e repouso

```assis
// cena.aw: a scene #mesa tem um mundo do SansSCript
document.requireById("bola").onClick(chutar);
document.requireById("mesa").onRest(parou);

function chutar(event) { event.target().addClass("chutada"); }
function parou(event) { console.log("tudo parado"); }
```

`onClick` num `model` roda quando ele é clicado (pelo raio da câmera) ou
recebe Enter/Espaço com foco pelo teclado. `onRest`, só numa `scene`, roda cada
vez que o mundo físico dela fica em repouso depois de se mexer
(`EventKind.Rest`, alvo = a scene).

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
