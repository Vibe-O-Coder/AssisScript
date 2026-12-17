# 7. Coleções e texto

## Array<T>: lista que cresce

```assis
fn main() {
    let numeros = [10, 20, 30];
    numeros.push(40);
    numeros[0] += 1;
    print("tamanho:", len(numeros), "último:", numeros.pop());
    for (let i = 0; i < len(numeros); i++) {
        print(numeros[i]);
    }
}
```

| Operação | Efeito |
|---|---|
| `[a, b, c]` | Cria com valores iniciais. |
| `lista.push(x)` | Acrescenta no fim. |
| `lista.pop()` | Remove e devolve o último. |
| `lista.insert(i, x)` / `lista.remove(i)` | Insere / remove na posição `i`. |
| `lista[i]` | Lê ou altera; índice fora do limite encerra o programa com erro. |
| `len(lista)` | Quantidade de elementos. |
| `lista.try_get(i, saida)` | Leitura que devolve `false` em vez de falhar. |

`Array<T>` guarda valores simples (números, `bool`, `value struct`). Para
guardar recursos com dono, use `owned::OwnedArray<T>` (veja
[COLECOES.md](../COLECOES.md)).

Passe listas para funções normalmente: o parâmetro é um empréstimo. Se a
função altera a lista com métodos (`push`, `clear`...), o compilador deduz o
empréstimo exclusivo; escreva `mut lista: Array<int>` quando quiser deixar
isso visível.

## HashMap<K, V>: dicionário

```assis
fn main() {
    let idade_por_id = new HashMap<int, int>();
    idade_por_id.set(1, 30);
    idade_por_id.set(2, 25);
    print(idade_por_id.get(1));
    print(idade_por_id.get_or(9, 0));
}
```

- `set(chave, valor)` grava; `get(chave)` lê e falha se a chave não existir.
- `get_or(chave, padrao)` devolve `padrao` quando a chave não existe.
- `has(chave)`, `remove(chave)` e `keys()` completam o básico.
- `for (chave in mapa)` percorre as chaves (em ordem não especificada), e
  `for (v in mapa.values())` percorre os valores. O laço usa uma cópia das
  chaves, então pode alterar o mapa dentro dele:

```assis
fn main() {
    let estoque = new HashMap<int, int>();
    estoque.set(10, 3);
    estoque.set(20, 0);
    for (id in estoque) {
        if (estoque.get(id) == 0) { estoque.remove(id); }
    }
    print(len(estoque));
}
```

- `keys()` e `values()` devolvem um `Array` novo com dono: guarde com
  `own chaves = mapa.keys()` ou use direto no `for`.

### Chaves de texto: `HashMap<String, V>`

Com `String` como chave, o mapa guarda uma cópia de cada chave, então a
chave pode vir de qualquer lugar (um literal, um `String`, um pedaço de um
arquivo):

```assis
fn contar(texto: slice<byte>): HashMap<String, int> {
    let contagem = new HashMap<String, int>();
    let inicio = 0;
    for (i in 0..len(texto) + 1) {
        if (i == len(texto) || texto[i] == ' ') {
            if (i > inicio) {
                val palavra = slice_of(texto, inicio, i - inicio);
                contagem.set(palavra, contagem.get_or(palavra, 0) + 1);
            }
            inicio = i + 1;
        }
    }
    return contagem;
}

fn main() {
    own contagem = contar("o rato roeu a roupa do rei de roma o rato");
    print(contagem.get("rato"), len(contagem));
    for (i in 0..len(contagem)) { print(contagem.key_at(i), contagem.value_at(i)); }

    let nomes = new HashMap<String, String>();
    nomes.set("ana", "Ana Lima");
    print(nomes.get("ana"));
}
```

- Mesmos métodos: `set`, `get`, `get_or`, `has`, `remove`, `len(m)`; percorra
  com `key_at(i)` e `value_at(i)` (ordem de inserção até o primeiro `remove`).
- Valor com dono (`String`, classe, trait): `get` devolve um empréstimo e não há
  `get_or`. Não misture `remove` (que muda o mapa) e `get` na mesma instrução.
- Por baixo, é `collections::StringMap<V>` (valores simples) ou
  `owned::OwnedStringMap<V>` (valores com dono).

## Texto

Existem três formas de texto, cada uma para um uso:

| Forma | O que é | Quando usar |
|---|---|---|
| `"literal"` / `text` | Texto fixo do programa | Mensagens e constantes. |
| `String` | Texto que cresce e é dono da memória | Montar, guardar e devolver texto. |
| `slice<byte>` | Uma visão emprestada de bytes | Receber texto em funções. |

`String` está sempre disponível, sem `import` (é o mesmo tipo que
`unicode::String`). Ele libera a própria memória quando o dono sai de escopo.

### Mostrar na tela

