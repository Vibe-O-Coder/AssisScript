# searchsegments — índice por faixas de documentos

O [exemplo 71](../exemplos/71_search_index.assis) aceita `build-segmented`,
`apply-segmented` e `query-segmented and|or|phrase TEXTO [OFFSET]`.
Os dois comandos de escrita também aceitam o sufixo `-htdl`. Os lotes
conservam `ID<TAB>CONTEÚDO` e a remoção com ID sem texto. Envie as faixas
em ordem crescente. Dentro de uma faixa, os IDs podem vir em qualquer
ordem e a última operação sobre um ID prevalece.

Cada faixa cobre 4.096 IDs, começando em 1–4.096 e terminando em
61.441–65.535. São até 65.536 ocorrências e 4 MiB de termos por faixa.
O arquivo `webassis.asis` tem um cabeçalho de oito bytes
`41 53 49 53 01 10 00 00`, seguido por 16 frames de estrutura
[ASIX 1](BIBLIOTECA-searchindex.md) com IDs locais. O estado inicial do
FNV-1a de cada frame é `2166136261 XOR número_da_faixa`, com número
de 1 a 16. A leitura valida comprimento, ordem, normalização, ocorrências,
checksum de cada frame e EOF. O checksum cobre corrupção acidental.

A consulta libera uma faixa antes de abrir a próxima. Conserva apenas as
primeiras 256 posições globais, por frequência decrescente e ID crescente,
e entrega os resultados após verificar o arquivo completo. A escrita
completa usa o mesmo lock, flush, troca atômica e recuperação do índice
local. Um candidato interrompido fica em `webassis.asis.pending` e a
próxima escrita o descarta. `apply-segmented` recompõe um segmento por vez
e remove ocorrências obsoletas ao publicar. Um erro em uma faixa posterior
preserva o arquivo anterior.

`backup-segmented` publica `webassis.asis.bak` depois de validar o final do
arquivo e todos os 16 frames. `restore-segmented` aplica a mesma validação
antes de substituir o índice ativo. Os dois comandos processam uma faixa
por vez, usando o lock do corpus. `copy_snapshot(source, target)` oferece
essa cópia com os mesmos limites ao chamador que gerencia o destino
temporário e sua publicação.

O formato separado permite manter o ASIX 1 e o ASIS lado a lado.
`migrate-segmented` lê `webassis.asix` e publica `webassis.asis`.
`migrate-local` lê `webassis.asis` e publica `webassis.asix`.
As duas direções preservam o arquivo de origem, os IDs, os termos
normalizados, os ordinais e os offsets. Usam o mesmo lock do corpus
e validam o formato antes da troca. O código 2 indica cota do destino
excedida e conserva o índice anteriormente publicado.

A conversão mantém em memória um índice ASIX e uma faixa ASIS
por vez, além dos buffers do formato. Um ASIS pode exceder a
capacidade do destino ASIX. Reserve espaço em disco para a origem,
o destino anterior e o candidato enquanto durar a conversão.
Merge seletivo, compressão e perda física de energia continuam
pendentes.

`std/searchsegments.assis` oferece `part_of`, `local_id`, `new_part`,
`write_header`, `read_header`, `check_end`, `query`, `from_local`
e `to_local`.
`query` recebe um `File` posicionado no início, termos UTF-8, modo 1 a 3,
offset e buffer de `searchindex::Hit`. Um retorno negativo indica falha.
O [serviço HTTP local](BIBLIOTECA-searchservice.md) usa esse caminho
quando iniciado com `--segments`.
