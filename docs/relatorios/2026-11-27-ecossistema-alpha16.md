# AssisScript alpha.16 — Visualizador, busca e compilador

27/11/2026, America/Fortaleza. Branch `work/ecosystem-2026-11-27`.
A base pública conferida foi `63960ce7ccb8ca420354826ade4c4bd0c46b539a`
(58,50%) na branch `work/ecosystem-2026-11-12`. A continuação inclui
`c8a3b5262ef373a64b3ac7af501c8769d53edeba` (58,80%) e reconcilia as
mudanças em andamento de seleção visual e backup que coincidiam nas
duas cópias de trabalho anteriores.

## Entrega

- **M3, E04-04, E04-05, E07-05, E08-02, E08-05.** A janela exibe uma prévia
  durante o arraste em campos editáveis. O provider a recorta ao campo e
  conserva o valor e a projeção assistiva até a soltura. Perder a captura
  restaura o raster publicado. O conversor em AssisScript importa HTML
  estático local com limites de bytes e profundidade. O Frame usa a
  validação do catálogo HTDL antes de publicar a árvore e a navegação.
  [Edição](../ecossistema/PERFIL-EDICAO-LOCAL-V1.md) ·
  [Importação](../BIBLIOTECA-htmlstatic.md)
- **M7, E09-01, E09-03, E09-05.** A CLI de busca verifica todas as partes
  de ASIX e ASIS antes de publicar backup ou restauração. O índice
  segmentado processa uma faixa por vez. Backup, restauração e atualização
  disputam o mesmo lock. Os testes cobrem destino anterior preservado,
  candidato parcial, checksum/truncamento, escrita recusada pelo lock e
  consulta após a restauração. [Índice segmentado](../BIBLIOTECA-searchsegments.md)
- **E01-05, E11-02, E11-03 e E11-04.** O emissor x86_64 usa multiplicação
  por recíproco e correção de sinal na divisão e no resto por constantes
  com magnitude de 3 até `INT32_MAX` fora das potências de dois. O
  emissor obtém o IR de retorno direto da função para decidir o inline.
  Os testes usam quociente e resto calculados independentemente em Python,
  com extremos de int64, operandos negativos e avaliação com efeitos.
  Compilador, instalador e extensão usam a versão `3.3.0-alpha.16`.

## Inspeção visual e aceites

O oráculo Windows conferiu **17 superfícies GDI** byte a byte nos
dois modos. O contador mudou somente no rodapé. O movimento alterou um
painel e preservou o vizinho. A prévia do campo ficou dentro da área
`[24,140,616,185]` e o cancelamento recuperou a superfície anterior.
O ensaio de HTML seguiu o fragmento e conferiu a rolagem publicada.
[Matriz visual](../ecossistema/evidencias/alpha16-2026-11-27/visual.json) ·
[Prévia de arraste](../ecossistema/evidencias/alpha16-2026-11-27/editing-preview.png) ·
[HTML importado](../ecossistema/evidencias/alpha16-2026-11-27/html-imported.png) ·
[Após seguir o fragmento](../ecossistema/evidencias/alpha16-2026-11-27/html-fragment.png)

No desktop, Tab atingiu os campos e o botão Validar. O arraste selecionou
`Júlia`, a digitação substituiu a seleção por `Ana` e o campo numérico
recebeu `-3`. O formulário confirmou a validação. A leitura conservou a
seleção com texto a 200%, e o clique moveu o painel esquerdo do SSC.
O Narrador abriu e houve realce de foco visível. A fala permanece por
verificar. O ambiente expôs um monitor a 96 DPI. A composição IME,
a transição de DPI e o aceite de fluidez percebida seguem em aberto.
[Observações do desktop](../ecossistema/evidencias/alpha16-2026-11-27/desktop.json)

## Benchmarks

