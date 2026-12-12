# std/matematica.assis

Biblioteca obrigatória. Importe `import "std/math.assis";`.

`min(a, b)` e `max(a, b)` retornam o menor/maior int64. `clamp(value, min, max)` restringe ao intervalo informado; forneça minimo <= maximo. `abs(value)` usa aritmética modular: absoluto(INT64_MIN) continua INT64_MIN. Todas são O(1), sem alocação. Os aliases históricos foram removidos.

Para detectar overflow ou divisão inválida, use [erros](BIBLIOTECA-erros.md).

```assis
import "std/math.assis";
fn main(): int { print(clamp(150, 0, 100)); return 0; }
```

## Inteiros

`sign(n)`, `gcd(a, b)`, `lcm(a, b)` e `pow_int(base, expoente)` (quadrados
sucessivos; overflow modular). Todas `pure`.

## Ponto flutuante

Constantes `PI`, `TAU`, `E`, `LN2`. Funções `pure` em `f64`, escritas em
AssisScript sem libc:

| Grupo | Funções |
|---|---|
| Classificação | `nan()`, `infinity()`, `is_nan`, `is_infinite`, `is_finite` |
| Básicas | `fabs`, `fmin`, `fmax`, `fclamp`, `hypot` |
| Arredondamento | `trunc`, `floor`, `ceil`, `round` (meio longe do zero) |
| Potência e raiz | `sqrt`, `pow`, `exp`, `ln`, `log2`, `log10`, `ldexp` |
| Trigonometria | `sin`, `cos`, `tan`, `atan`, `atan2` |

`sqrt` e os arredondamentos são exatos (correctly rounded). `exp`, `ln`, `sin`,
`cos` e `atan` ficam abaixo de 1e-15 de erro relativo nos testes; `sin`/`cos`
perdem precisão para |x| acima de ~1e9. `pow` com expoente inteiro usa
multiplicações; base negativa com expoente fracionário dá NaN.

```assis
import "std/math.assis";
fn main() {
    val r = sqrt(2.0);
    print(round(r * 1000.0) / 1000.0 == 1.414, fabs(sin(PI / 6.0) - 0.5) < 1e-15);
}
```

Uso: limites de paginação, quantidades, comparações e cálculos inteiros. [Catálogo](BIBLIOTECAS.md).
