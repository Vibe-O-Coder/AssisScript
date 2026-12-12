# std/list.assis

Operações sobre `Array<T>` em código **safe**. Importe
`import "std/list.assis";`. Nada aloca memória.

```assis
import "std/list.assis";

fn main() {
    let notas = [7, 10, 4, 9];
    list::sort(notas);                          // 4 7 9 10
    print(list::binary_search(notas, 9));       // 2
    list::sort_by(notas, (a, b) => a > b);      // 10 9 7 4
    print(list::sum(notas), list::index_of(notas, 4));
}
```

| Função | Resultado |
|---|---|
| `sort(xs)` | Ordem crescente, no lugar. Introsort (quicksort + heapsort + inserção): O(n log n) no pior caso, sem memória extra, não estável. 1 milhão de `int` em ~70 ms. |
| `sort_by(xs, less)` | Ordem dada por `less(a, b)` ("a vem antes de b"); `less` deve ser estrita (`less(a, a)` falso). |
| `index_of(xs, v)` / `last_index_of(xs, v)` | Índice ou -1. |
| `count(xs, v)` | Ocorrências. |
| `binary_search(xs, v)` | Índice em lista crescente, ou -1. O(log n). |
| `min_index(xs)` / `max_index(xs)` | Índice do menor/maior (o primeiro em empate), -1 se vazia. |
| `is_sorted(xs)` | `true` se crescente. |
| `sum(xs)` / `sum_f64(xs)` | Soma de `Array<int>` / `Array<f64>` (Kahan). |
| `reverse(xs)` | Inverte no lugar (igual ao método `xs.reverse()`). |
| `dedup(xs)` | Remove repetições seguidas; em lista ordenada, todas. Devolve o novo tamanho. |

`sort`, `min_index`, `max_index`, `is_sorted` e `binary_search` usam `<` e só
compilam para tipos comparáveis (números, `byte`, `bool`). Para outros tipos,
use `sort_by` com uma closure.
