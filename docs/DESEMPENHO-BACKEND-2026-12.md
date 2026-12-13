# Backend x86_64: otimizações de dezembro de 2026

Comparação direta com C em [benchmarks/c-comparativo](../benchmarks/c-comparativo).
Cada carga tem um `.assis` e um `.c` com a mesma saída. Reproduza com:

```sh
python3 benchmarks/c-comparativo/comparar.py --amostras 5
ASSIS_BIN=caminho/do/compilador-antigo python3 benchmarks/c-comparativo/comparar.py
```

## Resultado (Linux x86_64, gcc, melhor de 5, inclui início do processo)

Razão = tempo AssisScript / tempo C `-O2`. Menor é melhor.

| Carga | O que exercita | Antes | Depois |
| --- | --- | ---: | ---: |
| loop | aritmética inteira em laço | 1,8x | 1,3x |
| calls | chamada de função pura pequena | 1,3x | 1,2x |
| mandel | f64 em laço apertado | 3,4x | 2,3x |
| sieve | `Array<int>` grande, escrita com passo | 2,0x | 2,0x |
| hash | `HashMap<int,int>` set/get | 3,7x | 3,2x |
| fib | recursão | 5,3x | 5,3x |
| matmul | `Array<f64>`, índice `i*n+j` | 9,4x | 5,4x |
| array | `push` + soma de `Array<int>` | 6,3x | 5,5x |
| objects | método de classe + `value struct` | 15,3x | 5,9x |

O código gerado já empata com C `-O0` em fib/calls e o supera em loop,
mandel, matmul. A distância restante para `-O2` vem principalmente de
chamadas de método não inlinadas (`push`, `get`, `set` das coleções), de
checagens de limite que não são provadas fora do laço e de recursão que o
GCC transforma em laço (fib).

## O que mudou no gerador

- **Mais registradores.** O alocador por coloração usa também R8–R11
  (caller-saved). Cada chamada salva e recarrega esses registradores em slots
  fixos do quadro (endereçados por RBP, sem mover RSP). Locais de referência
  (objetos, coleções, ponteiros) também entram, exceto quando o backend
  precisa do endereço do local (`&x`, `move(x)`, `free(x)`, troca de `own`).
  Locais `own`/`defer` interferem com todos, porque o drop no fim do escopo é
  um uso implícito. ARM64 continua com os 4 registradores anteriores.
- **f64 em XMM.** Árvores de `+ - * /`, negação, conversão de `int` e leituras
  de array/campo ficam em XMM0–XMM5, sem passar por RAX a cada operação.
  Comparações usam `ucomisd` com a ordem certa para NaN (falso). XMM6+ não são
  usados por serem callee-saved no ABI Windows.
- **Índices sem push/pop.** Quando o índice não chama nem escreve, a base local
  é lida depois dele. O mesmo vale para operandos de `+`, `<` etc.
- **Atualização no lugar.** `x = x op k`, `x += y` e `x = k` operam direto no
  registrador ou no slot; comparações registrador×imediato/registrador
  dispensam cópias.
- **Rotação de laço.** O teste escalar do `while`/`for` é repetido na aresta
  de volta: um desvio condicional por iteração em vez de dois.
- **Checagens frias.** Falhas de nulo, limite, divisão por zero e pilha saltam
  para stubs depois do epílogo; o caminho normal segue sem desvio tomado.
- **Devirtualização.** Programa inteiro é conhecido: se nenhuma classe abaixo
  da classe estática sobrescreve o método, a chamada é direta (inclui os
  métodos das coleções).
- **`value struct`.** Construção pequena com stores diretos em vez de
  `rep stosb`; ler `p.x` de um local Copy não copia o registro inteiro.
- **Prólogo.** Parâmetros vão direto da pilha para o registrador.

Semântica preservada: ordem de avaliação observável, overflow modular,
IEEE, mensagens e códigos de erro em execução. `--no-opt` e `--symbols`
mantêm os caminhos anteriores (rotação e stubs frios ficam desligados com
`--symbols` para manter os sites de depuração).

## Próximos passos de maior ganho

1. Inline de métodos pequenos (`Array.push/get/set`, `HashMap.get`) e de
   funções puras com argumentos não triviais.
2. `self` em registrador dentro de métodos.
3. Provar limites de `a[i*n+j]` e hoistar a carga de `_data`/`_length` em
   laços sem chamadas.
4. Passagem de argumentos em registradores (ABI interna), hoje pela pilha.

## Backend SSA (etapa 1)

