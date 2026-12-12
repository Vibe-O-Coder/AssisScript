# crawlfrontier

`Frontier(capacity, interval)` admite de 1 a 4.096 endereços HTTP(S) com
até 2.048 bytes, sob um único proprietário. Os prazos usam milissegundos
não negativos em uma base de tempo monotônica fornecida pelo host.
Retomar checkpoint exige a mesma base lógica de tempo.

- `enqueue(url, due)` retorna a identidade da chave canônica. Normaliza
  caixa do host e protocolo, ponto final DNS, porta padrão, escapes
  maiúsculos, caminho vazio e segmentos de ponto literais. Descarta o
  fragmento. Preserva query, ordem de seus parâmetros e escapes no caminho.
- `claim(now)` escolhe o primeiro trabalho vencido. Aceita uma única
  requisição por hostname entre protocolos e portas, com intervalo mínimo
  entre partidas. A tentativa faz parte do ticket.
- `allowed(job, body, agent)` aplica `robots.txt` ao caminho e à query de
  um ticket em curso. O host fornece o corpo da origem correspondente.
- `finish(job, now, retry)` libera o hostname. Falhas transitórias
  reagendam em backoff exponencial, com até cinco tentativas. Conclusões
  ficam na fila para deduplicação até o host trocar o conjunto de trabalho.

`write(file)` grava um checkpoint binário versionado com checksum.
`read(file)` valida o arquivo inteiro em uma fila nova. Fila, ordem,
tentativas e intervalo entre partidas sobrevivem ao restart. Trabalho em
curso volta à fila com ticket novo quando ainda há tentativa disponível.
O host deve gravar em arquivo temporário exclusivo, sincronizar, fechar e
substituir o checkpoint ativo se a gravação tiver sucesso. Instâncias e
tickets são locais a essa fila. O formato detecta corrupção acidental.

A biblioteca fornece agendamento offline. O broker de rede ainda deve
validar DNS, IP, TLS, redirects e o resultado de robots antes de buscar
páginas. Cache de robots, HTTP, sitemap, reindexação, equivalência de
literais IPv6 e segurança contra perda física de energia seguem abertos.
