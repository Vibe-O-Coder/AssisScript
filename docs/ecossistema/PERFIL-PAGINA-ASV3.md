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
32..65, nesta ordem:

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
| 51 | text_new | — | texto do evento, vazio (fase 3) |
| 52 | text_push | texto do evento, texto | 0 |
| 53 | text_push_int | texto do evento, int | 0 |
| 54 | text_push_bool | texto do evento, bool | 0 |
| 55 | text_size | texto do evento | bytes |
| 56 | text_equals | texto do evento, texto | bool |
| 57 | text_compare | texto do evento, texto | -1, 0 ou 1 (ordem dos bytes) |
| 58 | text_find | texto do evento, texto | índice do byte ou -1 |
| 59 | text_starts_with | texto do evento, texto | bool |
| 60 | text_ends_with | texto do evento, texto | bool |
| 61 | node_text | nó | texto do evento |
| 62 | node_value | nó (Input ou Textarea) | texto do evento |
| 63 | node_set_value | nó (Input ou Textarea), texto | 0 |
| 64 | state_get_text | texto | texto do evento ("" se não há) |
| 65 | state_set_text | texto, texto (palavra) | 0 |

O host valida cada texto (faixa dentro do segmento e UTF-8) antes de usá-lo.
Onde a tabela diz "texto", vale um literal do segmento ou um texto do evento.

### Texto do evento (fase 3)

`String`, `+`, `+=` e `"${...}"` numa página viram chamadas 51..54: o
compilador cria o texto com `text_new` e acrescenta partes com `text_push*`.
O texto do evento é um handle negativo, `-(requisição * 128 + índice + 1)`;
o host guarda os bytes numa arena própria que é zerada no começo de cada
evento (até 64 textos e 16 KiB por evento, até 4096 bytes por texto). Um handle
de outro evento ou fora da faixa é InvalidValue; passar da cota é
QuotaExceeded. Para guardar texto entre eventos, a página usa `set_text`,
`set_value` ou `state::set_text`.

Ajuste em relação à proposta ("texto na memória da VM"): a arena fica no host
e não nos 64 KiB de memória da VM. Assim a VM não ganha alocador nem coleta, o
texto nunca sobrevive ao evento e a cota é contada num lugar só.
Um nó é `geração * 2048 + índice + 1`; depois de recarregar a página, nós
antigos não valem mais. Um evento é o número da requisição que está rodando.

## Falhas de contrato

Uso errado da API para a página (estado -14 na VM) e o host guarda o motivo:
1 NotFound, 2 NodeGone, 3 WrongKind, 4 InvalidValue, 5 QuotaExceeded,
6 NotAllowed (o enum `WebError` tem a mesma ordem, a partir de 0). Uma página
que recebe um nó inválido não tem o que fazer com ele, e parar é mais seguro
do que seguir com um valor errado. Onde a página pode reagir, a API devolve
`Option` ou `Result` (fase 2): `document::find_by_id` devolve `Option<Node>`.

## Limites

Por página: 1024 nós, 64 chaves de estado (`[a-z][a-z0-9_.-]*`, até 64
bytes; o texto guardado com `state_set_text` é vazio ou `[a-z][a-z0-9-]*`, até
64 bytes), 64 KiB de texto e valores definidos pela página (até 4096 bytes
por nó), 64 KiB de texto original copiado do documento para `node_text` e
`node_value` (um nó acima de 4096 bytes dá QuotaExceeded ao ser lido), 64
textos e 16 KiB de texto por evento, 64 entradas e 16 KiB no console,
fila de 32 eventos. Foco só em controle focável e habilitado, e só durante um
evento do usuário.

## O que a página não pode fazer

Ler ou mudar geometria, layout, posição, ambiente ou apresentação; montar
HTML/HTDL a partir de texto; acessar rede, armazenamento, relógio, arquivos ou
processos. Rede e armazenamento entram na fase 5, no AssisBrowser, com
permissão por origem.
