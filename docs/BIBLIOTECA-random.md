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
serve para jogos e simulações, nunca para senhas, tokens ou chaves.

## Aleatoriedade do sistema

Para segredos (senhas, tokens, chaves, identificadores de sessão), use o
gerador seguro do sistema operacional: `getrandom` no Linux,
`BCryptGenRandom` no Windows e `arc4random_buf` no macOS.

| Função | Resultado |
|---|---|
| `system_fill(out, n)` | Preenche `out[0..n)`; `false` se `n < 0` ou se o sistema falhou. |
| `system_u64()` | 64 bits seguros. Interrompe o programa se o sistema não tiver aleatoriedade, em vez de devolver um valor previsível. |
| `system_range(low, high)` | Inteiro uniforme em `[low, high)`, sem viés de módulo. |

```assis
import "std/random.assis";
import "std/codec.assis";
import "std/unicode.assis";

fn main() {
    own dados: *byte = alloc<byte>(16);
    if (!random::system_fill(dados, 16)) { return; }
    own token = codec::hex_encode(slice_of(dados, 0, 16));
    print(token);
    own rng = new random::Random(random::system_u64());   // semente imprevisível
    print(rng.range(1, 7));
}
```

Essas funções chamam a biblioteca C do sistema; programas que importam
`std/random` mas usam só `Random` e `clock_seed` continuam sem libc no Linux.
