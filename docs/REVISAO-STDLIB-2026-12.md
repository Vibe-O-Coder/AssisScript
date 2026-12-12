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
| `std/io.assis` (novo) | `read_line`, `argc`/`argv`, `env` (Linux e Windows). |
| `std/list.assis` (novo) | `sort`, `sort_by`, `index_of`, `binary_search`, `count`, `sum`, `min_index`/`max_index`, `dedup`. |
| Nomes impróprios | Parâmetros `AssisFodase`/`FodaseAssis` das funções `legacy_*` renomeados (API inalterada). |

## Próximos itens, em ordem

| Prioridade | Item | Por quê |
|---|---|---|
| P1 | `io::exit(codigo)` e `env` no macOS | Hoje: `return` de `main` e Linux/Windows. |
| P0 | `fs`: `read_all(caminho)`, `write_all(caminho, dados)`, `exists`, `list_dir` com `Result` | Hoje é `file_open` com ponteiro bruto. |
| P1 | Coleções: `Set<T>`, `Deque<T>`, iteração de `HashMap` | `sort`/`index_of`/`binary_search` já estão em `std/list`. |
| P1 | `csv`, `encoding` (hex/base64) e `json` em `slice<byte>` | Hoje `text`/`*byte`; migrar para a convenção. |
| P1 | `random::system_bytes` (getrandom/BCryptGenRandom) | Necessário para o navegador (tokens, TLS, privacidade). |
| P2 | Data e hora civil (`time::now_utc`, ISO-8601) | Logs, cabeçalhos HTTP, cookies. |
| P2 | `unicode`: maiúsculas/minúsculas fora do ASCII, normalização | O navegador vai precisar para busca e formulários. |
