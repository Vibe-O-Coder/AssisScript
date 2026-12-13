# 13. A biblioteca padrão no dia a dia

Os capítulos anteriores ensinaram a linguagem. Este mostra as bibliotecas que
resolvem as tarefas de todo programa: ler a entrada, mexer em arquivos,
mostrar números, ordenar listas, ler JSON e CSV e sortear valores. Todas
funcionam em código `safe` (sem `unsafe { }`) e seguem as mesmas regras:

- **Texto de entrada** é `slice<byte>`: um literal, um `val` com literal ou um
  `String` entram direto.
- **Texto de saída** vai para um `String` que você cria e passa para a função.
  A função limpa o `String` antes de escrever.
- **Falha** é um `bool` (`false`) ou um valor que diz se deu certo (`ok()`).
  Nenhuma dessas bibliotecas encerra o programa por causa de dado ruim.

Cada biblioteca é importada pelo caminho, como em
`import "std/fs.assis";`. Os manuais completos estão em `docs/BIBLIOTECA-*.md`
(links no fim de cada seção).

## Entrada do programa: `std/io`

| Função | O que faz |
|---|---|
| `io::read_line(linha)` | Lê a próxima linha da entrada padrão, sem o `\n`. `false` quando a entrada acaba. |
| `io::argc()` / `io::argv(i, saida)` | Quantos argumentos e o argumento `i` (o `0` é o próprio programa). |
| `io::env(nome, saida)` | Variável de ambiente; `false` se não existe. |
| `io::exit(codigo)` | Encerra o programa na hora, de qualquer função. |

```assis
import "std/io.assis";

fn main(): int {
    let linha = new String();
    if (!io::argv(1, linha)) {
        print("uso: saudacao <nome>");
        return 1;
    }
    print("Olá, ${linha}!");
    if (io::env("HOME", linha)) { print("sua pasta:", linha); }
    let total = 0;
    while (io::read_line(linha)) { total += len(linha); }
    print("bytes lidos:", total);
    return 0;
}
```

Dentro de `main`, `return codigo;` continua sendo o jeito normal de terminar.
Use `io::exit` quando o erro aparece longe de `main`:

```assis
import "std/io.assis";

fn validar(n: int) {
    if (n < 0) {
        print("número negativo; encerrando");
        io::exit(3);
    }
}

fn main() {
    validar(5);
    validar(-1);
    print("não chega aqui");
}
```

`io::exit` não roda o `drop` de quem ainda está vivo: feche arquivos antes.
No Linux e no macOS o sistema guarda só os 8 bits baixos do código (0 a 255).
Manual: [BIBLIOTECA-io.md](../BIBLIOTECA-io.md).

## Arquivos e pastas: `std/fs`

```assis
import "std/fs.assis";

fn main(): int {
    val caminho = "notas.txt";
    if (!fs::write_text(caminho, "primeira linha\n")) {
        print("não consegui gravar; código", fs::error());
        return 1;
    }
    fs::append_text(caminho, "segunda linha\n");
    let texto = new String();
    if (fs::read_text(caminho, texto)) { write(texto); }
    print("tamanho:", fs::size(caminho));
    fs::remove(caminho);
    return 0;
}
```

| Função | O que faz |
|---|---|
| `read_text(caminho, saida)` | Lê o arquivo inteiro. `false` se não abre ou se não é UTF-8 válido. |
| `write_text(caminho, dados)` / `append_text(...)` | Grava tudo (cria ou substitui) / acrescenta no fim. |
| `read_binary` / `write_binary` | O mesmo para bytes quaisquer, com `binary::Buffer`. |
| `exists`, `is_file`, `is_dir`, `size` | Perguntas sobre o caminho. `size` dá `-1` se não existe. |
| `remove`, `rename` | Apagar e renomear. `rename` substitui o destino de uma vez só. |
| `make_dir`, `remove_dir`, `open_dir` | Criar, apagar (vazia) e percorrer pastas. |
| `error()` | Código do sistema da última falha. Leia logo depois do `false`. |

Para gravar sem risco de deixar um arquivo pela metade, grave num temporário e
depois `fs::rename(temporario, final)`.

Percorrer uma pasta:

```assis
import "std/fs.assis";

fn main() {
    own pasta = fs::open_dir(".");
    let nome = new String();
    while (pasta.next(nome)) {
        if (fs::is_dir(nome)) { print("[pasta]", nome); }
        else { print(fs::size(nome), nome); }
    }
}
```

A ordem dos nomes é a do sistema (não vem ordenada) e `.`/`..` não aparecem.
A pasta fecha sozinha quando `pasta` sai de escopo. Para juntar e separar
partes de caminhos use `std/path` ([capítulo 7](07-colecoes-e-texto.md)).
Manual: [BIBLIOTECA-fs.md](../BIBLIOTECA-fs.md).

