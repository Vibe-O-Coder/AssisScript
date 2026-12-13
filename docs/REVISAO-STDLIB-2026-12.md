# Revisão da biblioteca padrão (dezembro de 2026)

Complementa [REVISAO-LINGUAGEM-2026-12.md](REVISAO-LINGUAGEM-2026-12.md).
Escopo: os módulos de uso geral. Os módulos do ecossistema (`page*`, `frame*`,
`htdl`, `fluxstyle`, `sanscript`, `search*`, `viewer`, `window`) ficam para a
etapa 3.

## Diagnóstico

A stdlib tem **duas gerações** convivendo:

| Geração | Módulos | Situação |
|---|---|---|
| Antiga (2.x/3.1), em `text` e ponteiros, sem namespace | `strings`, `csv`, `encoding`, `convert`, `memory`, partes de `algorithms` e `math` | Só funciona em `unsafe`. Nomes globais (`contains`, `split`, `String`) colidem entre si e com código do usuário. |
| Nova (3.3), safe, com namespace | `parse`, `unicode`, `json`, `cli`, `time`, `events`, `owned`, `process`, `net`, `http`, `httpurl`, `random` | Funciona em safe, mas com convenções diferentes: `parse` recebe `slice<byte>`, `json` e `log` recebem `*byte` + tamanho, `process` recebe `*byte` terminado em zero. |

Consequência prática: um programa safe simples (ler uma linha, dividir por
vírgula, converter números, calcular uma média com casas decimais) precisava
misturar três estilos de API ou cair em `unsafe`.

## Convenção proposta (e adotada daqui em diante)

1. **Entrada de texto**: `borrow x: slice<byte>`. Literais, `val nome = "..."`
   e `unicode::String.as_slice()` entram direto.
2. **Texto dono**: `unicode::String`. `strings::String` (antigo) fica só para
   compatibilidade.
3. **Recortes de saída**: `borrow(origem) slice<byte>`, sem alocação.
4. **Falha recuperável**: `parse::Parsed<T>` ou `Result<T, E>`; nada de
   `assert` para dado externo.
5. **Namespace obrigatório** em módulo novo; módulos antigos ganham substitutos
   com namespace em vez de mudar de nome (não quebra código existente).
6. Toda função nova `pure` ou `safe`, documentada em `BIBLIOTECA-*.md` e com
   teste em `tests/test-stdlib-core.py`.

## Feito nesta revisão

| Item | Detalhe |
|---|---|
| `std/str.assis` (novo) | Texto em safe sobre `slice<byte>`: `equals`, `compare`, `starts_with`, `ends_with`, `find`, `find_last`, `contains`, `count`, `trim*`, `split_next`/`piece`, classificação ASCII. Sem alocação. |
| `val nome = "literal"` → `slice<byte>` | O compilador trata o nome como o próprio literal ao passar para `slice<byte>` (era erro). `let` continua recusado, porque pode ser reatribuído. |
| `std/math.assis` | Inteiros: `sign`, `gcd`, `lcm`, `pow_int`. Ponto flutuante: `PI`, `E`, `sqrt` (exata), `floor`, `ceil`, `round`, `trunc`, `exp`, `ln`, `log2`, `log10`, `pow`, `sin`, `cos`, `tan`, `atan`, `atan2`, `hypot`, `is_nan`... todas `pure`, sem libc, conferidas contra a libm do Python. |
| `std/fmt.assis` (novo) | `append_f64` (menor decimal exato, como o `repr` do Python), `append_fixed` (casas fixas com arredondamento exato), `append_padded`. |
| `std/io.assis` (novo) | `read_line`, `argc`/`argv`, `env` e `exit` (Linux, Windows e macOS). |
| `std/list.assis` (novo) | `sort`/`sort_by` (introsort: 1 milhão de `int` em 70 ms, antes 192 ms com heapsort), `index_of`, `binary_search`, `count`, `sum`, `min_index`/`max_index`, `dedup`. |
| `std/fs.assis` (novo) | `open`, `read_text` (UTF-8 inteiro, sem cortar caracteres entre blocos), `write_text`, `append_text`, `exists`, `remove`, `rename` (atômico), `error`. |
| `std/random` (sistema) | `system_fill`, `system_u64`, `system_range`: getrandom (Linux), BCryptGenRandom (Windows), arc4random_buf (macOS). |
| `std/fs` (pastas e binário) | `read_binary`/`write_binary`, `size`, `is_file`/`is_dir`, `make_dir`/`remove_dir`, `open_dir` com `Dir.next(nome)`. |
| `std/json` (árvore e escrita) | `json::parse` para `Document` (`get`, `at`, `first`/`next`, `string`, `number_or`, `int_or`, `bool_or`) e `Writer` com vírgulas automáticas; sem depender mais de `std/strings`. Conferido contra o `json` do Python. |
| `std/table` (novo) | CSV/TSV em `slice<byte>`: `parse_csv` para `Table` (`field`, `column_of`) e `CsvWriter`. Conferido contra o `csv` do Python. |
| Compilador: imports C sob demanda | `extern` só entra na tabela de imports se for alcançável a partir de `main`; importar `std/io` ou `std/random` sem usar as funções com C deixa o programa sem libc, como antes. |
| Nomes impróprios | Parâmetros `AssisFodase`/`FodaseAssis` das funções `legacy_*` renomeados (API inalterada). |