Cinco cargas equivalentes com cinco amostras intercaladas após um
aquecimento, incluindo abertura de processo. O benchmark conferiu a
saída de cada execução. O C foi compilado com `gcc -O2 -std=c11 -static`.
Python calculou divisão e resto de inteiros com o mesmo truncamento.
O concorrente AssisScript anterior foi reconstruído a partir de `c8a3b52`.
As tabelas mostram medianas em milissegundos.

| Host | Carga | AssisScript anterior | Alpha.16 | C | Python |
| --- | --- | ---: | ---: | ---: | ---: |
| Windows x64 | Aritmética | 41,48 | 40,68 | 28,17 | 6.044,61 |
| Windows x64 | Collatz | 123,74 | 124,49 | 65,91 | 9.092,45 |
| Windows x64 | Divisão e resto constantes | 293,81 | 84,24 | 49,90 | 17.117,97 |
| Windows x64 | Alocação | 39,33 | 33,73 | 99,01 | 581,18 |
| Windows x64 | Indexação de string | 14,73 | 15,23 | 9,38 | 73,17 |
| Linux x64 em WSL2 | Aritmética | 20,18 | 19,85 | 18,99 | 3.678,52 |
| Linux x64 em WSL2 | Collatz | 80,70 | 82,22 | 58,36 | 5.626,74 |
| Linux x64 em WSL2 | Divisão e resto constantes | 221,73 | 61,73 | 34,88 | 6.817,39 |
| Linux x64 em WSL2 | Alocação | 20,92 | 22,00 | 15,73 | 411,54 |
| Linux x64 em WSL2 | Indexação de string | 0,85 | 0,93 | 1,02 | 19,27 |

O programa com divisão e resto constantes rodou **3,49× mais rápido**
no Windows e **3,59× mais rápido** no Linux em relação à versão anterior.
As demais cargas ficaram próximas do AssisScript anterior, com diferenças
na alocação entre os ambientes. A medição repetida de compilação do
`inline_fanout` ficou em 52,23 ms no candidato e 48,37 ms na base Windows.
O acesso direto ao IR elimina a busca linear nessa etapa. O ensaio mediu
a compilação como um todo e o ganho observado se concentra na execução
da divisão e do resto.
[Amostras Windows](../ecossistema/evidencias/alpha16-2026-11-27/bench-windows.json) ·
[Amostras Linux](../ecossistema/evidencias/alpha16-2026-11-27/bench-linux.json) ·
[Compilação Windows](../ecossistema/evidencias/alpha16-2026-11-27/backend-windows.json) ·
[Compilação Linux](../ecossistema/evidencias/alpha16-2026-11-27/backend-linux.json)

## Validação de runtime e distribuição

A matriz com as reexecuções aprovou **608 casos no Windows x64** (6 pulados)
e **574 no Ubuntu WSL2 x64** (28 pulados). No Windows, a reexecução resolveu
um bloqueio transitório de limpeza no JSON e usou a DLL libcurl do Git
para a suíte Net. No Linux, as suítes de depuração e rede passaram com
GDB e libcurl instalados na distribuição isolada. O teste de permissão
da CLI passou após alinhar a expectativa à mensagem emitida.
[Windows](../ecossistema/evidencias/alpha16-2026-11-27/native-windows.json) ·
[Linux](../ecossistema/evidencias/alpha16-2026-11-27/native-linux.json)

Por host, **76/76 exemplos** e os dois desfechos do RPG passaram. O
Node passou **94 testes** após sincronizar o manifesto de instalação.
ASIS restaurou a cópia de **42.963.592 bytes com 32 MiB** de espaço de
endereçamento no Linux. A matriz de portabilidade emitiu os cinco
formatos em ambos os hosts x64. O compilador Linux ARM64 gerou e executou
um teste aritmético via QEMU. Os compiladores macOS x64 e ARM64 foram
gerados com Zig e verificados estruturalmente. A execução nesses dois
alvos macOS continua pendente. A referência congelada conferiu 57
arquivos e conserva 16 cenários de integração como pendentes.
[Busca Windows](../ecossistema/evidencias/alpha16-2026-11-27/segments-windows.json) ·
[Busca Linux](../ecossistema/evidencias/alpha16-2026-11-27/segments-linux.json) ·
[Portabilidade Windows](../ecossistema/evidencias/alpha16-2026-11-27/ports-windows.json) ·
[Portabilidade Linux](../ecossistema/evidencias/alpha16-2026-11-27/ports-linux.json)