## Números na tela: `print`, `std/fmt` e `std/math`

`print` mostra `f64` em decimal, com o menor número de dígitos que representa
o valor exato (como Python e JavaScript). Para casas fixas ou zeros à
esquerda, use `std/fmt`:

```assis
import "std/fmt.assis";
import "std/math.assis";

fn main() {
    val preco = 19.9;
    print(preco, preco * 3.0, 1.0 / 3.0);
    let s = new String();
    fmt::append_fixed(s, preco * 3.0, 2);
    s += " | ";
    fmt::append_padded(s, 42, 5, '0');
    print(s);
    print(sqrt(2.0), floor(2.7), pow(2.0, 10.0), gcd(12, 18), PI);
}
```

Saída:

<!-- check: skip -->
```text
19.9 59.699999999999996 0.3333333333333333
59.70 | 00042
1.4142135623730951 2 1024 6 3.141592653589793
```

| Biblioteca | Principais funções |
|---|---|
| `std/fmt` | `append_f64` (igual ao `print`), `append_fixed(s, x, casas)`, `append_padded(s, n, largura, preenchimento)`, `f64_text(x)` |
| `std/math` | `min`, `max`, `clamp`, `abs`, `gcd`, `lcm`, `pow_int`; em `f64`: `sqrt`, `floor`, `ceil`, `round`, `pow`, `exp`, `ln`, `log10`, `sin`, `cos`, `atan2`, `hypot`, `PI`, `E` |

As funções de `std/math` não têm namespace (chame `sqrt(x)`, não
`math::sqrt(x)`) e são todas `pure`. Lembre que não há conversão automática:
`preco * 3` é erro, escreva `preco * 3.0` ou `preco * f64(n)`.
Manuais: [BIBLIOTECA-fmt.md](../BIBLIOTECA-fmt.md),
[BIBLIOTECA-matematica.md](../BIBLIOTECA-matematica.md).

## Listas e texto: `std/list` e `std/str`

```assis
import "std/list.assis";
import "std/str.assis";

fn main() {
    let notas = [7, 10, 4, 9];
    list::sort(notas);
    print(notas[0], notas[3], list::binary_search(notas, 9));
    list::sort_by(notas, (a, b) => a > b);
    print(notas[0], list::sum(notas), list::max_index(notas));

    val linha = "  ana;bia;caio  ";
    val limpa = str::trim(linha);
    print(str::count_pieces(limpa, ";"), str::starts_with(limpa, "ana"));
    let p = str::split_next(limpa, ";", 0);
    while (true) {
        print(str::piece(limpa, p));
        if (p.next < 0) { break; }
        p = str::split_next(limpa, ";", p.next);
    }
}
```

- `list::sort` ordena no lugar em O(n log n) mesmo no pior caso (introsort:
  1 milhão de `int` em cerca de 70 ms). `sort_by` recebe a regra "a vem antes
  de b" como closure.
- Também há `index_of`, `count`, `min_index`, `max_index`, `is_sorted`,
  `sum_f64`, `reverse` e `dedup`.
- `std/str` trabalha sobre `slice<byte>` sem alocar: `equals`, `compare`,
  `find`, `contains`, `count`, `trim`, `split_next`/`piece` e a classificação
  ASCII (`is_digit`, `upper`...). Separadores são texto (`";"`), não `byte`.
- Para maiúsculas e minúsculas com acentos e qualquer alfabeto, use
  `std/casing`: `casing::to_upper`, `to_lower` e `equals_ignore_case` seguem o
  Unicode 17 (`"ação"` vira `"AÇÃO"`, `"straße"` vira `"STRASSE"`).

```assis
import "std/casing.assis";

fn main() {
    own grito = casing::to_upper("Olá, João!");
    print(grito);
    print(casing::equals_ignore_case("SÃO PAULO", "são paulo"));
}
```

Manuais: [BIBLIOTECA-list.md](../BIBLIOTECA-list.md),
[BIBLIOTECA-str.md](../BIBLIOTECA-str.md),
[BIBLIOTECA-casing.md](../BIBLIOTECA-casing.md).

## JSON: `std/json`

`json::parse` monta uma árvore. Cada nó é um `int`, e `-1` quer dizer "não
existe". Todas as consultas aceitam `-1`, então dá para encadear
`doc.get(doc.get(raiz, "a"), "b")` sem checar o meio.

