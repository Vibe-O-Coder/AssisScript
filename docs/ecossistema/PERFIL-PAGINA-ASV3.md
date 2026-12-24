# ASV3 — perfil de página do AssisWeb API v1

Versão do formato: **3**, API **assisweb_v1**. Data: 14/12/2026. Estende o
[perfil ASV2](PERFIL-PAGINA-ASV2.md); ASV1 e ASV2 continuam aceitos e
inalterados. A API para quem escreve páginas está em
[BIBLIOTECA-web.md](../BIBLIOTECA-web.md); o host, em
[BIBLIOTECA-webpage.md](../BIBLIOTECA-webpage.md).

## Quando o compilador emite ASV3

`assis build pagina.assis --target page-asv2 -o pagina.asv3` emite ASV3 quando a
página importa `std/web.assis`. Sem esse import, a saída é ASV2 como antes.
O SDK (`std/page.assis`, `std/web.assis` e `std/web/*.assis`) é sempre a
cópia embutida no compilador (`src/page_sdk.inc`, gerada por
`tools/prepare-page-sdk.py`), tanto no `build` quanto no worker de
compilação. Instalar ou editar esses arquivos em disco não muda a página.

## O que muda em relação ao ASV2

- **Textos literais.** `"..."` vira um recorte de um segmento de dados somente
  leitura. Um texto ocupa um registrador: `(offset << 32) | tamanho`. Textos
  iguais são guardados uma vez. Página não monta texto em tempo de execução
  (isso é a fase 3, `String` dinâmica).
- **Tipos de valor.** `value struct` com um único campo `int`/`bool` (como
  `Node` e `Event`) e enums sem dados (como `EventKind`) ocupam um registrador.
  Métodos de `value struct` são chamadas diretas.
- **`match`** sobre enums sem dados, com `_`.
- **Pares (fase 2).** Um enum em que cada variante carrega no máximo um campo
  de um registrador (`Option<Node>`, `Result<int, WebError>`) ocupa dois
  registradores: tag e conteúdo. Vale para locais, argumentos, retorno,
  `match` e `?`. Enums genéricos são aceitos; cada instância é checada.
  Uma função de página tem até 8 registradores de argumento (um par conta 2);
  `main` não retorna par.
- **32 registradores por frame** (ASV2: 16) e até 24 locais por função
  (ASV2: 8). Temporários e variáveis que guardam texto literal não gastam
  registrador.
- **Handlers exportados.** Toda função de nível superior com um único
  parâmetro `Event` e retorno `void` (exceto `main`) é exportada pelo nome.
  O HTDL liga um nó a ela com `on:click="nome"`.

## Layout

Little-endian, sem padding nem ponteiros:

| Bytes | Campo |
|---|---|
| 0..3 | `ASV3` |
| 4..7 | u32 quantidade de instruções |
| 8..11 | u32 instrução de entrada (`main`) |
| 12..15 | u32 bytes de memória (igual ao tamanho do texto) |
| 16..19 | u32 bytes do segmento de texto |
| 20..23 | u32 quantidade de exports |
| 24.. | instruções, 8 bytes cada, como no ASV2 |
| depois | segmento de texto (inicializa a memória da VM) |
| depois | exports: u32 pc, u8 tamanho do nome (1..64), nome ASCII |

A chamada (op 10) aceita até 8 registradores de argumento (`c` ≤ 7). O
retorno (op 11) com `c = 1` devolve dois registradores (`a`, `a+1`) para o
destino e o seguinte; sem chamador, ou com destino no último registrador, a VM
para com estado -13.

O arquivo inteiro tem no máximo 256 KiB. Nomes de export são únicos e o pc
aponta para o início de uma função.

## Imports

Os imports ASV2 (1..8, `htdl_v1`) continuam iguais. A API web usa os números
32..49, nesta ordem:

| Nº | Import | Args | Resultado |
|---|---|---|---|
| 32 | document_find_by_id | texto | nó |
| 33 | node_set_text | nó, texto | 0 |
| 34 | node_set_number | nó, int | 0 |
| 35 | node_set_hidden | nó, bool | 0 |
| 36 | node_set_disabled | nó, bool | 0 |
| 37 | node_is_hidden | nó | bool |
| 38 | node_is_disabled | nó | bool |
| 39 | node_is_checked | nó | bool |
| 40 | node_focus | nó | 0 |
| 41 | node_kind | nó | tipo HTDL (0 = desconhecido) |
| 42 | event_kind | evento | EventKind |
| 43 | event_target | evento | nó |
| 44 | event_prevent_default | evento | 0 |
| 45 | state_get | texto | int |
| 46 | state_set | texto, int | 0 |
| 47 | state_remove | texto | 0 |
| 48 | console_write | nível 0..2, texto | 0 |
| 49 | console_write_number | nível, int | 0 |
| 50 | document_query_by_id | texto | nó, ou 0 se não existe (fase 2) |
| 51 | text_new | — | Text (fase 3) |
| 52 | text_append | Text, texto | 0 |
| 53 | text_append_number | Text, int | 0 |
| 54 | text_append_text | Text, Text | 0 |
| 55 | text_length | Text | bytes |
| 56 | text_clear | Text | 0 |
| 57 | node_set_text_from | nó, Text | 0 |
| 58 | text_equals | Text, texto | bool |
| 59 | node_set_click | nó, handler | 0 (fase 4) |
| 60 | node_clear_click | nó | 0 |