`src/ssa.h` é o novo gerador x86_64 (Linux, Windows e macOS x64). Ele lê a IR
tipada de `backend_ir.h`, nunca a AST, e cobre por enquanto funções cujos
locais, parâmetros e resultado são `int` ou `bool`: `if`/`while`/`break`/
`continue`, `&&`/`||` preguiçosos, `if` como valor, chamadas diretas,
recursão em cauda e `print`. Qualquer outra construção faz a função voltar
inteira para o gerador acumulador, que continua igual. As duas famílias de
funções se chamam livremente.

- **Construção SSA** (Braun et al.) direto dos blocos da IR, com dobra de
  constantes, remoção de phis triviais e de código morto.
- **Inline antes da alocação de registradores**: funções SSA pequenas (até
  48 instruções, 3 níveis) são expandidas dentro do chamador.
- **Alocação linear** sobre RBX, R12–R14 (preservados) e RSI, RDI, R8–R11.
  Valores vivos através de uma chamada só usam os preservados ou uma vaga do
  quadro; RAX, RCX e RDX ficam como rascunho.
- **Argumentos em registradores** entre funções SSA (RDI, RSI, R8–R11). Cada
  função SSA mantém a entrada antiga pela pilha para o gerador acumulador,
  ponteiros de função e o início do programa.
- **Emissão** com comparação fundida ao desvio, rotação de laço e as mesmas
  checagens frias e motivos de erro (divisão por zero, deslocamento, pilha).

Desligado com `--no-opt`, `--symbols`, `--no-ssa` e no alvo página (o ARM64
entrou depois; veja "Backend SSA no ARM64").
`ASSIS_SSA_DUMP=1` mostra a SSA alocada; `ASSIS_SSA_REGS=n` reduz os
registradores para testar vagas no quadro. `tests/test-ssa.py` compara
programas aleatórios entre SSA, `--no-ssa` e `--no-opt`.

Resultado: fib 5,2x → 3,0x do C `-O2`; as demais cargas usam `Array`,
objetos ou `f64` e ainda passam pelo gerador antigo. Próximas etapas: métodos
com `self` em registrador, `Array<int>` com limites içados para fora do laço,
`f64` em XMM e outros inteiros (`u8`, `u64`, `i32`).

## Backend SSA (etapa 2)

A SSA passou a cobrir a maior parte do código que não usa texto nem
`value struct`:

- **Tipos.** Todos os inteiros (`i8` a `u64`, `byte`), com a mesma
  normalização do gerador acumulador depois de cada operação (sinal ou
  zeros); comparações, divisão e `>>` sem sinal para `u16`/`u32`/`u64`.
  `f64` vive em XMM2–XMM15 (XMM0/XMM1 são rascunho); comparações seguem IEEE
  (falso com NaN) e conversões para inteiro mantêm a saturação. Referências
  (objetos, coleções, ponteiros) são valores comuns.
- **Memória explícita.** Leituras e escritas de campo, de `Array`, de buffer e
  de ponteiro carregam base, índice escalado, deslocamento e uma classe de
  alias (campo no deslocamento X, elemento de coleção/buffer, ponteiro
  bruto). Checagens de nulo e de limite são valores próprios, com o mesmo
  motivo e linha de erro.
- **Métodos.** `self` é o primeiro argumento em registrador; métodos
  pequenos (como `Array.push/get/set` e `HashMap.get`) são expandidos no
  chamador antes da alocação. Chamadas virtuais sem sobrescrita viram
  diretas; as demais usam a vtable. Construtores, `[a, b]`, `alloc`,
  `free`, `assert` e liberação de locais `own` também entram.
- **Otimizações novas.** Numeração de valores por dominância (contas e
  checagens repetidas somem), reaproveitamento de leituras já feitas no bloco
  (inclusive o valor recém-escrito) e movimentação de código invariante para
  antes do laço: contas, leituras de campos de objeto (por exemplo
  `_length` e `_data` de um `Array`) e as checagens do cabeçalho do laço. Com
  isso, `s[j] = 0` num laço vira uma comparação com o tamanho já em
  registrador e uma escrita.

Resultado (Linux x86_64, melhor de 5, razão AssisScript / C `-O2`):

| Carga | Etapa 1 | Etapa 2 |
| --- | ---: | ---: |
| array | 5,2x | 2,4x |
| hash | 4,0x | 1,8x |
| mandel | 2,3x | 1,1x |
| matmul | 5,4x | 2,1x |
| sieve | 2,1x | 1,3x |
| sha256 | 3,6x | 2,3x |
| sort | 0,9x | 0,6x |
| objects | 5,3x | igual (0,26 s nas duas; a razão oscila com o C) |

