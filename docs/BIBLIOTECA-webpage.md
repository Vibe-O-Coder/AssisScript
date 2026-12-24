# std/webpage — host do AssisWeb API v1

Biblioteca opcional, namespace `webpage`. Roda uma página ASV3
([contrato](ecossistema/PERFIL-PAGINA-ASV3.md)) sobre um documento HTDL
validado. Não é sandbox de processo; nunca executa código nativo da página.
Depende de `pagevm` e `htdl`.

| Método de `Page` | O que faz |
|---|---|
| `init(instance, origin)` | Abre a página vazia. |
| `load(document, code, frames, fuel, calls)` | Copia uma projeção limitada do documento (tipo, hidden/disabled/checked, id, on:click) e enfileira o Load. 0 ok, -1 inválido, -4 memória, -9 fechada, -15 não é ASV3, -16 on:click sem handler. |
| `click(index)` | Enfileira um clique: 0 ok, 1 fila cheia, 2 nó sem handler ou desabilitado. |
| `tick(max_work)` / `settle(max_ticks)` | Roda a fila em fatias limitadas. |
| `find(id)`, `kind`, `is_hidden`, `is_disabled`, `is_checked` | Leitura do estado projetado. |
| `text_size(index)`, `text_byte(index, at)` | Texto definido pela página (-1 = original do documento). |
| `state(key)` | Valor de estado para o FluxStyle. |
| `console_count`, `console_level`, `console_size`, `console_byte` | Console da aba. |
| `failure()`, `focused()`, `default_prevented()`, `close()` | Falha de contrato, foco e encerramento. |
| `pending_request()` | Próximo pedido de rede feito pela página (id), ou -1. Cada pedido sai uma vez. |
| `request_method`, `request_url_size/byte`, `request_body_size/byte` | Método (0 GET, 1 POST), URL e corpo do pedido. |
| `deliver_response(request, status, body)` | Enfileira `NetDone`: 0 ok, 1 fila cheia, 2 pedido desconhecido, já respondido ou cancelado. Status -1 = recusado pelas permissões. |
| `storage_put(key, value)` | Carrega um valor salvo da origem (antes de rodar a página). |
| `storage_slots`, `storage_flags`, `storage_key_*`, `storage_value_*`, `storage_clean()` | Leitura das mudanças: bit 1 mudou, bit 2 removido; `storage_clean` limpa depois de salvar. |
| `class_count(n)`, `class_size(n, i)`, `class_byte(n, i, at)` | Classes atuais do nó, para os seletores do FluxStyle. |
| `classes_changed(n)`, `node_state(n, chave)`, `node_state_changed(n)`, `clean_changes()` | O que a página mudou desde o último `clean_changes`. |
| `advance(agora_ms)`, `timer_count()` | Passa o relógio e enfileira os `Timer` vencidos (devolve quantos). |
| `rest(n)`, `has_rest(n)` | O mundo da scene `n` ficou em repouso: enfileira o `Rest` (0 ok, 1 fila cheia, 2 sem `onRest`). |
| `change_count()`, `change_kind()` | Nós que a página quer criar (1) ou remover (2), em ordem. |
| `change_patch(documento)` | `htdl::Patch` da primeira mudança; o navegador prepara e confirma o fonte novo. |
| `change_applied(documento)` | Mudança entrou no documento: os nós mudam de posição, os handles da página continuam valendo. 0 ok, -1 não bate (recarregar). |
| `change_rejected()` | O HTDL não validou: desfaz a mudança na página e registra um erro no console. |

Os índices do lado do navegador são posições no documento (ordem de
`htdl::query`). A página guarda nós por *slot*, então `append` e `remove`
não invalidam os nós que ela já tem.

O documento do chamador só é lido durante `load`; toda mudança fica nas
tabelas da própria `Page`. Recarregar aumenta a geração e invalida nós antigos.
A `Page` não abre conexões nem arquivos: quem busca a resposta e grava o
armazenamento é o navegador, depois de checar as permissões da origem.
O teste de referência é `tests/test-assisweb.py`.