O host valida cada texto (faixa dentro do segmento e UTF-8) antes de usá-lo.
Um nó é `geração * 2048 + índice + 1`; depois de recarregar a página, nós
antigos não valem mais. Um evento é o número da requisição que está rodando.

## Falhas de contrato

Uso errado da API para a página (estado -14 na VM) e o host guarda o motivo:
1 NotFound, 2 NodeGone, 3 WrongKind, 4 InvalidValue, 5 QuotaExceeded,
6 NotAllowed (o enum `WebError` tem a mesma ordem, a partir de 0). Uma página
que recebe um nó inválido não tem o que fazer com ele, e parar é mais seguro
do que seguir com um valor errado. Onde a página pode reagir, a API devolve
`Option` ou `Result` (fase 2): `document::find_by_id` devolve `Option<Node>`.

## Texto montado em tempo de execução (fase 3)

`Text` é um texto que o host guarda para a página. A página monta o texto com
`make_text().add(...).add_number(...)` e o mostra com `node.set_text_from(t)`.
Um `Text` vale até o fim do evento (ou do `main`) que o criou: o handle é
`requisição * 16 + posição + 1`, e usar um handle de outro evento para a
página com NodeGone. Para guardar algo entre eventos, use `state`. A memória
da VM continua só com os textos literais.

## Handlers como valores (fase 4)

Um handler `fn nome(event: Event)` pode ser usado como valor do tipo
`fn(Event): void`: guardado em local, passado como argumento e entregue ao host
com `node.on_click(handler)`. O valor é um registrador com o índice do handler
na tabela de exports; o host recusa índice fora da tabela (InvalidValue). A
página não chama um valor de função diretamente, e closures com captura não
entram no perfil: o que a closure capturaria fica em `state` ou num `Text` do
evento. Assim o contexto de cada handler continua visível ao FluxStyle.

## Limites

Por página: 1024 nós, 64 chaves de estado (`[a-z][a-z0-9_.-]*`, até 64
bytes), 64 KiB de texto definido pela página, 64 entradas e 16 KiB no console,
fila de 32 eventos, 16 `Text` por evento com até 4096 bytes cada. Foco só em controle focável e habilitado, e só durante um
evento do usuário.

## O que a página não pode fazer

Ler ou mudar geometria, layout, posição, ambiente ou apresentação; montar
HTML/HTDL a partir de texto; acessar rede, armazenamento, relógio, arquivos ou
processos. Rede e armazenamento entram na fase 5, no AssisBrowser, com
permissão por origem.

## Rede e armazenamento (fase 5)

A política fica no AssisBrowser (`motor/rede.assis`, `motor/armazenamento.assis`):
mesma origem é livre; outra origem só com `<div type="permission" net="...">`
no documento e a decisão da pessoa guardada no perfil. O `Page` só guarda os
pedidos e entrega as respostas; ele nunca abre conexão nem arquivo.

### Imports

| Nº | Import | Args | Resultado |
|---|---|---|---|
| 61 | net_get | texto (URL) | pedido (> 0) |
| 62 | net_post | texto (URL), Text (corpo) | pedido |
| 63 | net_on_done | pedido, handler | 0 |
| 64 | net_cancel | pedido | 0 |
| 65 | event_request | evento | pedido do NetDone (0 em outros eventos) |
| 66 | event_status | evento | status HTTP; -1 NotAllowed, -2 erro de rede, -3 cancelado |
| 67 | event_body_to | evento, Text | bytes acrescentados ao Text (até 4096) |
| 68 | storage_set_text | texto (chave), Text | 0 |
| 69 | storage_get_text | texto (chave), Text | 1 se achou (o valor é acrescentado), 0 se não |
| 70 | storage_set_int | texto (chave), int | 0 |
| 71 | storage_get_int | texto (chave) | int (0 se não existe) |
| 72 | storage_remove | texto (chave) | 0 |

URL: até 2048 bytes, UTF-8, sem espaços; relativa resolve contra o documento.
Chaves de armazenamento seguem a regra das chaves de `state`. Até 8 pedidos
abertos por página (QuotaExceeded além disso).

### Evento NetDone

`EventKind.NetDone` (tag 10) chega pela mesma fila dos cliques e roda o handler
passado no pedido: `net::get(url, on_done)` chama `net_get` e depois `net_on_done`, que guarda o
índice do handler (`fn(Event): void`, fase 4) junto com o pedido. Dentro dele,
`event.request()`, `event.status()` e `event.body_to(t)` leem a resposta. O
corpo só é lido dentro desse evento.

### Interface do Page para o navegador