`objects` ainda usa o gerador antigo, porque passa um `value struct` por
valor; funções que imprimem `f64` diretamente ou manipulam `text`/fatias
também continuam nele. `ASSIS_SSA_WHY=1` mostra, para cada função que ficou
fora da SSA, a linha de `src/ssa.h` que recusou. `tests/test-ssa.py` agora
alterna programas só com `int`/`bool` e programas com `f64`, inteiros
estreitos, `Array`, classes, herança e despacho virtual, incluindo índices
fora dos limites.

## Backend SSA (etapa 3): `value struct`

Um `value struct` com até oito campos escalares (inteiros, `bool`, `f64`,
referências) não toca mais a memória enquanto fica em locais, argumentos e
retornos: cada campo é uma variável SSA própria (substituição escalar).

- **Locais.** `let p: P = new P(...)`, `p = q`, `p.x` e `p.y` viram cópias e
  leituras de valores SSA; só quando o struct é gravado num objeto, numa
  coleção ou num ponteiro ele volta a ser escrito campo a campo.
- **Funções com `value struct`.** Uma função que recebe ou devolve um
  `value struct` passa a ser expandida inteira no chamador (até 160 valores,
  6 níveis, fora do orçamento normal de inline). A versão fora de linha
  continua no gerador acumulador para os chamadores que ficam nele.
- **Segunda passada.** Uma função que só falha na primeira passada por causa
  dessas chamadas (como `main` em `objects`) é construída de novo com inline.

Resultado: `objects` caiu de 0,26 s para 0,035 s (5,3x para 0,7x do C
`-O2`). As demais cargas não mudaram. `tests/test-ssa.py` passou a gerar um
`value struct` com `int`, `f64` e `i32`, passado e devolvido por funções e
métodos.

## Backend SSA (etapa 4): laços e alocação

- **Campos em registrador nos laços.** Um campo de objeto escrito dentro de
  um laço (mesma base, definida fora e não nula) vira um valor SSA: uma
  leitura antes do laço, phis dentro e a escrita em cada saída. Vale quando
  nada mais no laço pode ler ou escrever esse campo (chamadas, ponteiros
  brutos, outra base no mesmo deslocamento). `Array.push` num laço deixa de
  ler e gravar `_length`, `_capacity` e `_data` na memória a cada volta.
- **Alias.** Os buffers internos das coleções e os de `alloc<T>(n)` recém
  criados nunca se sobrepõem a campos; liberar um buffer não invalida o que
  já foi lido.
- **Checagens de limite.** Some a checagem dominada por `i < n` com `i >= 0`
  provado (laço que começa em constante não negativa e soma 1). Num laço
  contado `while (j < n) { ... a[base + j] ... j += 1; }` cuja única saída é
  o cabeçalho e que não tem chamadas nem outras falhas possíveis, as
  checagens do primeiro e do último índice vão para antes do laço. Se dois
  acessos diferentes do mesmo laço estourarem, a linha do erro pode ser a do
  outro acesso.
- **Recursão com acumulador.** `return f(a)` e `return x + f(a)` (inteiro de
  64 bits) dentro de `f` viram um salto para um cabeçalho com os parâmetros
  como phis e um acumulador; `fib` passa a fazer uma chamada por volta.
  Como na chamada de cauda simples, uma recursão assim não esgota mais a
  pilha no build otimizado (`--no-opt` mantém a recursão).
  `tests/test-v32.js` testa o estouro de pilha com `1 + 2 * rec(n - 1)`.
- **Alocação de registradores.** Cada valor tem segmentos de vida por bloco,
  então dois valores dividem um registrador nos buracos um do outro (o
  caminho de saída de um laço, por exemplo); dicas pelo phi que o valor
  alimenta e pelo primeiro operando; `lea` para somas de três operandos.

O laço interno de `matmul` caiu de 17 para 10 instruções, e a soma de
`array` de 6 para 5. O que falta em `array` é o crescimento do buffer: o
runtime copia para um bloco novo em vez de usar `mremap` como o `realloc`
do C (com `reserve` antes, o `push` fica no tempo do C).

Próximas etapas: `realloc` no runtime, `print` de `f64` e textos, e
iteração de `HashMap`.

## Backend SSA (etapa 5): fatias, agregados fora de linha e cobertura

- **Fatias.** `slice<T>` vira um par (ponteiro, tamanho) de valores SSA:
  `utf8("...")`, `slice_of`, `len`, índice e `print` de texto. Recortes
  mantêm as duas checagens do gerador antigo (falha 9).
