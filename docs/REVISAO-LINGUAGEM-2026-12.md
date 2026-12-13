# Revisão do AssisScript como linguagem completa (dezembro de 2026)

Base: `master` em 7907cd0 (3.3.0-alpha.17 + legibilidade, docs e backend).
Método: programas de sonda compilados com `bin/assis` reconstruído do código-fonte,
leitura de `src/`, `stdlib/` e `docs/guia/`. Cada lacuna abaixo foi reproduzida
com um programa real; nada aqui é suposição sobre o código.

## Resumo

O núcleo já é de uma linguagem séria: compilador nativo (x86_64 e ARM64; ELF, PE
e Mach-O), ownership com empréstimos verificados, safe por padrão com inferência,
generics com inferência, enums com dados e `match` exaustivo, closures curtas,
módulos e namespaces, testes embutidos, depurador e extensão do VS Code.

O que separa o AssisScript de uma linguagem "de verdade" no uso diário é quase
todo **texto e ergonomia do dia a dia**: não dá para concatenar textos, passar
`text` para uma função safe, guardar textos em `Array`/`HashMap`/campos em código
safe, imprimir um `f64` em decimal ou percorrer uma lista com `for (x in xs)`.
Quem chega de Python, JS, Rust ou Go esbarra nisso nos primeiros dez minutos.

## Prioridades

- **P0** bloqueia programas comuns. Fazer primeiro.
- **P1** atrito diário forte; tem contorno, mas feio.
- **P2** completa a linguagem; pode esperar o ecossistema começar.

### P0: texto de primeira classe em código safe

| Sonda | Resultado hoje |
|---|---|
| `fn n(s: text): int { return len(s); }` chamada de `main` | "safe exige own/borrow na assinatura" |
| `borrow s: text` | "borrow exige o nome de um own ou borrow gerenciado" |
| `fn nome(): text { return "abc"; }` | "safe exige own/borrow no retorno" |
| `struct P { let nome: text; }` | "safe exige campos de referência own" |
| `["a", "b"]`, `HashMap<text, int>` | "safe exige coleções sem text de vida externa" |
| `val b = a + "cd";` | "operação incompatível entre text e text" |
| `"n = ${n}"` | imprime literalmente `${n}` |
| `val t = "abc"; nome_slice(t)` | "não é possível usar text como slice<byte>" (o literal direto funciona) |
| `std/strings` (`starts_with`, `contains`...) | não é safe: recebe `text` |

Proposta (em fases, sem quebrar código antigo):

1. **`text` como visão emprestada imutável.** Em parâmetro de função safe,
   `s: text` passa a significar empréstimo de leitura (igual a `slice<byte>`
   hoje). Literais têm vida estática; `String.view()` empresta do dono. Assim
   `std/strings` vira safe só mudando assinaturas.
2. **Coerção `text` → `slice<byte>`** para variáveis cujo valor é literal
   (o compilador já marca `static_text`).
3. **Tipo `String` dono no prelúdio** (hoje `unicode::String`), com `+`,
   `+=`, `==`, `<`, `len`, `slice`, `find`, `split`, `trim`, `to_upper`,
   `to_lower`, `replace`, `parse_int`, `parse_f64`.
4. **Interpolação** `"total: ${n}"` desaçucarada para um `String` construído
   com `append`/`append_int`/`append_decimal`.
5. **Coleções de texto**: `Array<String>` e `HashMap<String, V>` com donos
   (elementos `own`), liberados pela coleção.

### P0: saída numérica

- `print(1.5)` imprime `0x1.8000000000000p+0`. Precisa imprimir `1.5`
  (algoritmo de menor representação que volta ao mesmo valor, como Ryu ou
  Grisu). O hexadecimal pode continuar disponível como `print_hex(x)`.
- Faltam `sqrt`, `floor`, `ceil`, `round`, `pow`, `sin`, `cos`, `log`, `exp`,
  `PI`, `INF`, `NAN`, `is_nan` (sonda: "função desconhecida: sqrt").

### P1: ergonomia de controle de fluxo

| Recurso | Hoje | Proposta |
|---|---|---|
| `for (x in xs)` / `for (i in 0..n)` | erro de sintaxe | **implementado nesta revisão** (PR de for-in) |
| `?` para `Result`/`Option` | "caractere inesperado: 0x3f" | **implementado** (PR de controle de fluxo): `val v = f()?;` devolve o `Err`/`None` cedo |
| `match` em inteiros, textos e `_` | "esperado identificador" | **implementado**: valores, listas, intervalos `a..b` e `_` (também em enums) |
| `if` como expressão / ternário | erro | **implementado**: `val y = if (c) 1 else 0;` |
| `defer` | só `defer free(x);` | **implementado**: `defer qualquer_instrucao;` e `defer { ... }` |
| tuplas | erro | `(int, int)` e `val (a, b) = par();` |
| `Option`/`Result` | exigem `import "std/errors.assis"` | prelúdio automático |