- `pending_request(): int` devolve o próximo pedido novo (ou -1) e o marca como
  entregue ao navegador; `request_method`, `request_url_size/byte`,
  `request_body_size/byte` leem os dados.
- `deliver_response(request, status, body)` enfileira o NetDone. Pedido
  desconhecido, já respondido ou cancelado é ignorado (devolve 2).
- Armazenamento: o navegador carrega os valores da origem com
  `storage_put(key, value)` antes do `load`, e depois de cada `tick` lê
  `storage_slots()`/`storage_flags(i)` para gravar no perfil (cota de
  5 MiB por site no navegador; o `Page` guarda até 64 chaves com 4096 bytes).

## Classes, estado por nó, listas e temporizadores (fase 6a)

Com `std/web` o perfil aceita até 256 funções (128 no ASV2), porque o SDK
já ocupa perto de 100.

| Nº | Import | Args | Resultado |
|---|---|---|---|
| 73 | node_add_class | nó, texto (classe) | 0 |
| 74 | node_remove_class | nó, texto | 0 |
| 75 | node_toggle_class | nó, texto | 1 se ficou, 0 se saiu |
| 76 | node_has_class | nó, texto | 1/0 |
| 77 | node_state_get | nó, texto (chave) | int (0 se não existe) |
| 78 | node_state_select | nó, texto (chave) | entrada, válida só no evento (cria se faltar) |
| 79 | node_state_write | entrada, int | 0 |
| 80 | node_state_remove | nó, texto (chave) | 0 |
| 81 | document_query_all | texto (`.classe`, `#id` ou `*`) | lista, válida só no evento |
| 82 | list_length | lista | int |
| 83 | list_at | lista, índice | nó |
| 84 | timer_after | ms, handler | id do temporizador |
| 85 | timer_every | ms (≥ 16), handler | id |
| 86 | timer_cancel | id | 0 |

Classe: `[a-z0-9_-]`, 1 a 32 bytes; 256 nomes por página e 16 por nó. Estado
por nó: chaves com a regra de `state`, 8 por nó e 512 por página. Listas: 4
por evento, até 256 nós, na ordem do documento. Temporizadores: 16 ao mesmo
tempo, até 24 h. `EventKind.Timer` (tag 11) roda o handler; `event.request()`
devolve o id e `event.target()` o documento. Índice fora da lista, nome
inválido e seletor desconhecido param a página com InvalidValue; limites, com
QuotaExceeded.

O `Page` expõe ao navegador `class_count/size/byte(n, i)`, `classes_changed(n)`,
`node_state(n, chave)`, `node_state_changed(n)`, `clean_changes()`,
`advance(agora_ms)` (enfileira os `Timer` vencidos) e `timer_count()`.

## Criar e remover nós (fase 6b)

| Nº | Import | Args | Resultado |
|---|---|---|---|
| 87 | node_append | nó (pai), texto (componente `x-...`) | nó novo |
| 88 | node_remove | nó | 0 |

A página nunca escreve marcação. `append` só aceita o nome de um componente
declarado no documento (`<div type="component" name="x-...">`, HTDL 0.4 ou
mais nova) e o põe como último filho. `remove` tira o nó e tudo dentro dele.
O host guarda essas mudanças numa fila (16) e o navegador aplica cada uma ao
fonte com `htdl::Patch`, que revalida o documento inteiro.

Os nós ficam em posições estáveis (*slots*): um `Node` guardado pela página
continua valendo depois que outros nós entram ou saem. O nó novo já pode
receber classes, estado, texto e handler no mesmo evento; o conteúdo dele
aparece para a página a partir do evento seguinte.

Falhas: nome fora de `x-[a-z0-9][a-z0-9-]*` = InvalidValue; pai dentro de uma
cópia de componente, o próprio componente, ou nó ainda não aplicado =
WrongKind; tirar o documento, `head`, `body` ou um pedaço de dentro de um
componente = WrongKind; fila cheia ou mais de 1024 nós = QuotaExceeded; usar
um nó removido = NodeGone.

O `Page` expõe ao navegador `change_count()`, `change_kind()` (1 append, 2
remove), `change_patch(documento)`, `change_applied(documento)` (0 ok, -1 o
documento não bate: recarregue a página) e `change_rejected()` (o HTDL não
validou, por exemplo componente desconhecido: o nó novo conta como removido,
o removido volta, e o console recebe um erro).

## Mundo da cena em repouso (FS/SSC 1.0)

| Nº | Import | Args | Resultado |
|---|---|---|---|
| 89 | node_set_rest | nó (scene), handler | 0 |
| 90 | node_clear_rest | nó (scene) | 0 |

`scene.onRest(handler)` roda o handler (`EventKind.Rest`, tag 12) cada vez
que o mundo do SansSCript ligado à scene fica em repouso depois de se mexer;
`event.target()` é a scene. Em outro tipo de nó = WrongKind. O `Page` expõe ao
navegador `rest(posição)` (0 enfileirado, 1 fila cheia, 2 sem handler) e
`has_rest(posição)`.
