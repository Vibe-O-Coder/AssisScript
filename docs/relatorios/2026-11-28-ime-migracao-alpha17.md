# AssisScript alpha.17 — Confirmação IME e migração ASIX/ASIS

28/11/2026, America/Fortaleza. Base pública conferida
`ac8ee74777360342c97230d8b5848e59ffa4a84c`.
Branch `work/ecosystem-2026-11-28` em worktree próprio.

## M3 — confirmação IME

O provider Win32 adota a composição do sistema no campo em foco e
recebe o resultado completo por `GCS_RESULTSTR`. A fila limitada
entrega no máximo 1.024 bytes UTF-8 por pedido. O Frame aplica o
resultado à seleção em uma transação e publica campo, raster e
MSAA em conjunto. A mudança de projeção, a perda de foco, a janela
fechada e a repetição de um pedido invalidam a entrega anterior.
Critérios E04-04, E07-04, E08-02 e E08-05.
[Biblioteca](../BIBLIOTECA-pageime.md) · [ABI](../ecossistema/ABI-PLATAFORMA-V1.md)

## M7 — migração reversível

`migrate-segmented` e `migrate-local` convertem a representação já
indexada. Preservam IDs de documentos vazios, termos, posições,
ordinais, consultas e o snapshot de origem. A troca do arquivo
destino usa o lock, o candidato e a publicação do corpus.
Excesso de cota, corrupção e escrita concorrente deixam o destino
anterior consultável. Critérios E09-01, E09-02, E09-03 e E09-05.
[Formato e comandos](../BIBLIOTECA-searchsegments.md)

O teste de interrupção pausa a CLI de teste após sincronizar o índice
provisório e antes da troca do destino. Um concorrente recebe o estado
de lock ocupado e um leitor consulta o índice anterior. Após encerrar
o processo, a CLI normal refaz a operação e publica os bytes esperados.
O mesmo teste passou com e sem otimização nos dois hosts x64. A
integração com o armazenamento por origem e o teste de perda física
de energia seguem abertos.
[Windows](../ecossistema/evidencias/alpha17-2026-11-28/segments-windows.json) ·
[Linux](../ecossistema/evidencias/alpha17-2026-11-28/segments-linux.json)

## Validação visual e nativa

O oráculo GDI produziu **19 superfícies idênticas** entre os modos
otimizado e de referência. O resultado IME injetado como UTF-16
alterou o raster apenas dentro de `[28,144,258,181]`. Cobriu também
seleção e arraste, validação de formulário, leitura, importação HTML
com fragmento e movimento SSC. Os testes de protocolo recusaram UTF-16
malformado, excesso de bytes, reentrega e projeções revogadas.
[Antes](../ecossistema/evidencias/alpha17-2026-11-28/ime-before.png) ·
[Depois](../ecossistema/evidencias/alpha17-2026-11-28/ime-confirmed.png) ·
[Oráculo e hashes](../ecossistema/evidencias/alpha17-2026-11-28/visual.json)

Na janela real com o provider de produção, Tab e Shift+Tab moveram
o foco entre os campos. A digitação literal de `東京🙂` apareceu no
campo Nome e como valor do controle em foco na árvore de acessibilidade.
O zoom de texto chegou a 200% e a janela fechou com Alt+F4. Em uma
segunda janela, a escala do Windows mudou de 125% para 100% e voltou
ao valor original. `GetDpiForWindow` confirmou a sequência
120 → 96 → 120. O formulário apresentou o conteúdo nas duas escalas
e preservou `-3` e o foco do campo Quantidade inteira ao voltar a 125%.
A composição usando um teclado IME, a fala do leitor de tela e
a transferência entre monitores continuam pendentes.
[Registro do desktop](../ecossistema/evidencias/alpha17-2026-11-28/desktop.json)

| Verificação | Windows x64 | Linux x64 no WSL2 |
| --- | ---: | ---: |
| Suítes nativas desta rodada | 163 executados, 2 pulados | 132 executados, 15 pulados |
| Corpus de exemplos | 76 de 76 e dois finais do RPG | 76 de 76 e dois finais do RPG |
| Casos de portabilidade | 36 de 36 | 36 de 36 |
| Suítes de editor, extensão e LSP | 94 de 94 | — |