### P1: diagnósticos

- Todo erro sai com o código `A001`; o editor não consegue agrupar nem
  documentar por código. **Implementado nesta revisão**: códigos por categoria
  (sintaxe, nomes, tipos, ownership, safe/efeitos), com `A001` restando só como
  genérico.
- A dica é escolhida por palavras soltas da mensagem: qualquer erro que contenha
  "borrow" ganha "Encerre o empréstimo anterior...", inclusive "safe exige
  own/borrow na assinatura". **Corrigido nesta revisão** com dicas por categoria.
- Mensagens citam tokens internos (`esperado -; encontrado '{'` para um tipo
  tupla). Vale revisar as 20 mensagens de sintaxe mais comuns.

### P1: biblioteca padrão

| Área | Situação | O que falta |
|---|---|---|
| Texto (`std/strings`, `csv`, `encoding`, `json`) | APIs em `text`, fora de safe | migrar para `text` emprestado (P0.1) |
| Coleções | `Array`, `HashMap` | `Set`, `Deque`, `sort()`/`sort_by(cmp)` como método, `index_of`, `reverse`, `slice`, iteração de `HashMap` |
| Ordenação | `sort_ints(xs)` não aceita `xs` local em safe ("referência gerenciada não pode escapar"); `algorithms::sort` safe existe mas é pouco visível | `xs.sort()` e `sort_by` genérico |
| Sistema | `arg_count`/`arg_copy`, `cli::argument` | `args(): Array<String>`, `env(nome)`, `exit(codigo)`, `read_line()` simples |
| Arquivos | `file_open` devolve ponteiro bruto | `fs::read_text(caminho): Result<String, IoError>`, `fs::write_text`, listar diretório, caminhos |
| Tempo | `monotonic_ms`, `civil_ms`, `time::Deadline` | data/hora civil formatada (ISO-8601), duração |
| Matemática | `min/max/clamp/abs` de int | float (ver P0), `pow`, `gcd`, checked/saturating ops visíveis |
| Aleatório | `random::Random` (xorshift) | fonte segura do sistema (`getrandom`/`BCryptGenRandom`) para o navegador |
| Erros | `IntResult` + `Result<T,E>` genérico | tipo de erro padrão com mensagem, `?` |
| Legado | `stdlib/math.assis` tem `legacy_*` com nomes de parâmetro impróprios (`AssisFodase`) | renomear parâmetros (não muda a API) |

### P2: sistema de tipos e linguagem

- **Traits/interfaces** (`trait Forma { fn area(self): int; }`): hoje só herança
  de classe. Necessário para `sort_by`, `Display`/`to_string`, iteradores
  genéricos e para o navegador (widgets, provedores).
- **Restrições em generics** (`fn max<T: Ord>`).
- **Iteradores** genéricos usados por `for-in` (hoje `for-in` cobre intervalo e
  coleções indexáveis).
- **Concorrência**: threads/tarefas e canais. O navegador vai precisar
  (rede, renderização e UI separadas).
- **Strings formatadas** com largura/precisão (`format("{:.2}", x)`).
- **Gerenciador de pacotes** com versões (hoje `packages.h` resolve locais).

## Ordem sugerida de implementação

1. Diagnósticos por categoria e dicas certas (feito nesta revisão).
2. `for (x in xs)` e `for (i in a..b)` (feito nesta revisão).
3. `text` emprestado em safe + `std/strings` safe (P0.1 e P0.2).
4. `print` de `f64` em decimal e funções de ponto flutuante (P0). **Feito**: `print`/`write`
   usam `fmt::append_f64` (menor decimal exato); `std/math` tem as funções.
5. `String` no prelúdio com `+` e interpolação (P0.3 e P0.4). **Feito**: `String` sem import,
   `+`, `+=`, comparações, `"${...}"`, campos `own nome: String` e `Array<String>`
   (guia, capítulo 7).
6. `?`, `match` literal, `if` expressão, `defer` geral (P1).
7. Coleções de `String`, métodos de coleção e `fs`/`env`/`args` (P1).
8. Traits e restrições de generics (P2), antes de começar o AssisBrowser. **Feito**:
   `trait`, `implements`, métodos padrão, `<T: Trait>`, valores e `Array<Trait>` com
   despacho pela classe real (guia, capítulo 12). Traits genéricos
   (`trait Comparavel<T>`, `<T: Comparavel<T>>`, `Comparavel<int>` como tipo): **feito**.
   Classes genéricas implementando traits (`class Caixa<T> implements Forma`): **feito**
   (falta só `implements Comparavel<T>` com o próprio parâmetro da classe). Trait
   genérico usando outro trait genérico nos métodos: **feito**. `HashMap<String, V>`: **feito**
   (vira `collections::StringMap<V>` ou `owned::OwnedStringMap<V>`).

Itens 3 a 5 tocam o gerador de código (coerções, runtime de `print`); devem
esperar a frente de inlining de coleções terminar para não conflitar.
