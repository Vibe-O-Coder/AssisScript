# random

`import "std/random.assis";` disponibiliza `random::Random`, com propriedade
automática. A semente determina a sequência; zero recebe uma semente fixa.

```assis
import "std/random.assis";
safe fn main(): int {
    own rng: random::Random = new random::Random(u64(42));
    print(rng.range(1, 7));
    return 0;
}
```

`next_u64()` usa xorshift64*. `range(low, high)` inclui low e exclui high,
exige high > low e usa rejeição para evitar viés de módulo. Aceita extremos
inteiros com sinal. O gerador serve a jogos e simulações; não é criptográfico.

## Extras (dezembro de 2026)

| Chamada | Resultado |
|---|---|
| `rng.next_f64()` | `f64` uniforme em [0, 1), com 53 bits aleatórios |
| `rng.range_f64(a, b)` | `f64` uniforme em [a, b) |
| `rng.next_bool()` | `true` ou `false` com a mesma chance |
| `rng.chance(p)` | `true` com probabilidade `p` |
| `random::shuffle::<T>(rng, lista)` | embaralha `Array<T>` no lugar (Fisher-Yates, todas as permutações igualmente prováveis) |
| `random::pick_index::<T>(rng, lista)` | índice aleatório válido de uma lista não vazia |
| `random::clock_seed()` | semente diferente a cada execução, tirada dos relógios civil e monotônico |

```assis
import "std/random.assis";

fn main() {
    own rng = new random::Random(random::clock_seed());
    own cartas: Array<int> = [1, 2, 3, 4, 5];
    random::shuffle::<int>(rng, cartas);
    print(cartas[0], rng.next_f64() < 1.0);
}
```

`clock_seed()` é previsível para quem sabe a hora em que o programa rodou:
serve para jogos e simulações, nunca para senhas, tokens ou chaves. Ainda não
há fonte de aleatoriedade do sistema operacional (`getrandom`/`BCryptGenRandom`);
ela exige um intrínseco novo no runtime.