- `print(a, b, c)` separa por espaço e pula linha.
- `write(a, b, c)` escreve tudo junto, sem espaço nem quebra.

```assis
fn main() {
    print("HP", 54, "/", 54);
    write("sem ", "separador", "\n");
}
```

### Montar texto: `+` e `"${...}"`

```assis
fn main() {
    val nome = "Ana";
    val idade = 30;
    val frase = "Olá, ${nome}! Você tem ${idade} anos.";
    print(frase);
    val outra = nome + " tem " + idade + " anos";
    print(outra);
    print("dobro: ${idade * 2}, maior de idade: ${idade >= 18}");
}
```

- `"... ${expressão} ..."` monta um `String`. Dentro de `${ }` vale qualquer
  expressão de texto, `String`, número ou `bool`. Para escrever `${` literal,
  use `\${`.
- `a + b` monta um `String` quando um dos lados é `String` ou os dois são
  texto. Números e `bool` à direita viram texto: `"n = " + 5`. `1 + 2 + "x"`
  soma primeiro (`"3x"`), como em JavaScript.
- `a + b + c` monta um único texto (não cria cópias intermediárias).
- Números `f64` aparecem em decimal.

### Acrescentar, comparar e buscar

```assis
fn main() {
    let log = new String();
    for (i in 0..3) {
        log += "passo ${i}; ";
    }
    log += 42;
    print(log, len(log));

    val a = "abc" + "";
    print(a == "abc", a != "x", a < "abd");
    print(a.contains("bc"), a.starts_with("ab"), a.ends_with("c"), a.find("c"));
    val copia = a.copy();
    print(copia, copia.is_empty());
}
```

| Operação | Efeito |
|---|---|
| `s += x` | Acrescenta no fim, sem copiar `s`. `x` pode ser texto, `String`, número ou `bool`. |
| `==`, `!=`, `<`, `<=`, `>`, `>=` | Comparam os bytes (ordem de código Unicode). |
| `len(s)` | Tamanho em **bytes**. |
| `s.contains(x)`, `s.starts_with(x)`, `s.ends_with(x)`, `s.find(x)` | Buscas; `find` devolve o índice ou `-1`. |
| `s.copy()` | Cópia independente. |
| `s.is_empty()`, `s.clear()` | Testa e esvazia. |
| `s.push(x)`, `s.push_int(n)`, `s.push_bool(b)` | O mesmo que `+=`, com nome. |

Um `String` entra direto onde se espera `slice<byte>`, então todas as funções
de `std/str.assis` aceitam `String`.

### Texto em funções, campos e listas

```assis
struct Pessoa { own nome: String; let idade: int; }

fn rotulo(p: Pessoa): String {
    return p.nome + " (" + p.idade + ")";
}

fn juntar(nomes: Array<String>): String {
    let out = new String();
    for (i in 0..len(nomes)) {
        if (i > 0) { out += ", "; }
        out += nomes[i];
    }
    return out;
}

fn main() {
    let p = new Pessoa("Ana", 30);
    p.nome += " Silva";
    print(rotulo(p));

    let nomes: Array<String> = ["Bia", "Caio"];
    nomes.push("Duda");
    for (nome in nomes) { print("- ${nome}"); }
    print(juntar(nomes));
}
```

- Campo de texto: `own nome: String`. O objeto é dono do texto.
- Parâmetro `nome: String` empresta o texto; `own nome: String` recebe a posse.
- Retorno `: String` entrega um texto novo a quem chamou.
- `Array<String>` guarda textos com dono: `push` recebe a posse, `lista[i]`
  empresta, e a lista libera todos no fim.
- Um texto literal vira `String` sozinho onde um `String` é esperado:
  `new Pessoa("Ana", 30)`, `let s: String = "x";`.

Uma restrição: texto montado com `+` ou `"${...}"` não pode ficar na condição
de um `while` nem do lado direito de `&&`/`||`, porque o compilador monta o
texto antes da instrução. Guarde-o numa variável antes.

### Receber texto numa função

```assis
fn contar_a(texto: slice<byte>): int {
    let total = 0;
    for (let i = 0; i < len(texto); i++) {
        if (texto[i] == 'a') { total++; }
    }
    return total;
}

fn main() {
    print(contar_a("banana"));
}
```

`len` e o índice contam **bytes**, não letras. Para caracteres acentuados ou
emojis, use as funções de `std/unicode.assis` e `std/graphemes.assis`.

### Texto longo, bytes crus e texto devolvido por função

Literais vizinhos se juntam em tempo de compilação, como em C. Assim um texto
longo pode ocupar várias linhas sem `+` e sem alocar:

```assis
fn ajuda(): borrow(static) slice<byte> {
    return "uso: programa [opções]\n"
           "  -h  ajuda\n"
           "  -v  versão";
}

fn main() {
    print(ajuda());
    borrow png: slice<byte> = b"\x89PNG\r\n\x1a\n";
    print(len(png), int(png[0]));
}
```