```assis
import "std/json.assis";

fn main() {
    own doc = json::parse("{\"nome\": \"Ana\", \"idade\": 31, \"tags\": [\"a\", \"b\"]}");
    if (!doc.ok()) { print("JSON inválido no byte", doc.error_at()); return; }
    val raiz = doc.root();
    let nome = new String();
    doc.string(doc.get(raiz, "nome"), nome);
    print(nome, doc.int_or(doc.get(raiz, "idade"), 0));
    let e = doc.first(doc.get(raiz, "tags"));
    while (e >= 0) {
        doc.string(doc.value(e), nome);
        print("tag:", nome);
        e = doc.next(e);
    }

    own w = new json::Writer();
    w.begin_object();
    w.key("ok"); w.boolean(true);
    w.key("total"); w.number(2.5);
    w.end_object();
    print(w.output());
}
```

`number_or`, `int_or` e `bool_or` devolvem o padrão quando o tipo não confere.
O `Writer` coloca as vírgulas sozinho e `ok()` fica `false` se a ordem das
chamadas estiver errada. Manual: [BIBLIOTECA-json.md](../BIBLIOTECA-json.md).

## CSV e planilhas: `std/table`

```assis
import "std/table.assis";

fn main() {
    own t = table::parse_csv("nome;preço\ncafé;12\npão;\"3,50\"\n", ';');
    if (!t.ok()) { print("CSV inválido no byte", t.error_at()); return; }
    val preco = t.column_of("preço");
    for (linha in 1..t.rows()) {
        print(t.field(linha, 0), t.field(linha, preco));
    }

    own w = new table::CsvWriter(',');
    w.field("nome"); w.field("cidade"); w.end_row();
    w.field("Ana"); w.field("São Paulo, SP"); w.end_row();
    write(w.output());
}
```

O separador é um `byte`: `','` para CSV, `';'` para planilhas em português e
`'\t'` para TSV. Aspas, `""` dentro de aspas e quebras de linha dentro de
campos seguem a RFC 4180. Para ler de um arquivo, use `fs::read_text` e passe
o `String`. Manual: [BIBLIOTECA-table.md](../BIBLIOTECA-table.md).

## Sorteios: `std/random`

```assis
import "std/random.assis";

fn main() {
    print("dado:", random::system_range(1, 7));
    print("token:", random::system_u64());
    let rng = new random::Random(random::clock_seed());
    print(rng.next_f64() < 1.0, rng.chance(0.5) || true);
}
```

- `system_range`, `system_u64` e `system_fill` pedem números ao sistema
  operacional (getrandom no Linux, BCryptGenRandom no Windows,
  arc4random_buf no macOS). Use para senhas, tokens e chaves.
- `random::Random(semente)` é rápido e repetível: a mesma semente dá a mesma
  sequência. Use para jogos, simulações e testes. Tem `next_f64`,
  `range_f64`, `next_bool`, `chance`, `random::shuffle` e
  `random::pick_index`.

Manual: [BIBLIOTECA-random.md](../BIBLIOTECA-random.md).

## Mapa das bibliotecas

| Preciso de... | Biblioteca | Onde está explicada |
|---|---|---|
| Texto que cresce | `String` (sem import) | [capítulo 7](07-colecoes-e-texto.md) |
| Buscar e dividir texto sem alocar | `std/str` | acima |
| Maiúsculas/minúsculas com acentos, comparar sem caixa | `std/casing` | acima |
| Dicionário com chave de texto | `HashMap<String, V>` ou `collections::StringMap` | [capítulo 7](07-colecoes-e-texto.md) |
| Conjunto, fila, pilha, prioridade | `std/collections` | [capítulo 7](07-colecoes-e-texto.md) |
| Bytes, inteiros big/little endian | `std/binary` | [capítulo 7](07-colecoes-e-texto.md) |
| SHA-256, HMAC, CRC-32 | `std/hash` | [capítulo 7](07-colecoes-e-texto.md) |
| Hexadecimal, Base64, `%XX` | `std/codec` | [capítulo 7](07-colecoes-e-texto.md) |
| Caminhos de arquivo | `std/path` | [capítulo 7](07-colecoes-e-texto.md) |
| Data e hora (ISO-8601) | `std/date` | [capítulo 7](07-colecoes-e-texto.md) |
| Ler entrada, argumentos, sair | `std/io` | acima |
| Arquivos e pastas | `std/fs` | acima |
| Casas decimais, matemática | `std/fmt`, `std/math` | acima |
| Ordenar e buscar em listas | `std/list` | acima |
| JSON, CSV | `std/json`, `std/table` | acima |
| Números aleatórios | `std/random` | acima |

As bibliotecas antigas `std/strings`, `std/csv`, `std/encoding`,
`std/convert` e `std/memory` continuam existindo para código legado, mas só
funcionam dentro de `unsafe`. Em código novo, prefira as da tabela.

## Fim do guia

Você viu a linguagem inteira e as bibliotecas do dia a dia. Para consultar
depressa, use a [referência rápida](REFERENCIA-RAPIDA.md); quando o compilador
reclamar, veja os [erros comuns](ERROS-COMUNS.md).