## Próximos itens, em ordem

Já resolvidos desde a primeira versão desta lista: `io::exit` e `env` no
macOS, `random::system_fill`/`system_u64`/`system_range`, pastas e binário em
`std/fs`, `json::Document`/`json::Writer` e `std/table` para CSV (acima);
`Set<T>`, `Deque<T>`, mapas percorríveis (`StringMap`, `OrderedMap`),
hex/Base64/percent-encoding e data civil ISO-8601/HTTP, todos da frente
"bibliotecas" (seção no fim).

| Prioridade | Item | Por quê / o que bloqueia |
|---|---|---|
| P1 | Iteração de `HashMap` intrínseco em safe | Precisa do compilador (`keys()` não devolve `own`); `StringMap`/`OrderedMap` cobrem até lá. |
| P2 | `unicode`: maiúsculas/minúsculas fora do ASCII, normalização | **Caixa feita** em `std/casing` (Unicode 17, tabelas geradas de UCD fixado). Falta normalização NFC/NFD. |

## Conclusão da revisão (12 de dezembro de 2026)

A revisão da linguagem e da stdlib está encerrada. Além da tabela acima, a
linguagem ganhou `print` de `f64` em decimal, `HashMap<String, V>` e traits
genéricos (`trait Comparavel<T>`, `<T: Comparavel<T>>`); ver
`REVISAO-LINGUAGEM-2026-12.md`, item 8. Os dois itens restantes da stdlib
(iteração de `HashMap` intrínseco em safe e maiúsculas/minúsculas fora do
ASCII) e o último da linguagem (classes genéricas com `implements`) não
bloqueiam programas comuns; ficam para quando o AssisBrowser precisar deles.
A próxima frente é a reescrita SSA do gerador de código.

## Atritos de compilador vistos ao escrever a stdlib

- Dentro de `unsafe { }`, `alloc<byte>(len(param_slice) + 1)` é recusado com
  "referência gerenciada não pode escapar"; guardar `len(...)` num `val` antes
  do bloco resolve. A mensagem não ajuda a achar isso.
- `own` não pode ser reatribuído, então buffers que crescem exigem uma classe
  (`unicode::String`) ou tamanho conhecido antes.
- Resultado `own` não pode ir direto para `print(...)`; precisa de `own t = ...;`.
- `file_open` só aceita `text`; caminhos dinâmicos passam por um buffer legado
  em `unsafe` (encapsulado em `fs::open`).

## Bibliotecas novas e otimizações (frente "bibliotecas", dezembro de 2026)

Seis módulos safe novos, todos com namespace, entrada `slice<byte>` e saída
`unicode::String` / `binary::Buffer`, conforme a convenção acima. Testes em
`tests/test-stdlib-extra.py` (`make test-stdlib-extra`), conferidos contra
`hashlib`, `hmac`, `zlib`, `base64`, `datetime` e `sorted()` do Python.