- `borrow(static)` no retorno diz que a função devolve texto que vive o
  programa inteiro: um literal, `utf8("...")`, `b"..."`, um `val` com literal
  ou o resultado de outra função `borrow(static)`. Devolver um parâmetro ou um
  texto montado é erro.
- `b"..."` é um literal de **bytes**: `\xHH` grava o byte `HH` (em `"\x89"` o
  escape é o ponto de código U+0089, que ocupa 2 bytes em UTF-8). Ele é um
  `slice<byte>` e pode conter zeros; `\u` não é aceito.
- Para escrever números como texto dentro de bytes, use
  `binary::Buffer.append_int(n)` ([BIBLIOTECA-binary.md](../BIBLIOTECA-binary.md)).

### Buscar, comparar e dividir texto

`std/str.assis` faz isso em código safe, sem alocar:

```assis
import "std/str.assis";

fn main() {
    val linha = "ana, 30 ,recife";
    let c = 0;
    while (c >= 0) {
        val p = str::split_next(linha, ",", c);
        print(str::trim(str::piece(linha, p)));
        c = p.next;
    }
    print(str::starts_with(linha, "ana"), str::find(linha, "30"));
}
```

Um `val` com texto literal pode ser passado onde se espera `slice<byte>`,
como o próprio literal. Lista completa: [BIBLIOTECA-str.md](../BIBLIOTECA-str.md).

Mais detalhes: [RECURSOS-E-FATIAS.md](../RECURSOS-E-FATIAS.md),
[BIBLIOTECA-unicode.md](../BIBLIOTECA-unicode.md),
[BIBLIOTECA-texto.md](../BIBLIOTECA-texto.md).

Para definir comportamentos comuns a vários tipos (como "tudo que tem área"), veja [Traits](12-traits.md).

## Outras coleções: std/collections

`std/collections.assis` traz o que falta além de `Array` e `HashMap`:

| Tipo | Uso |
|---|---|
| `StringMap<V>` / `StringSet` | dicionário / conjunto com chave de texto qualquer |
| `Set<T>` | conjunto de números, sem repetição |
| `OrderedMap<K, V>` | dicionário percorrido na ordem de inserção |
| `Deque<T>` | fila e pilha: entra e sai pelas duas pontas |
| `Heap<T>` | fila de prioridade |

```assis
import "std/collections.assis";

fn contar(borrow frase: slice<byte>) {
    own vezes = new collections::StringMap<int>();
    let inicio = 0;
    for (i in 0..len(frase) + 1) {
        if (i == len(frase) || frase[i] == ' ') {
            val palavra = slice_of(frase, inicio, i - inicio);
            vezes.set(palavra, vezes.get_or(palavra, 0) + 1);
            inicio = i + 1;
        }
    }
    for (i in 0..vezes.size()) {
        print(vezes.key_at(i), vezes.value_at(i));
    }
}

fn main() {
    contar("um dois um tres um");
    own fila = new collections::Deque<int>();
    fila.push_back(10);
    fila.push_back(20);
    print(fila.pop_front());
}
```

Percorra qualquer uma pelo índice, de `0` até `size()`. Detalhes em
[BIBLIOTECA-collections.md](../BIBLIOTECA-collections.md).

## Bytes, hashes, caminhos e datas

| Biblioteca | Para quê | Exemplo |
|---|---|---|
| `std/binary.assis` | bytes com dono (`binary::Buffer`) e inteiros big/little endian | `pacote.push_u32_be(n)` |
| `std/hash.assis` | SHA-256, HMAC, CRC-32, FNV | `own h = hash::sha256(dados);` |
| `std/codec.assis` | hexadecimal, Base64, `%XX` de URL | `own t = codec::hex_encode(h.as_slice());` |
| `std/path.assis` | partes de caminhos de arquivo | `path::extension("foto.png")` |
| `std/date.assis` | data e hora UTC, ISO-8601 | `own s = date::iso(date::now_utc());` |

```assis
import "std/hash.assis";
import "std/codec.assis";
import "std/date.assis";
import "std/path.assis";

fn main() {
    own resumo = hash::sha256("conteúdo do arquivo");
    own hex = codec::hex_encode(resumo.as_slice());
    own quando = date::iso(date::now_utc());
    print(path::stem("dados/relatorio.csv"), hex, quando);
}
```

Funções que devolvem `own` (como `hash::sha256` ou `date::iso`) precisam de
uma variável `own` antes de ir para `print`. Manuais:
[binary](../BIBLIOTECA-binary.md), [hash](../BIBLIOTECA-hash.md),
[codec](../BIBLIOTECA-codec.md), [path](../BIBLIOTECA-path.md),
[date](../BIBLIOTECA-date.md).

## Próximo passo

[Closures](08-closures.md).
