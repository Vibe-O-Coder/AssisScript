# std/webpage — host do AssisWeb API v1

Biblioteca opcional, namespace `webpage`. Roda uma página ASV3
([contrato](ecossistema/PERFIL-PAGINA-ASV3.md)) sobre um documento HTDL
validado. Não é sandbox de processo; nunca executa código nativo da página.
Depende de `pagevm` e `htdl`.

| Método de `Page` | O que faz |
|---|---|
| `init(instance, origin)` | Abre a página vazia. |
| `load(document, code, frames, fuel, calls)` | Copia uma projeção limitada do documento (tipo, hidden/disabled/checked, id, on:click, texto original e `value`) e enfileira o Load. 0 ok, -1 inválido, -4 memória, -9 fechada, -15 não é ASV3, -16 on:click sem handler. |
| `click(index)` | Enfileira um clique: 0 ok, 1 fila cheia, 2 nó sem handler ou desabilitado. |
| `tick(max_work)` / `settle(max_ticks)` | Roda a fila em fatias limitadas. |
| `find(id)`, `kind`, `is_hidden`, `is_disabled`, `is_checked` | Leitura do estado projetado. |
| `text_size(index)`, `text_byte(index, at)` | Texto definido pela página (-1 = original do documento). |
| `value_size(index)`, `value_byte(index, at)` | Valor de `Input`/`Textarea` posto pela página ou pelo usuário (-1 = o do documento). |
| `set_value(index, texto)` | O usuário digitou: 0 ok, 3 tipo errado, 4 UTF-8 inválido, 5 acima de 4096 bytes ou da cota. |
| `state(key)` | Valor de estado para o FluxStyle. |
| `state_text_size(key)`, `state_text_byte(key, at)` | Palavra guardada com `state::set_text` (-1 = chave ausente). |
| `console_count`, `console_level`, `console_size`, `console_byte` | Console da aba. |
| `failure()`, `focused()`, `default_prevented()`, `close()` | Falha de contrato, foco e encerramento. |

Textos do evento (fase 3) ficam numa arena da `Page` zerada a cada evento.
O documento do chamador só é lido durante `load`; toda mudança fica nas
tabelas da própria `Page`. Recarregar aumenta a geração e invalida nós antigos.
O teste de referência é `tests/test-assisweb.py`.
