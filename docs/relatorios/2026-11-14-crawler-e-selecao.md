# M3, M7 e M8 | Seleção em campos e fila do rastreador

14/11/2026, America/Fortaleza. Base pública `63960ce`, branch de trabalho
`work/ecosystem-2026-11-12`. Critérios E04-04 e E10-02. A régua passa de
**58,50% a 58,80%**, com **0/5 gates**. E10-02 ganha nível 1 com o primeiro
agendador persistente e a aplicação de regras ao ticket. O próximo nível
depende de rastreamento executável integrado ao broker.

## Seleção e verificação visual

Campos HTDL editáveis aceitam seleção por arraste entre grafemas, incluindo
arraste reverso e soltura além dos limites do campo. O Frame publica o
intervalo ao soltar. Perda de captura cancela o gesto. O mesmo commit
mantém valor, foco, raster e MSAA coerentes. O teste cobre replay, abort,
perda de captura e substituição da seleção por nova entrada.
[Perfil de edição](../ecossistema/PERFIL-EDICAO-LOCAL-V1.md).

O oráculo GDI verificou dez superfícies em Windows x64. Rasters dos
modos otimizado e de referência coincidiram byte a byte. A reprodução
inclui leitura e seleção conservada a 200%, movimento de um painel com
o painel vizinho preservado, checkbox, formulário validado e seleção
de `Júlia` por arraste. [Matriz e hashes](../ecossistema/evidencias/frontier-2026-11-14/visual.json) ·
[Seleção a 200%](../ecossistema/evidencias/frontier-2026-11-14/editing-drag.png).

O Desktop confirmou por MSAA foco de Tab, texto `Júlia`, número `-3` e
chegada ao botão Validar na demo da base. A captura da janela expirou
duas vezes. A abertura do Narrador também expirou. Permanecem em aberto
leitor de tela real, captura de desktop, IME, escala do sistema, troca de
monitor, fluidez percebida do SSC e realce durante o arraste. O zoom
verificado aplica-se ao texto. A demo com worker encerrou com código 5
no executor desta rodada, antes da captura. A leitura sem worker e os
dois modos de apresentação foram exercitados no mesmo candidato.

## Rastreamento

O código em AssisScript normaliza URLs, deduplica chaves, limita cada
hostname a um ticket em curso e separa as partidas por intervalo mínimo,
inclusive entre protocolos e portas. O checkpoint verificado repõe
trabalho em curso após restart, com uma nova tentativa. Um arquivo
parcial ou corrompido deixa a fila receptora disponível para nova carga.
O módulo de regras aplica grupos, precedência, escapes e curingas ao
caminho e à query de um ticket. [Fila](../BIBLIOTECA-crawlfrontier.md) ·
[Perfil robots.txt](../BIBLIOTECA-robots.md).

Os testes reproduzem o restart em outro processo, verificam o formato
por um decodificador Python independente e cobrem truncamento, checksum,
bytes excedentes, backoff e tickets antigos. A suíte robots compara
curingas contra expressões regulares e verifica precedência, escapes e
cotas. Ambos os modos do compilador executaram as fixtures. O crawler
ainda precisa de broker com DNS/IP/TLS e redirects, cache de robots,
coleta, sitemap e integração com reindexação. A próxima unidade deve
conectar a fila a um transporte controlado e auditar IP em cada salto.

## Build, verificação e publicação

O candidato Windows x64 foi reconstruído com os recursos do executável.
Os fontes do compilador Linux x64 são os mesmos da revisão do ELF já
validado `48a18b7`. O VSIX alpha.15 combina os binários x64 com as
bibliotecas atuais. Ele foi instalado num perfil isolado do VS Code.
A verificação conferiu 71 arquivos e executou 16 casos do compilador no
pacote extraído e os mesmos 16 no perfil instalado. O serviço WSL recusou
acesso nesta sessão. macOS e
ARM64 ficam fora da execução nativa desta rodada. A emissão da demo
editável e da fila foi feita para os cinco destinos. O instalador Windows
passou em quatro casos de locks e numa instalação e remoção em prefixo
isolado, com 39 bibliotecas opcionais selecionadas. A instalação executou
formulários, busca e fila. [Fila integral](../ecossistema/FILA-M0-M1.md).

No Windows, as suítes de seleção, apresentação, busca e fila concluíram
123 testes, com duas omissões explícitas. Os 76 exemplos e as duas
saídas do RPG passaram. A extensão passou em 34 testes JavaScript. A
matriz Node conjunta sofreu `spawnSync EPERM` ao chamar o compilador.
A suíte HTTP passou em sete testes e recusou o certificado local com
erro de transporte `-4`, enquanto o oráculo esperava o código TLS `-5`.
O corpus de referência manteve 57 arquivos íntegros e 16 cenários
sem execução. [Exemplos](../ecossistema/evidencias/frontier-2026-11-14/examples-windows.json).

Comandos de reprodução:

```text
python tests/test-frame-editing.py
python tests/test-robots.py
python tests/test-crawlfrontier.py
python tools/check-frame-visual.py --without-worker --output build/session/visual-20261114
python tools/validate-examples.py --output build/session/examples-20261114.json
python tools/generate-install-manifest.py --check
python tools/report-ecosystem-progress.py --check
```

O destino é a [branch de trabalho](https://github.com/Vibe-O-Coder/AssisScript/tree/work/ecosystem-2026-11-12).
O push ao GitHub falhou ao conectar via proxy local. O conector retornou
HTTP 403 ao gravar o primeiro blob. A branch remota foi conferida em
`63960ce`, com **58,50%**. A implementação, antes deste adendo, está no
commit local `644958b`. Os commits e os binários ficam disponíveis no
bundle Git para publicação quando houver acesso de escrita.