| Módulo | Conteúdo |
|---|---|
| `std/binary` | `binary::Buffer` (bytes com dono, sem exigir UTF-8), inteiros big/little endian, `equals_constant_time` |
| `std/collections` | `StringMap<V>`/`StringSet` (chave de texto qualquer, cópia própria), `Set<T>`, `OrderedMap<K, V>`, `Deque<T>`, `Heap<T>`; todos percorríveis por índice |
| `std/hash` | `sha256`/`Sha256`, `hmac_sha256`, `sha1`/`Sha1`, `crc32`/`Crc32`, `fnv1a_32`, `fnv1a_64` |
| `std/codec` | hexadecimal, Base64 padrão e URL, percent-encoding (RFC 3986) |
| `std/path` | `base_name`, `dir_name`, `extension`, `stem`, `is_absolute`, `join`, `normalize` (`/`, `\` e `C:`) |
| `std/date` | `DateTime` UTC, Unix ms ↔ calendário, ISO-8601 (ler e escrever), data do HTTP, dia da semana, `add_days`/`add_months` |
| `std/random` (extras) | `next_f64`, `range_f64`, `next_bool`, `chance`, `shuffle`, `pick_index`, `clock_seed` |

Catálogo: `unicode` e `parse` passam a obrigatórios (são dependência dos
módulos novos e a base da convenção) e os seis módulos novos entram como
obrigatórios. Isso também mantém o instalador do Windows abaixo do limite de
63 bibliotecas opcionais da máscara de 64 bits.

### Medições (Linux x86-64, `benchmarks/c-comparativo`, melhor de 3)

| Carga | Antes | Depois | C -O2 |
|---|---|---|---|
| `sort`: 5 × 1 milhão de `int` | 1,18 s (heapsort) | 0,50 s (introsort) | 0,58 s (`qsort`) |
| `sha256`: 32 MiB | 1,57 s (u32, cópia byte a byte) | 0,40 s | 0,11 s |
| `strmap`: 1 milhão de `set`/`get_or` com chave de texto | não existia | 0,27 s | 0,14 s |

### Achados da auditoria para outras frentes

| Achado | Onde | Sugestão |
|---|---|---|
| Aritmética `u32` sai ~1,8x mais lenta que `int` com máscara `& 0xffffffff` | gerador de código | Tratar `u32` sem extensões/máscaras redundantes na reescrita SSA. `hash` usa `int` mascarado até lá. |
| `pure fn` pequena com `u32` (`rotr`) não é inlinada: 0,87 s contra 0,54 s com a expressão escrita no lugar | inliner (PR 31) | Incluir funções puras de uma expressão com tipos inteiros sem sinal. |
| `unicode::String.append_int` aloca um buffer no heap a cada chamada e `append` revalida UTF-8 de dígitos ASCII gerados internamente | `std/unicode` | Escrever os dígitos direto no buffer reservado. Avisado à frente de `String`. |
| `HashMap.keys()` não devolve `own` em código safe, então um mapa não pode ser percorrido sem `unsafe` | coleções intrínsecas | Iterador de HashMap no compilador; até lá `StringMap`/`OrderedMap` cobrem o caso. |
| `HashMap<text, V>` e classes genéricas com `T = text` são recusadas em safe para texto vindo de fora | coleções / ownership | `StringMap`/`StringSet` resolvem na biblioteca. |
| `algorithms::sort_ints` (API legada) não pode chamar o `sort` safe (contrato `borrow`) e continua heapsort | `std/algorithms` | Migrar chamadores para `sort`. |
| `std/list` (PR 33) usa heapsort em `sort`/`sort_by` | `std/list` | O introsort de `algorithms::sort` serve de base; avisado à frente de `list`. |
| Não há aleatoriedade do sistema operacional | runtime | Intrínseco `system_random(buffer)` (getrandom / BCryptGenRandom / arc4random_buf) para tokens e TLS do navegador. |
| `own` devolvido por função não pode ir direto para `print(...)` | ownership | Aceitar temporário `own` como argumento emprestado e liberá-lo no fim da instrução. |