O teste Windows de DLL ausente passou com a busca por DLLs restrita
ao diretório isolado e ao sistema. O PATH da sessão contém o provider
instalado. O pipeline anterior da alpha.16 também revelou divergência
entre a versão do VSIX e o relatório legado. A alpha.17 sincroniza
essas versões e publica os logs dos testes Windows quando a etapa
falha. As três suítes Windows que falharam no GitHub com a alpha.16
passaram localmente com a alpha.17, com 35 testes executados e dois
pulados. A causa da falha hospedada anterior segue sem reprodução.
[Matriz Windows](../ecossistema/evidencias/alpha17-2026-11-28/validation-windows.json) ·
[Matriz Linux](../ecossistema/evidencias/alpha17-2026-11-28/validation-linux.json) ·
[CI anterior](https://github.com/Vibe-O-Coder/AssisScript/actions/runs/46094809562)

O compilador Linux ARM64 executado em QEMU gerou o binário ARM64 de
busca. As duas migrações e consultas passaram nesse binário. As
compilações locais de macOS x64 e ARM64 tiveram seus formatos
Mach-O conferidos.
[Execução Linux ARM64](../ecossistema/evidencias/alpha17-2026-11-28/portability-linux-arm64-qemu.json)

## Benchmarks contra C e Python

Medianas em milissegundos de três rodadas intercaladas, com um
aquecimento e saídas conferidas. C foi compilado com `-O2 -std=c11
-static`. Os tempos incluem o início de processo. As suítes de
validação também usavam o host durante a medição.

| Host e carga | AssisScript alpha.17 | alpha.16 | C | Python |
| --- | ---: | ---: | ---: | ---: |
| Windows · divisão e resto por constantes | 115,55 | 108,87 | 58,36 | 18.878,98 |
| Windows · alocação e liberação | 45,72 | 48,00 | 153,15 | 1.004,36 |
| Linux WSL2 · divisão e resto por constantes | 84,67 | 93,86 | 52,19 | 15.962,25 |
| Linux WSL2 · alocação e liberação | 28,94 | 28,76 | 18,51 | 807,83 |

A alpha.17 reutiliza a emissão de divisão por recíproco da alpha.16.
Na rodada anterior de cinco amostras, essa emissão acelerou a carga
de divisão por constantes em 3,49× no Windows e 3,59× no Linux WSL2
em relação à alpha.15. As novas medianas variaram nas duas direções
e medem somente as cargas indicadas. As bibliotecas de alocação do
Windows e do Linux têm caminhos de execução próprios.
[Amostras Windows](../ecossistema/evidencias/alpha17-2026-11-28/bench-windows.json) ·
[Amostras Linux](../ecossistema/evidencias/alpha17-2026-11-28/bench-linux.json) ·
[Emissão alpha.16](2026-11-27-ecossistema-alpha16.md)

## Régua e continuidade

**E09-05 avançou de 2 para 3.** A régua do ecossistema passou de
58,80% para **59,20%, com 0/5 gates aprovados**. Seguem na fila a
composição IME interativa, texto bidirecional, imagens, regiões
dinâmicas, SDK, isolamento por origem, crawler, compactação,
integração com o Browser e carga de 24 horas.
[Régua](../ecossistema/PROGRESSO.md) · [Fila integral](../ecossistema/FILA-M0-M1.md)

## Reprodução

```text
python tests/test-frame-editing.py
python tests/test-searchsegments.py
python tools/check-frame-visual.py --output build/session/visual-final
python tools/benchmark-native.py --cc gcc --samples 3 --case divisao-constante --case alocacao --baseline <compiler-alpha.16> --output <resultado>
python tools/report-ecosystem-progress.py --check
python tools/generate-install-manifest.py --check
```

## Distribuição

O pacote Windows x64 conferiu 980 hashes nos prefixos isolado e ativo.
Os dois executaram o formulário, o leitor de HTML, backup/restauração
e a migração ASIX/ASIS nos dois sentidos. A remoção no prefixo isolado
preservou um arquivo pessoal de teste. O compilador e os providers
anteriores foram preservados em `build/session/previous-assisscript`.

O VS Code instalou `assisscript-local.assisscript@3.3.0-alpha.17`.
Foram comparados 76 arquivos e executados 16 casos em cada distribuição
testada do VSIX, com extração no Windows e Linux e instalação em dois
perfis Windows. A extensão anterior foi preservada em
`build/session/previous-vscode-extension`.
[VSIX](../../assisscript-3.3.0-alpha.17.vsix) ·
[SHA-256 do VSIX e dos compiladores](../../SHA256SUMS-3.3.0-alpha.17.txt) ·
[Branch de publicação](https://github.com/Vibe-O-Coder/AssisScript/tree/work/ecosystem-2026-11-28)
