> **Continuação de 14/12/2026 — etapa 4: motor do navegador no AssisBrowser.**
> O motor de página (`flowpage`, `motionpage`, `page*`, `frame*`, `viewer`,
> `reader`, `window`) tem fonte oficial em `std/` do
> [AssisBrowser](https://github.com/Vibe-O-Coder/AssisBrowser). A cópia em
> `stdlib/` continua aqui para os exemplos e testes, e é atualizada com
> `python3 tools/sync-ecosystem.py --apply` (checkout em `../AssisBrowser` ou
> `ASSISBROWSER_ROOT`). Os providers nativos (`providers/`) seguem neste
> repositório por enquanto.

> **Continuação de 13/12/2026 — etapa 3: repositórios próprios.**
> HTDL, FluxStyle e SansSCript agora têm fonte oficial nos repositórios
> [Hypertext-Div-Language-HTDL-](https://github.com/Vibe-O-Coder/Hypertext-Div-Language-HTDL-),
> [FluxStyle-FS-](https://github.com/Vibe-O-Coder/FluxStyle-FS-) e
> [SansSCript-SSC-](https://github.com/Vibe-O-Coder/SansSCript-SSC-), cada um com
> `std/<módulo>.assis`, especificação, exemplos, testes e CI. O AssisScript segue
> distribuindo cópias em `stdlib/` (o navegador que ainda vive aqui depende
> delas); mudanças entram primeiro no repositório próprio e vêm para cá com
> `python3 tools/sync-ecosystem.py --apply`. Para testar uma versão sem copiar,
> ponha a raiz do repositório no `ASSIS_PATH`, que tem prioridade sobre a stdlib.
> O navegador (`providers/`, `page*`, `frame*`, `viewer`, `reader`) vai para o
> [AssisBrowser](https://github.com/Vibe-O-Coder/AssisBrowser) na etapa 4, e a
> busca para o [WebAssis](https://github.com/Vibe-O-Coder/WebAssis-Searchengine-).

> **Continuação de 28/11/2026 — 59,20%, 0/5 gates.**
> Use a branch `work/ecosystem-2026-11-28`. O candidato alpha.17 tem
> confirmação IME atômica no provider Windows e migração reversível
> ASIX/ASIS. E09-05 atingiu o nível 3 no corpus local.
> [Relatório e evidências](../relatorios/2026-11-28-ime-migracao-alpha17.md) ·
> [Fila integral](FILA-M0-M1.md).

> **Continuação de 27/11/2026 — 58,80%, 0/5 gates.**
> Use a branch `work/ecosystem-2026-11-27`. O candidato alpha.16 tem
> prévia de seleção durante arraste, importação HTML estática, backup e
> restauração ASIX/ASIS e otimização x86_64, com benchmarks contra C e Python.
> [Relatório e evidências](../relatorios/2026-11-27-ecossistema-alpha16.md) ·
> [Fila integral](FILA-M0-M1.md). As entradas seguintes preservam o histórico.

> **Continuação de 13/11/2026 — 58,50%, 0/5 gates.**
> Base pública `48a18b7`. Edição local de texto e números por grafema,
> com valores e seleção por nó. Campos e MSAA acompanhados pelo Frame.
> [Relatório e aceite](../relatorios/2026-11-13-m3-campos-editaveis.md).
> Compilador e extensão alpha.15 atualizados no Windows com a revisão
> publicada de busca. [Artefatos e hashes](../relatorios/2026-11-13-compilador-vsix.md).
> Próximo M3: composição IME, imagens, importação HTML e live regions.
> [Fila integral](FILA-M0-M1.md). Easy por último.

> **Continuação de 12/11/2026 — 58,00%, 0/5 gates.**
> Use `work/eco-70-20261112`, branch `work/ecosystem-2026-11-12`, sobre
> `13e81a897388e694d9a02bcfb4b3984665d7c3c9`. A base de 54,30% está pública na
> branch `work/ecosystem-2026-11-11`, conferida pelo SHA remoto.
> Serviço de consulta HTTP em loopback com chave por corpus e limites.
> ASIS 1 consulta e atualiza por faixas. O Linux verificou 42.963.592 bytes
> sob 32 MiB de espaço de endereçamento. Rasters nativos revalidados,
> formulário e catálogo percorridos pelo teclado no desktop.
> [Serviço e publicação](../relatorios/2026-11-12-m8-servico-busca-local.md) ·
> [Segmentos](../relatorios/2026-11-12-m7-indice-segmentado.md) ·
> [Visual](../relatorios/2026-11-12-m3-revalidacao-visual.md).
> Próximo M3: edição por nó, texto/número e IME. A
> [fila integral](FILA-M0-M1.md) conserva todos os demais aceites. Easy por último.

> **Busca persistente, formulários e inspeção visual — 12/11/2026, entrega local.**
> `work/ecosystem-2026-11-11`, base pública b833e81. **54,30%, 0/5 gates**.
> ASIX 1, lotes de texto/HTDL, ranking inicial, restart/kill e 10 mil documentos
> em Windows/Linux x64. Novo perfil de checkbox local com commit raster/MSAA.
> Rasters de leitura, contador, dois painéis e formulário a 100% e 200%.
> Envio bloqueado pela revisão automática. O adendo especifica a carga e o destino.
> [M7](../relatorios/2026-11-12-m7-busca-local.md) ·
> [M3, gates e publicação](../relatorios/2026-11-12-m3-formularios-visuais.md) ·
> [Próximos itens](FILA-M0-M1.md).

> **Loader confinado, HTTP e runtime — 11/11/2026, 50,40%, 0/5 gates.**
> Base `5922558`, branch `work/m3-confined-loader-2026-11-11`. Manifesto
> local com concessão física por handle e ativação conjunta. HTTP(S) com
> POST, campos e redirects GET explícitos. Rasters GDI inspecionados,
> contador 0→10, zoom 200%, painéis SSC e quebra em espaços corrigida.
> [Loader](../relatorios/2026-11-11-m3-loader-confinado.md) ·
> [HTTP](../relatorios/2026-11-11-http-post-url.md) ·
> [Runtime e validação](../relatorios/2026-11-11-runtime-validacao.md).
> Próximo M3: controles, imagens e live regions. A
> [fila integral](FILA-M0-M1.md) conserva os aceites e dependências.

> **Entrada tipada e `const` local — 11/11/2026, 48,30%, 0/5 gates.**
> Base 29dc983, branch `work/typed-input-2026-11-10`. Stdin limitado,
> parsers de escalares e UTF-8 e exemplo com escopo de `const` em bloco.
> Compiladores x64 reconstruídos para o VSIX. Testes otimizados e `--no-opt`
> em Windows/Linux x64. A inspeção desktop confirmou foco SSC no primeiro
> botão pela árvore de acessibilidade. Capturas e aceites visuais pendentes.
> [Relatório](../relatorios/2026-11-11-entrada-tipada-const.md).
> A meta de 50% continua aberta. O loader físico confinado de recursos
> declarados é a próxima unidade da [fila integral](FILA-M0-M1.md).

> **Publicação confirmada — 48,30%, 04/11/2026, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/local-resources-20261104`,
> branch `work/m3-local-resources-2026-11-04`, base pública 33b7431 conferida.
> Lotes imutáveis de recursos locais, versões/envelopes/cotas/deadline e
> ativação conjunta Frame/worker; exemplos com quatro arquivos concedidos.
> Corrigidos atraso de leitura/contador, fila IPC, Ctrl mantido, visibilidade,
> métricas e cadência SSC. Usuário aprovou leitura/contador/atalhos suaves;
> painéis receberam nova cadência após feedback. Capturas Computer Use falharam;
> sem screenshot desktop/leitor real/DPI/IME. Windows 149/0 e Linux 120/29
> executados/not-run aprovados; 69 exemplos/host e instalações isoladas.
> Implementação bd56af5 publicada; SHA/árvore e os 96 paths conferidos.
> PR não criada: conector 403. Adendo documental pelo histórico.
> Fluidez fina SSC permanece sem aceite.
> [Relatório](../relatorios/2026-11-04-m3-recursos-responsividade.md).
> Próximo: loader físico/recursos declarados, controles/imagens/live regions,
> SDK geral/células por nó/inscrições, identidade incremental/editor, RSS/disco/
> órfãos, macOS/ARM, rede/perfis/persistência/busca, M4–M9, 24h, distribuição
> e todos os aceites continuam integralmente na fila. Easy por último.
> Entradas abaixo históricas; não republicar a pasta original antiga/suja.

> **Publicação confirmada — 47,90%, 03/11/2026, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/frame-worker-20261103`,
> branch `work/m3-frame-worker-2026-11-03`, base pública 52ef3ea conferida.
> Frame HTDL/FS/SSC/leitura e worker ASV2 com compilação limitada, ativação
> conjunta, FIFO/backpressure e reflow sem reiniciar estado/programa.
> LOAD_CATALOG explícito conserva LOAD bootstrap estrito. Evidência nativa
> Windows/Linux x64, 67 exemplos por host e instalações isoladas no relatório.
> Implementação efc16b0 publicada; SHA/árvore completa, 2690 blobs e 72 paths
> conferidos. PR não criada: conector 403. Adendo documental pelo histórico.
> A demonstração anterior abriu; duas capturas Computer Use expiraram nesta
> sessão. Sem aceite desktop/leitor real/DPI/IME/monitores.
> [Relatório](../relatorios/2026-11-03-m3-frame-worker.md).
> Próximo: loader externo, controles/imagens/live regions; células por nó,
> inscrições/strings SDK, identidade incremental/editor, RSS/disco/órfãos,
> macOS/ARM, rede/perfis/persistência/busca, M4–M9, 24h, distribuição e aceites
> continuam integralmente na fila. Easy por último. Entradas abaixo históricas.

> **Publicação confirmada — 47,50%, 03/11/2026, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/catalog-frame-20261103`,
> branch `work/m3-catalog-frame-2026-11-03`, implementação 8007b5c e revisão
> 9f4a23a publicadas. Autorização explícita resolveu o bloqueio anterior;
> SHA/árvore completa/2638 blobs e os 78 paths da unidade conferidos.
> Catálogo de leitura de 18 tipos, listas/marcadores, links #id, teclado/MSAA
> e rollback. Windows 199/0, Linux 180/19 executados/not-run; 65 exemplos por host,
> instalação/execução/remoção isoladas, 18 bibliotecas, 4 locks e 23 Node Windows.
> PR não criada: conector 403. A janela final abriu na repetição Computer Use;
> duas capturas expiraram, sem aceite desktop/leitor/DPI/IME. [Relatório](../relatorios/2026-11-03-m3-catalog-frame.md).
> Próximo: controles/imagens/live regions, loader externo e integração ASV2.
> Identidade incremental/editor, SDK geral, RSS/disco/órfãos, macOS/ARM,
> rede/perfis/persistência/busca, M4–M9, 24h, distribuição e todos os aceites
> seguem integralmente na fila. Easy por último. Entradas abaixo históricas.

> **Entrega local; publicação bloqueada — 47,50%, 03/11/2026, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/catalog-frame-20261103`,
> branch `work/m3-catalog-frame-2026-11-03`, base pública 6f4398c conferida.
> Catálogo de leitura de 18 tipos no Frame FS/SSC; listas/marcadores medidos,
> links #id, teclado e MSAA adicional com publicação conjunta e rollback.
> Windows 199/0, Linux 180/19 executados/not-run; 65 exemplos por host.
> Instalação/execução/remoção isoladas, 18 bibliotecas, 4 locks e 23 Node Windows.
> 8007b5c local; revisão automática exige autorização explícita dos 78 arquivos
> para Vibe-O-Coder/AssisScript. Nada novo publicado. [Relatório e bloqueio](../relatorios/2026-11-03-m3-catalog-frame.md).
> Computer Use expirou na abertura; sem aceite desktop/leitor real/DPI/IME.
> Próximo: controles/imagens, loader de recursos externos e integração ASV2.
> Identidade incremental/editor, SDK geral, RSS/disco/órfãos, macOS/ARM,
> rede/perfis/persistência/busca, M4–M9, 24h, distribuição e todos os aceites
> continuam integralmente na fila. Easy por último. Entradas abaixo históricas.

> **Publicação confirmada — 47,10%, 03/11/2026, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/frame-reader-20261103`,
> branch `work/m5-frame-reader-2026-11-03`, base pública a37a39a conferida.
> Seleção por grafemas sobre Frame composto e bundle local HTDL bootstrap/FS/SSC/
> layout/Reader/Packet com publicação conjunta, abort e proteção de requests.
> Windows 162/0, Linux 146/16 executados/not-run; 63 exemplos por host.
> Instalação/execução/remoção isoladas, 18 bibliotecas, 4 locks e 23 Node Windows.
> Janela abriu via Computer Use; duas capturas expiraram, sem aceite desktop/
> leitor/DPI/IME. 40a2740 publicado; SHA/árvore/65 paths conferidos; PR: conector 403. [Relatório](../relatorios/2026-11-03-m5-frame-reader.md).
> Próximo: catálogo visual/loader de recursos e integração ASV2. Identidade
> incremental/editor, SDK geral, RSS/disco/órfãos, macOS/ARM, rede/perfis/
> persistência/busca, M4–M9, 24h, distribuição e todos os aceites continuam
> integralmente na fila. Easy por último. Entradas abaixo históricas.

> **Publicação confirmada — 46,50%, 03/11/2026, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/page-motion-20261102`,
> branch `work/m5-page-motion-2026-11-02`, base pública 3a58c8f conferida.
> SSC agregado em AssisScript: cota de 256 canais, candidatos independentes,
> proteção de ancestrais e composição no Frame selado; dois painéis Windows.
> Windows 136/0, Linux 123/13 executados/not-run; 61 exemplos por host.
> Instalação/execução/remoção isoladas em ambos, 4 locks e 23 Node Windows.
> Implementação 658b831 publicada: SHA/árvore/70 paths conferidos; PR: conector 403.
> Computer Use: app approval timed out,
> sem janela alvo, screenshot ou aceite desktop/leitor/DPI/IME. [Relatório](../relatorios/2026-11-03-m5-page-motion.md).
> Reader/seleção/catálogo, identidade incremental/editor, SDK/loader/recursos,
> RSS/disco/órfãos, macOS/ARM, rede/perfis/persistência/busca, M4–M9, 24h,
> distribuição e aceites seguem na fila integral. Easy por último.
> Entradas seguintes são históricas; não repetir bases antigas.

> **Publicação confirmada — 45,70%, 02/11/2026, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/page-layout-20261102`,
> branch `work/m5-page-layout-2026-11-02`, base pública 542827e conferida.
> Layout/snapshot comum e commit Windows de raster/MSAA: 119/0 nativos Windows,
> 108/11 Linux executados/not-run, 59 exemplos por host. Sem aceite desktop.
> Compilador instalado era histórico; imports preservados em backup e restaurados.
> Pacote Windows de desenvolvimento com compilador/bibliotecas/DLL coerentes
> passou instalação/execução/remoção isoladas; Linux também. 4 locks e 23 Node
> Windows aprovados. Bloqueio temporário de revisão por limite de uso resolvido.
> Implementação dbf6f2b publicada; SHA/árvore/70 paths conferidos. PR: conector 403. [Relatório](../relatorios/2026-11-02-m5-page-frame.md).
> SSC agregado/Reader/catálogo, desktop/leitor/DPI/IME, SDK/loader/recursos,
> RSS/disco/órfãos, macOS/ARM, rede/perfis/persistência/busca, M4–M9, 24h,
> distribuição e aceites preservados na fila integral. Easy por último.
> Entradas seguintes são históricas; não repetir bases.

> **Publicação confirmada — 45,30%, 02/11/2026, 0/5 gates.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/page-presentation-20261102`,
> branch `work/m5-page-presentation-2026-11-02`, implementação 828d051 publicada.
> Autorização explícita resolveu o bloqueio; d6d0798 e 63 paths/blobs/modos
> conferidos no remoto. PR não criada: conector 403. [Relatório e confirmação](../relatorios/2026-11-02-m5-page-styles.md).
> FS transacional para até 256 elementos, cache exato por nó e remoção Windows
> com retry limitado. Windows 125/0 nativos, Linux 116/5 executados/not-run;
> 23 Node Windows e 57 exemplos por host. Meta 50% pendente.
> Layout/snapshot comum e SSC agregado/Reader continuam próximos. Catálogo/editor,
> desktop/leitor/DPI/IME, SDK/loader/recursos, RSS/disco/órfãos, macOS/ARM,
> rede/perfis/persistência/busca, M4–M9, 24h, distribuição e aceites seguem na
> fila integral. Easy por último. Entradas abaixo são históricas; não repetir bases.

> **Entrega local validada — 44,90%, 02/11/2026, 0/5 gates; publicação FS/SSC pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/htdl-recovery-20261102`,
> branch `work/m3-presentation-core-2026-11-02`, base pública 6701d1b conferida.
> Recuperação sintática HTDL + FS tipado/puro e SSC finito de 42 matrizes em AssisScript.
> Novo núcleo: 28 métodos nativos por host, 23 Node Windows, 56 exemplos por host;
> instalação/execução/remoção isoladas Windows/Linux e mask até 63 opcionais.
> [Relatório e bloqueio](../relatorios/2026-11-02-m3-presentation-core.md). Revisão automática exigiu autorização
> específica no envio anterior; o novo commit aguarda aprovação. HTDL 6701d1b publicado.
> Meta 50% pendente. Transação/dirtiness da página, layout/Reader/catálogo, desktop/leitor/
> DPI/IME, SDK/loader/recursos, quota agregada/RSS/disco/órfãos, macOS/ARM, rede/perfis/
> persistência/busca, M4–M9, 24h e aceites seguem na fila integral. Easy por último.
> Entradas abaixo históricas; não republicar a pasta original ou uma base antiga.

> **Continuação validada — recuperação sintática de editor, 43,30%, 02/11/2026, 0/5 gates.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/htdl-recovery-20261102`,
> branch `work/m3-htdl-recovery-2026-11-02`, base publicada 5fad34e conferida.
> Erros independentes de sintaxe/UTF-16 no editor; carga permanece estrita.
> Windows 66 nativos + 38 editor; Linux 59/7 executados/not-run; 55 exemplos por host.
> [Relatório e publicação no adendo](../relatorios/2026-11-02-m3-htdl-recovery.md). Níveis preservados; meta 50% pendente.
> Identidade incremental, catálogo no Reader, desktop/leitor/DPI/IME, SDK/loader/FS/SSC,
> quota agregada/RSS/disco/órfãos, macOS/ARM, rede/persistência/busca, M4–M9,
> 24h e aceites seguem na fila integral. Easy por último. Entradas abaixo históricas.

> **Publicação confirmada — 43,30%, 02/11/2026, 0/5 gates.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/htdl-catalog-20261102`,
> branch `work/m3-htdl-catalog-2026-11-02`, implementação 77f8375 publicada.
> SHA remoto e 73 paths/blobs/modos conferidos; PR não criada (conector 403).
> Catálogo estático HTDL 0.1 de 23 tipos e recuperação semântica no editor;
> Reader/pagereader conservam o bootstrap. Windows 90/0, Linux 81/9 executados/not-run;
> 54 exemplos por host e 37 testes de editor. [Relatório e evidências](../relatorios/2026-11-02-m3-htdl-catalog.md).
> Meta 50% pendente; nenhuma conformidade visual/execução 0.1 ou gate aprovado.
> Recuperação sintática/identidade incremental, catálogo no Reader, SDK/loader/FS/SSC,
> desktop/leitor/DPI/IME, quota agregada/RSS/disco/órfãos, macOS/ARM, rede/perfis,
> persistência/busca, M4–M9, 24h e aceites continuam na fila. Easy por último.
> As entradas seguintes são históricas; não repetir fundações ou publicar a base antiga.

> **Publicação confirmada — 42,70%, 02/11/2026, 0/5 gates.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/windows-isolation-20261102`,
> branch `work/m0-windows-isolation-2026-11-02`, implementação 667d161 publicada.
> SHA remoto e 87 paths/blobs/modos conferidos; PR não criada (conector 403).
> Worker e compilador Windows exigem LPAC sem capabilities, com perfil/SID
> por processo, runtime read-only e teste nativo de recusas; Linux reexecutado.
> [Relatório e evidências](../relatorios/2026-11-02-m0-windows-isolation.md). Meta 50% pendente; fila integral preservada.
> Sandbox macOS/ARM, disco/perfis órfãos, quota agregada shell/Reader/RSS,
> SDK/HTDL/editor/FS/SSC/recursos, desktop/leitor/DPI/IME, rede/persistência/busca,
> M4–M9, 24h e aceites seguem abertos. Easy por último. Entradas abaixo históricas.

> **Publicação confirmada — 42,20%, 02/11/2026, 0/5 gates.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/resource-budget-20261102`,
> branch `work/m0-resource-budget-2026-11-02`, implementação 3fb9810 publicada.
> SHA remoto e 83 paths/blobs/modos conferidos no GitHub; PR não criada (conector 403).
> Compilação ASV2 em processo descartável com SDK embutido, limites de memória/CPU
> do OS e deadline; navegação Reader/worker de fonte com rollback e cancelamento.
> [Relatório e evidências](../relatorios/2026-11-02-m0-resource-budget.md). Meta 50% pendente; fila integral preservada.
> RSS observado não é quota agregada de shell/Reader; sandbox Windows/macOS,
> SDK/HTDL/editor/FS/SSC/recursos, desktop/leitor/DPI/IME, rede/persistência/busca,
> M4–M9, 24h e aceites seguem abertos. Easy por último. Entradas abaixo históricas.

> **Publicação confirmada — 02/11/2026: 41,70%, 0/5 gates; meta 50% pendente.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/page-integration-20261102`,
> branch `work/m0-page-integration-2026-11-02`, base remota 0345d56 conferida.
> ASV2 escolhido para o perfil escalar local após comparação Wasm limitada;
> Reader/worker com ativação conjunta, concessões e FIFO de ações.
> [Relatório, evidência e publicação](../relatorios/2026-11-02-m0-page-integration.md). Confira o adendo/SHA remoto.
> Não repetir as fundações; executor geral/compilação/RSS, sandbox Windows/macOS,
> SDK/HTDL completo/editor, loader FS/SSC/recursos, desktop/leitor/DPI/IME,
> rede/broker/perfis, persistência/busca, M4–M9, 24h e aceites seguem abertos.
> Fila integral/histórico preservados; Easy por último. Entradas abaixo históricas.

> **PR #23 confirmada — 40,20%, 02/11/2026, 0/5 gates.**
> [PR de rascunho #23](https://github.com/Vibe-O-Coder/AssisScript/pull/23), aberta/sem merge,
> sobre a branch da [PR #22](https://github.com/Vibe-O-Coder/AssisScript/pull/22).
> Criada após autorização explícita do usuário e vinculada à conversa;
> bloqueio anterior resolvido. Cópia `C:/Users/babus/Desktop/AssisScript/work/page-worker-20261102`,
> branch `work/m0-page-worker-2026-11-02`. Implementação d4df15c/4480096,
> adendos documentais pelo histórico. [Relatório e confirmação](../relatorios/2026-11-02-m0-page-worker.md).
> Meta 40% atingida na régua; fila e aceites integrais preservados. Easy por último.
> As entradas de bloqueio e de 36,20% abaixo são históricas.

> **Publicação confirmada — 40,20%, 02/11/2026, 0/5 gates.**
> Branch `work/m0-page-worker-2026-11-02`, implementação d4df15c e evidência
> preservada em 4480096c1f6fd25f9cce1f9358966ab6f88f34fc: 66 paths e 2117
> blobs/modos conferidos no GitHub. [Branch](https://github.com/Vibe-O-Coder/AssisScript/tree/work/m0-page-worker-2026-11-02).
> [Relatório e adendo](../relatorios/2026-11-02-m0-page-worker.md).
> PR não criada: conector 403; revisão automática recusou uso da credencial
> Git pela API sem autorização adicional explícita. Push concluído, sem merge.
> Meta 40% atingida na régua; pendências integrais preservadas. Easy por último.

> **Continuação worker — 02/11/2026: 40,20%, 0/5 gates.**
> Cópia `C:/Users/babus/Desktop/AssisScript/work/page-worker-20261102`, branch
> `work/m0-page-worker-2026-11-02`, base remota 6b2ece0 conferida (2068 blobs).
> Worker/ASIP/1, supervisor e navegação transacional em AssisScript; Linux x64
> com restrições nativas; Windows supervisionado, sem sandbox de autoridade.
> 127 execuções/4 not-run em cada host; 51 exemplos por host; 23 Node Windows.
> [Relatório atual](../relatorios/2026-11-02-m0-page-worker.md) e
> [evidência](evidencias/m0-page-worker-2026-11-02/summary.json).
> Publicação/SHA remoto no adendo do relatório. Meta 40% atingida na régua;
> M0/M1/M2/M3 e gates seguem abertos. Decisão VM/Wasm, compilação/RSS,
> sandbox Windows/macOS, Reader/loader conjunto, desktop/leitor/DPI/IME,
> HTDL completo/editor, FS/SSC, rede/persistência/busca, M4–M9 e distribuição/
> aceites permanecem na fila. Easy por último. Texto anterior é histórico.

> **Publicação confirmada — PR #22, 02/11/2026: 36,20%, 0/5 gates.**
> [PR de rascunho #22](https://github.com/Vibe-O-Coder/AssisScript/pull/22), aberta/sem merge,
> base #21; implementação 5549c330ab06a8f8f4798f023f4718b12b5cad03.
> Revisão publicada 6b2ece0ba5a28b7775e9da90adade5a36c8a29bc: 98 paths
> e 2068 blobs conferidos na API. Autorização explícita resolveu o bloqueio anterior.
> Cópia atual: `C:/Users/babus/Desktop/AssisScript/work/page-runtime-20261101`,
> branch `work/m0-page-runtime-2026-11-01`. Adendo documental pelo histórico.
> [Relatório](../relatorios/2026-11-02-m0-page-runtime.md). Meta 40% pendente;
> fila e aceites integrais preservados, Easy por último. Entradas abaixo são históricas.

> **Entrega local — 36,20%, 02/11/2026; publicação bloqueada.**
> Implementação 5549c330ab06a8f8f4798f023f4718b12b5cad03, branch
> `work/m0-page-runtime-2026-11-01`, cópia `C:/Users/babus/Desktop/AssisScript/work/page-runtime-20261101`.
> Revisão automática recusou o push antes da execução por falta de autorização
> explícita na conversa para o destino/payload. Não há PR/publicação desta unidade.
> [Relatório e bloqueio](../relatorios/2026-11-02-m0-page-runtime.md).
> Autorização necessária: publicar os 98 arquivos de código/testes/documentação
> desta branch em `Vibe-O-Coder/AssisScript`, sem merge/force push.
> Testes locais completos; 0/5 gates e meta 40% pendente. Preserve a fila integral.

> **Continuação ASV2 — 02/11/2026: 36,20%, 0/5 gates.**
> Cópia atual: `C:/Users/babus/Desktop/AssisScript/work/page-runtime-20261101`,
> branch `work/m0-page-runtime-2026-11-01`, base publicada #21/1e574736.
> [Relatório atual](../relatorios/2026-11-02-m0-page-runtime.md) e
> [evidências](evidencias/m0-page-runtime-2026-11-02/summary.json).
> Backend escalar ASV2 por IR, SDK htdl_v1/read-only-1, projeção HTDL,
> células/eventos/concessões, fila limitada e Group cooperativo com deadlines.
> 238 métodos Windows/210 Linux executados, 1/29 not-run; 50 exemplos por host.
> Publicação/SHA/PR são confirmados no adendo do relatório; confira-o antes
> de continuar. Meta 40% não atingida; nenhum gate aprovado.
> Escolha VM/Wasm geral, compilação/RSS, worker/IPC/sandbox por OS, Reader
> integrado ao SDK e loader completo seguem na fila. Desktop/leitor/DPI/IME,
> HTDL completo/editor, FS/SSC, M4–M9 e distribuição/aceites preservados.
> Easy por último. As entradas anteriores abaixo são históricas.

> **Publicação confirmada — PR #21, 01/11/2026: 32,10%, 0/5 gates.**
> [PR de rascunho #21](https://github.com/Vibe-O-Coder/AssisScript/pull/21), aberta/sem merge,
> base #20; implementação f53313320dd5b6a65174d4d43728fe85d43532ca.
> 155 paths e 1999 blobs conferidos na API. Adendo documental pelo histórico.
> [Relatório](../relatorios/2026-11-01-m3-unicode-m0-vm.md). Meta 40% pendente.

> **Continuação Unicode/M0-EXEC — 01/11/2026: 32,10%, 0/5 gates.**
> Cópia isolada `C:/Users/babus/Desktop/AssisScript/work/unicode-reader-20261101`,
> branch `work/m3-unicode-reader-2026-11-01`, base publicada #20/a542aff.
> [Relatório atual](../relatorios/2026-11-01-m3-unicode-m0-vm.md) e
> [evidências](evidencias/m3-unicode-vm-2026-11-01/summary.json).
> Grafemas Unicode 17 no Reader/View; APIs/funções dos exemplos em inglês,
> incluindo RPG, CLI e auxiliares 2.x (migração explícita; fontes antigas
> precisam novos nomes). ASV1 experimental em AssisScript tem verificador,
> fuel/memória/frames/calls, fatias e contador revogável. Comparativo Wasm/V8
> observou diferença MIN/-1 e loop encerrado pelo processo pai; escolha aberta.
> Não há backend/SDK de página ou sandbox. Publicação é confirmada no adendo
> do relatório; conferir SHA remoto antes de continuar. Meta 40% não atingida.
> Desktop/leitor/DPI/monitores, normalização/palavras/shaping/bidi/IME,
> catálogo/editor/loader HTDL, FS/SSC, M1 RSS e M4–M9 continuam na fila.
> Easy é a última etapa. O conteúdo anterior abaixo é histórico preservado.

> **Estado atual: 30,10%, 0/5 gates — transações e preferências.**
> [PR #20](https://github.com/Vibe-O-Coder/AssisScript/pull/20), aberta/draft/sem merge,
> base #19; 312116efce613c8c5cdb2eaf6b14dcb99bafc5ef e 64 paths/blobs confirmados.
> O adendo do relatório confirma publicação; SHA documental final pelo histórico.
> Continuação em `AssisScript/work/reader-transactions-20261101`, branch
> `work/m3-reader-transactions-2026-11-01`, base publicada #19/4ba27b3.
> [Relatório atual](../relatorios/2026-11-01-m3-transacoes-preferencias.md) e
> [resumo](evidencias/m3-transactions-2026-11-01/summary.json). Verifique o adendo
> de publicação e SHA remoto. 131 testes Windows/103 Linux executados; 1/10
> not-run. Seletores/mutações bootstrap, sessão transacional com foco/MSAA,
> preferências/contraste e relógio de apresentação têm evidência própria.
> Captura desktop falhou; leitor real, DPI/monitores e IME permanecem abertos.
> Catálogo/editor HTDL, FS/SSC, VM/Wasm/sandbox, RSS e M4–M9 continuam na fila;
> Easy é a última etapa. O texto abaixo é histórico.
>
> **Reader publicado após autorização direta:** 73 paths/blobs e SHA
> `722d7cda89859ad08cfdef4191b5f54e0dc97786` conferidos no remoto.
> [PR #19](https://github.com/Vibe-O-Coder/AssisScript/pull/19), aberta/em
> rascunho/sem merge, sobre #18 e vinculada à conversa. O bloqueio anterior
> está resolvido. O adendo do relatório confirma a publicação; SHA documental
> final é obtido pelo histórico. **28,90%, 0/5 gates**; 30% segue pendente.

# Continuação Reader — 01/11/2026

**28,90%, 0/5 gates**. Base remota #18 conferida em
`4e7f6b84c2e933bc7b4196f06b4af80d09c289f6`; nova cópia isolada
`AssisScript/work/viewer-accessibility-20261101`, branch
`work/m3-viewer-accessibility-2026-11-01`.
[Relatório atual](../relatorios/2026-11-01-m3-leitura-acessivel.md) e
[API Reader](../BIBLIOTECA-reader.md). Publicação final está no adendo do relatório;
confira SHA/PR antes de continuar. O texto abaixo conserva as entregas anteriores.

Seleção/cópia de leitura, zoom da fonte 100/200%, snapshot e projeção MSAA
nativos implementados. 116 métodos Windows/92 Linux executados, 1/6 not-run;
quatro superfícies do provider, sem captura desktop/aceite auditivo. Não há
edição/grafemas/IME, políticas de contraste/movimento ou DPI multimonitor aceito.
Próximos aceites e limites estão na fila e no masterprompt; meta 30% pendente.

# Continuidade verificada — AssisScript e ecossistema

## Estado de continuidade — 01/11/2026

Leia o [índice atual](ESTADO-ATUAL.md). A pasta original ainda está no
planejamento `1ed22f5`, com alterações alheias preservadas. Base desta unidade:
`ebd3185ae952a85c64cb2a83cd014ac07c0e8c7f`, branch
`work/m3-htdl-parser-2026-11-01`, PR de rascunho #17 aberta/sem merge,
com SHA remoto conferido pelo conector/API antes do desenvolvimento.

Continuação em `AssisScript/work/htdl-viewer-20261101`, branch
`work/m2-htdl-viewer-2026-11-01`. Consulte o
[relatório M2/M3](../relatorios/2026-11-01-m2-visualizador-htdl.md) e seu
adendo de publicação; confirme SHA remoto e PR antes de continuar. O SHA
documental final é obtido pelo histórico. Ao ler a cópia original, abra o
[relatório local](<C:/Users/babus/Desktop/AssisScript/work/htdl-viewer-20261101/docs/relatorios/2026-11-01-m2-visualizador-htdl.md>).

Implementação/testes em `d39371d8cbaefa85df7ed9923c78df495c584a98`, 62 paths.
Após autorização direta do usuário, os 62 arquivos até
`3b09a2a15e7cb75915a9e78448ea0eff9c2ffc93` foram publicados, com SHA e hashes
do inventário remoto conferidos. [PR de rascunho #18](https://github.com/Vibe-O-Coder/AssisScript/pull/18),
aberta/sem merge sobre #17 e vinculada à conversa. O adendo do relatório
confirma a publicação; o histórico guarda a revisão documental final.
O bloqueio inicial da revisão automática está resolvido pela autorização.

Já existem reconciliações M0, contratos, arena geracional, provider Windows,
alocação/remoção recuperáveis, BufferPool, árvore/fonte/metadados próprios,
candidato/ativo transacional e parser HTDL bootstrap real. Não reimplemente.
`std/viewer.assis` apresenta a árvore validada com texto medido, quebra,
foco/teclado/clique/scroll e snapshot próprio. O exemplo 44 abre arquivo local,
redimensiona e fecha. Extensão viewer 1 preserva imports/ABI do window base.
São lógica de produto em AssisScript e adaptação User32/GDI pequena.

Régua: **27,00/100, 0/5 gates**; meta de 30% ainda não atingida. E04-02/E04-03=2,
E04-04=1, E07-04=2, E08-02/E08-05=1; demais estados preservados. M2/M3 parciais.
Windows: 106 métodos executados/1 not-run; Linux: 85/3, sem provider gráfico.
Geração dos cinco formatos não é execução ARM/macOS. Três dumps de superfície
foram inspecionados e têm bytes iguais nos dois modos; captura real da janela
via Computer Use falhou duas vezes, sem aceite visual de desktop/200%/leitor.

O workspace de View é adicional ao Store; não é quota de RSS/processo. O File
legado do exemplo conserva alocação fatal limitada de caminho. IDs não são
capacidades. O envelope de documento recusa eventos semânticos antigos, mas
não cancela mensagens do OS ainda não obtidas antes de navegação. Não há
seleção/IME/acessibilidade, rede, programa de página, FS/SSC ou HTDL 0.1 completo.

Próximo: seleção de texto, ponte acessível e aceite real 200%/monitores/leitor
de tela/captura do desktop. Catálogo completo, recuperação de editor e mutações
semânticas seguem abertos. M0-EXEC exige spikes VM/Wasm/decisão independentes;
M1 ainda não fecha RSS. Use o JSON e a fila efetivos. Easy permanece a última
etapa de todo o projeto. Publicar branch não significa merge, release ou CI.

As seções e entregas M1/M3 abaixo preservam seus estados históricos. A continuação efetiva é a M2/M3 acima.

## Encontrar a revisão que deve continuar

A pasta original `AssisScript/AssisScript` ainda estava em `1ed22f5`, branch
de planejamento, com 31 alterações antigas. Há worktrees e branches
descendentes com entregas publicadas. A maior data de um arquivo, o diretório
inicial e a branch padrão do GitHub não identificam por si sós a ponta útil.

Antes de implementar, confira `git worktree list --porcelain`, `git branch -a`,
`git log --all --oneline --decorate`, status e remoto. Leia os relatórios da
linhagem escolhida e confirme seu SHA remoto. Trabalhe em cópia isolada limpa
quando houver fontes locais antigas; não publique novamente essas fontes.
Branches podem divergir: ancestralidade e contratos precisam ser comparados.

Esta unidade usa a cópia `AssisScript/work/htdl-parser-20261101`.
O [masterprompt](MASTERPROMPT.md) também é atualizado no caminho original
solicitado pelo usuário, para que ele conduza à linhagem atual.

## Entregas existentes e relatórios relacionados

Os links fixam as revisões de cada relatório. São evidências históricas das
próprias unidades, não testes reexecutados nesta.

| Entrega | Revisão e relatório |
| --- | --- |
| Planejamento, 60 critérios e baseline 19,90% | [1ed22f5 — planejamento](https://github.com/Vibe-O-Coder/AssisScript/blob/1ed22f5c898f21f06c429774992469177bdfd3d9/docs/relatorios/2026-10-29-planejamento-ecossistema.md) |
| M0: `++`/`--` e tipos/empréstimos/editor | [67695a5 — incremento](https://github.com/Vibe-O-Coder/AssisScript/blob/67695a55a2df2a9db624676b990c6d907f5a8e6c/docs/relatorios/2026-10-29-m0-incremento.md) |
| M0: OwnedArray mutável reconciliado | [9c09baf — coleções](https://github.com/Vibe-O-Coder/AssisScript/blob/9c09baf934eb2ae6a73dd7a15df4d8fa3c30717f/docs/relatorios/2026-10-29-m0-owned.md) |
| M0: microformato e modelos independentes | [d842f98 — microparser](https://github.com/Vibe-O-Coder/AssisScript/blob/d842f98702a3321bf33f649eb300b2466f7b2009/docs/relatorios/2026-10-29-m0-microparser.md) |
| M0: perfil bootstrap, ABI, ADR e snapshot HTDL | [ebe5928 — contratos](https://github.com/Vibe-O-Coder/AssisScript/blob/ebe5928999d8e01e5b224a2c211ba1b575dee783/docs/relatorios/2026-10-29-m0-contratos.md) |
| M1: arena geracional e aposentadoria | [6208ecb — arena](https://github.com/Vibe-O-Coder/AssisScript/blob/6208ecb5bd5801defcd9c0e6b1809ba731a942db/docs/relatorios/2026-10-29-m1-arena.md) |
| M1: provider Windows, janela e fronteira C | [038f00d — plataforma](https://github.com/Vibe-O-Coder/AssisScript/blob/038f00d83ef1c413cb3031e5ad59cb4675f4b534/docs/relatorios/2026-10-29-m1-plataforma-windows.md) |
| M1: `try_alloc`, ByteBuffer e limites recuperáveis | [085fb41 — alocação](https://github.com/Vibe-O-Coder/AssisScript/blob/085fb4109b5389742be8d562cdab34de69747e6f/docs/relatorios/2026-10-29-m1-alocacao.md) |
| M1: `try_new` e inserções fallíveis | [795d899 — slots](https://github.com/Vibe-O-Coder/AssisScript/blob/795d899394f0444381999dcb0fef7c011f4b99f7/docs/relatorios/2026-10-30-m1-slots-falliveis.md) |
| M1: transferência/remoção sem alocação de resultado | [52c8bb1 — remoção](https://github.com/Vibe-O-Coder/AssisScript/blob/52c8bb1f1d7482865660580941637a3074329167/docs/relatorios/2026-10-30-m1-remocao-sem-alocacao.md) |
| M1: quota conjunta e transitória de payload | [a77f3d6 — orçamento e publicação confirmada](https://github.com/Vibe-O-Coder/AssisScript/blob/a77f3d6d377d233886f586d11a676c2554062ceb/docs/relatorios/2026-11-01-m1-orcamento-buffers.md) |
| M1: preparação de metadados e continuidade | [ee852b1 — metadados](https://github.com/Vibe-O-Coder/AssisScript/blob/ee852b13721f81553169d716dd803e9fc36d96ad/docs/relatorios/2026-11-01-m1-reserva-metadados.md) |
| M1: árvore e texto no orçamento de payload | [relatório atual](https://github.com/Vibe-O-Coder/AssisScript/blob/work/m1-document-store-2026-11-01/docs/relatorios/2026-11-01-m1-arvore-orcamento.md) — publicação confirmada, PR #15 |
| M1: metadados, fonte própria e candidato/ativo | [relatório](../relatorios/2026-11-01-m1-documento-candidato.md) — PR #16 |
| M3: parser bootstrap, atributos/spans e ativação validada | [relatório atual](../relatorios/2026-11-01-m3-parser-htdl.md) |

## Contratos e limites da base M1

Na revisão atual, consulte [fila operacional](FILA-M0-M1.md),
[perfil do visualizador](PERFIL-VISUALIZADOR-V1.md),
[ABI de plataforma](ABI-PLATAFORMA-V1.md),
[ADR do executor](ADR-0001-EXECUCAO-PAGINA.md),
[snapshot e proveniência dos rascunhos](referencias/htdl-drafts-2026-10-29/PROVENANCE.json)
e [progresso calculado](PROGRESSO.md).

O formato restrito VM/Wasm ainda requer spikes e decisão. O microparser não
implementa HTDL. O provider Windows é prova parcial, sem visualizador completo,
IME/acessibilidade ou aceite visual M2. Arena e BufferId dependem de instâncias
atribuídas pelo host e não são capacidades de segurança.

BufferPool cobra payload; `doctree::Tree` usa essa arena de bytes para cobrar
os registros reais de 128 bytes e o texto UTF-8 no mesmo teto, incluindo
candidato inteiro durante crescimento. Recusa preserva conteúdo/links/IDs.
Reparent sem ciclos e remoção iterativa não alocam pela biblioteca. A árvore
é genérica, sem parser ou modelos de conteúdo HTDL. Contrato em
[BIBLIOTECA-doctree.md](../BIBLIOTECA-doctree.md).

A preparação de slots reserva metadados reutilizáveis, com progresso parcial.
O teto adicional de armazenamento cobra índice/slots/controladores; documents
inclui fonte própria e candidato/ativo. Overhead/RSS, pilha e recursos futuros
continuam fora do contrato. M0/M1 e G1–G5 permanecem abertos.
Os 100/100 antigos continuam restritos às fases 0–6.

Próximo: parser M3 e atributos cobrados. Deve consumir a árvore recuperável e tem
contrato de conformidade próprio. Executor M0-EXEC e validação visual M2
seguem independentes. Web/Easy continuam no registro futuro; Easy é a última etapa.

## Continuação: armazenamento e candidato completo

`BufferPool.try_limit_storage` cobra controladores/slots/índice e payload;
`used_bytes` conserva o contrato de payload. A árvore expõe o mesmo teto
adicional. `documents::Store` acrescenta fonte própria e candidato/ativo sob
um teto compartilhado, abort completo e commit sem alocação após raiz e
instância correspondentes. O formato ainda é validado pelo chamador.
Contrato: [documents](../BIBLIOTECA-documents.md). Evidência/limites:
[relatório atual](../relatorios/2026-11-01-m1-documento-candidato.md).

Metadados e fonte própria entram na cobrança de corpos nativos solicitados;
headers/alinhamento/slabs/cache/RSS, pilha e recursos ainda não implementados
continuam fora. Parser HTDL M3 deve integrar atributos e corpus reais antes de
ativação. Executor M0-EXEC e experiência visual M2 continuam na fila.

## Continuação M3 — parser HTDL bootstrap

`std/htdl.assis` faz parsing/validação iterativos, guarda atributos e spans
na árvore cobrada e ativa somente após validação. Erros/quota/OOM abortam
candidato inteiro; consultas são somente leitura. Perfil de nove tipos;
sem janela/acessibilidade, código, rede, FS/SSC ou conformidade completa 0.1.
[Contrato](../BIBLIOTECA-htdl.md), [relatório](../relatorios/2026-11-01-m3-parser-htdl.md)
e [evidência atual](evidencias/m3-htdl-parser-2026-11-01/summary.json).
Próximo: M2-WINDOW e apresentação/interação M3, mantendo executor VM/Wasm,
catálogo completo, recuperação de editor e mutações na fila. Os parágrafos
anteriores sobre ausência de parser descrevem suas respectivas entregas M1.


## Continuação M2/M3 — apresentação HTDL local

[Relatório](../relatorios/2026-11-01-m2-visualizador-htdl.md),
[contrato](../BIBLIOTECA-viewer.md),
[evidência](evidencias/m2-viewer-2026-11-01/summary.json).
Texto medido, snapshots próprios, hidden/disabled, foco, teclado/clique/roda,
scroll e resize integram a árvore validada. Não há seleção/árvore assistiva/IME
ou aceite 200%; a captura desktop falhou. Não repetir parser ou memória.
Próximo: seleção/acessibilidade e verificação real de desktop, mantendo
M0-EXEC, catálogo completo, mutações e demais marcos na fila. 27,00%, 0/5 gates.