- **Agregados fora de linha.** Funções que recebem ou devolvem `value struct`
  ou fatia ganham corpo próprio: os escalares vão nos registradores de
  argumento (até 6) e o resultado (até 8 escalares) volta em RAX, RDX, RCX,
  RSI, RDI, R8, R9 e R10. A entrada pela pilha (gerador antigo, ponteiros
  de função, vtables) carrega os campos pelos ponteiros de sempre e grava o
  resultado pelo ponteiro oculto. Chamadas a funções que ficaram no gerador
  antigo e chamadas virtuais com agregados usam temporários na pilha.
- **Mais construções na SSA.** `print(f64)`, `move()` de local e de campo,
  closures e ponteiros de função, `enum` por valor (palavras de 64 bits com a
  tag primeiro) e `match`, `try_new`, `value struct` dentro de `value struct`
  e de variantes (até 16 escalares), arrays de `value struct`, funções
  `extern` e chamadas com mais de seis argumentos.

Resultado (razão AssisScript / C -O2, melhor de 5): array 2,3x → 1,8x,
sha256 2,2x → 1,9x, strmap 1,5x → 0,9x; as demais cargas ficaram iguais.
Quase todo o prelúdio (String, StringMap, parse, fmt) agora passa pela SSA.

Ainda no gerador antigo: o tipo `text` legado e locais de texto, `f32`,
arquivos (`File`), valores de runtime (`readln`, argumentos), `value struct`
com mais de 16 escalares e closures que recebem fatias.
`ASSIS_SSA_WHY=1` mostra a linha de `src/ssa.h` que recusou cada função
(com `bvN`, o tipo de valor do IR que faltou).

## Backend SSA no ARM64

Linux ARM64 e macOS ARM64 usam a mesma SSA do x86_64: construção, passes e
alocação são os de `src/ssa.h`, que agora recebe os registradores do alvo
(`ssa_arg_regs`, `ssa_callee_regs`, `ssa_any_regs`, `ssa_xmm_regs`,
`ssa_xcallee_regs`). Só a emissão é própria, em `src/ssa_arm64.h`.

- **Registradores.** Argumentos entre funções SSA em x4–x9; inteiros e
  referências em x4–x15 e, para valores vivos através de chamadas, x19–x26 e
  x28 (salvos pela própria função). `f64` em d2–d7 e d16–d31, e em d8–d15
  quando atravessa uma chamada (no x86_64 esse caso vai para o quadro).
  Rascunho: x0–x3, x16, x17, d0, d1. x18 (plataforma) e x27 (estado do
  runtime) não são tocados.
- **ABI.** Igual à do gerador ARM64: a entrada pela pilha (16 bytes por
  argumento) carrega os argumentos nos registradores e cai na entrada SSA;
  o resultado volta em x0 (`f64` como bits). Funções SSA e do gerador
  acumulador se chamam livremente.
- **Emissão.** Comparação fundida ao desvio (`b.cond` direto para o bloco),
  formas imediatas de `add`/`sub`/`cmp`, endereçamento `[base, índice, lsl]`,
  checagens frias compartilhadas no fim da função, rotação de laço.
  Conversões com saturação reaproveitam `a_cast` do gerador ARM64, então o
  resultado é o mesmo do `--no-ssa`.
- **Cobertura.** `ssa_arm64_supported` aceita só os tipos de valor que o
  emissor conhece; qualquer valor novo (criado para o x86_64) deixa a função
  inteira no gerador acumulador. Hoje as mesmas funções entram na SSA nos
  dois alvos (exemplos e benchmarks de `benchmarks/c-comparativo`).

Depois dos PRs 48, 49, 51 e 52, o emissor ARM64 também cobre value
structs e fatias em registradores (resultado em x0–x3 e x10–x13), closures e
ponteiros de função (inclusive com agregados), `try_new`, texto legado
(`SV_STRLEN`/`SV_STREQ`), `f32` (bits em registrador inteiro, operações por
`a_operation`/`a_cast` do gerador ARM64), intrínsecos de runtime (`SV_RT`,
inclusive `File` e `__assis_grow`), `is`/`as`, locais com `&` e `assert`
com mensagem. Em exemplos, `tests/cases` e benchmarks, o número de funções
SSA no ARM64 é o mesmo do x86_64, exceto um `c_callback` usado como inteiro.

Teste sem máquina ARM: `python3 tests/test-ssa.py --alvo linux-arm64
--executor qemu-aarch64-static` (o CI roda `tests/test-ssa.py` nativo nos
jobs ARM64). Sob qemu (que só aproxima o custo por instrução), o ganho
sobre `--no-ssa` foi: objects 21,6x, calls 11,2x, loop 6,2x, sha256 5,9x,
hash 4,7x, array 4,0x, sieve 3,1x, sort 2,8x, matmul 2,8x, fib 2,3x, mandel
1,7x, strmap 1,1x.