## Régua e pendências

O candidato registra **58,80%, 0/5 gates**. A importação cobre HTML
estático explícito. Composição IME, bidi, imagens, live regions,
identidade incremental/editor e aceite visual multimonitor continuam
em M3. O SDK geral, células e inscrições, isolamento nos alvos
restantes, broker e partição de origem/perfil, RSS/disco e perfis
órfãos mantêm as entregas de M4–M6 em aberto. Migração, compactação
seletiva, crawler conectado ao broker, relevância e consulta no
Browser seguem em M7/M8. M9 ainda exige CI nativa nos alvos
anunciados, 24 horas de carga integrada e aceite por terceiro.
[Régua](../ecossistema/PROGRESSO.md) · [Fila integral](../ecossistema/FILA-M0-M1.md)

## Reprodução

```text
python tests/test-backend-evolution.py
python tests/test-htmlstatic.py
python tests/test-frame-editing.py
python tests/test-searchsegments.py
python tools/check-frame-visual.py --output build/session/visual-final
python tools/benchmark-native.py --cc gcc --samples 5 --baseline <compilador-c8a3b52> --output <resultado>
python tools/report-ecosystem-progress.py --check
python tools/generate-install-manifest.py --check
```

## Instalação e arquivos de distribuição

O compilador ativo do Windows, a DLL gráfica e o worker foram atualizados.
O instalador conferiu **964 arquivos** no prefixo isolado e no instalado.
Os dois executaram o formulário, o HTML com salto de fragmento e a
restauração seguida de consulta. A remoção isolada preservou o arquivo
de teste do usuário. O backup da instalação anterior está em
`build/session/previous-assisscript`.

O VS Code confirmou `assisscript-local.assisscript@3.3.0-alpha.16`.
No Windows, a verificação conferiu **75 hashes** e executou 16 casos com
o VSIX extraído e 16 casos no perfil instalado. A extração Linux x64
passou nos mesmos 16 casos. O PE do VS Code e o do terminal têm o mesmo
SHA-256. A extensão anterior fica em
`build/session/previous-vscode-extension`.

| Arquivo | SHA-256 |
| --- | --- |
| Compilador Windows x64 | `197406b1dd159ed78636f1e20fa45713a46a803d7b3404416a56da6517083e09` |
| [VSIX alpha.16](../../assisscript-3.3.0-alpha.16.vsix) | `82e0b0360de8234347d69ba6ce6aaad35a94a7b36b5297b86932c0971ebf0afe` |
| ZIP Windows x64 em `dist` | `4b69eb465e1d69403dd45eda20f50ea858db3a7e939d986f14be9e5120de9194` |

Os inventários de verificação local ficam em
`build/session/windows-distribution.json`, `vsix-active-windows.json`,
`vsix-isolated-windows.json` e `vsix-extracted-linux.json`.
O destino da publicação é a
[branch de continuação](https://github.com/Vibe-O-Coder/AssisScript/tree/work/ecosystem-2026-11-27).

## Conferência da publicação

GitHub recebeu o [commit de implementação](https://github.com/Vibe-O-Coder/AssisScript/commit/7f23e0c3ba344cae59efa4d7d50dc1b853df5eb9).
O fetch independente confirmou o commit e a árvore Git
`97249da3c6e0ff4f102d1b8bb4098a0d99898fcd`. Conferimos na árvore remota o
VSIX, os compiladores, o instalador e o relatório. O conector do GitHub
retornou HTTP 403 ao criar a PR de rascunho. O adendo fica na mesma
branch de trabalho.

O Narrador iniciado para o teste permaneceu aberto após as tentativas
de encerramento. O Windows retornou acesso negado ao encerrar o
processo por esta sessão.
