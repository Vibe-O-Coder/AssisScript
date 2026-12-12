# std/collections.assis

Coleções que completam `Array<T>` e `HashMap<K, V>`, em código **safe**.
Importe `import "std/collections.assis";` e use o prefixo `collections::`.

| Tipo | Para quê | Custo |
|---|---|---|
| `StringMap<V>` | dicionário com **chave de texto** vinda de qualquer lugar (entrada, arquivo, `unicode::String`) | O(tamanho da chave) esperado |
| `StringSet` | conjunto de textos | idem |
| `Set<T>` | conjunto de `int`, `byte` ou `bool` | O(1) esperado |
| `OrderedMap<K, V>` | dicionário que se percorre na ordem de inserção | O(1) esperado; `remove` O(n) |
| `Deque<T>` | fila e pilha: push/pop nas duas pontas | O(1) amortizado |
| `Heap<T>` | fila de prioridade (menor primeiro, maior primeiro ou outra ordem) | O(log n) |

`HashMap<text, V>` só aceita literais como chave em código safe; para texto
lido em tempo de execução use `StringMap`, que guarda a própria cópia da
chave (a origem pode mudar ou sumir depois).

```assis
import "std/collections.assis";

fn contar_palavras(borrow frase: slice<byte>) {
    own contagem = new collections::StringMap<int>();
    let inicio = 0;
    for (i in 0..len(frase) + 1) {
        if (i == len(frase) || frase[i] == ' ') {
            val palavra = slice_of(frase, inicio, i - inicio);
            contagem.set(palavra, contagem.get_or(palavra, 0) + 1);
            inicio = i + 1;
        }
    }
    for (i in 0..contagem.size()) {
        print(contagem.key_at(i), contagem.value_at(i));
    }
}

fn main() {
    contar_palavras("o rato roeu a roupa do rei de roma o rato");

    own fila = new collections::Deque<int>();
    fila.push_back(1); fila.push_back(2); fila.push_front(0);
    print(fila.pop_front(), fila.pop_back());   // 0 2

    own tarefas = new collections::Heap<int>((a, b) => a < b);
    tarefas.push(5); tarefas.push(1); tarefas.push(3);
    print(tarefas.pop(), tarefas.pop());        // 1 3
}
```

## Percorrer

Nenhuma coleção aloca para ser percorrida: use o índice.

```text
for (i in 0..mapa.size())      { mapa.key_at(i)  mapa.value_at(i) }
for (i in 0..conjunto.size())  { conjunto.get(i) }
for (i in 0..fila.size())      { fila.get(i) }
```

A ordem é a de inserção. Em `StringMap`, `StringSet` e `Set`, `remove` é O(1)
porque move o último elemento para o lugar do removido (a ordem dos demais
muda). Em `OrderedMap`, `remove` preserva a ordem e custa O(n).

## Métodos

| Tipo | Métodos |
|---|---|
| `StringMap<V>` | `size`, `has(k)`, `get(k)` (ausente encerra com erro), `get_or(k, padrão)`, `set(k, v)`, `remove(k)`, `position(k)`, `key_at(i)`, `value_at(i)`, `set_value_at(i, v)`, `clear` |
| `StringSet` | `size`, `has`, `add` (false se já existia), `remove`, `get(i)`, `clear` |
| `Set<T>` | `size`, `has`, `add`, `remove`, `get(i)`, `clear` |
| `OrderedMap<K, V>` | `size`, `has`, `get`, `get_or`, `set`, `remove`, `position`, `key_at`, `value_at`, `clear` |
| `Deque<T>` | `size`, `is_empty`, `push_back`, `push_front`, `pop_front`, `pop_back`, `front`, `back`, `get(i)`, `set(i, v)`, `clear` |
| `Heap<T>` | `new Heap<T>(antes)`, `size`, `is_empty`, `push`, `pop`, `peek`, `clear`; `antes(a, b)` é true quando `a` sai antes de `b` |

Os elementos são valores copiáveis (números, `bool`, `byte`, `value struct`).
Para guardar recursos com dono use `owned::OwnedArray<T>`.
