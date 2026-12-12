# 10. Módulos e pacotes

## import

`import "caminho.assis";` traz as declarações de outro arquivo. Caminhos que
começam com `std/` vêm da biblioteca padrão:

```assis
import "std/algorithms.assis";

safe fn main(): int {
    own valores: Array<int> = [3, 1, 2];
    sort(valores);
    print(valores[0], valores[1], valores[2]);
    return 0;
}
```

> Alguns módulos antigos (`std/math`, `std/memory`, `std/csv`, `std/encoding`,
> `std/random` e parte de `std/strings`) ainda declaram funções sem `safe`/`pure`.
> Chamá-las a partir de `safe` exige `unsafe { }`. O hover do VS Code mostra a
> assinatura completa, então dá para conferir antes de usar.

A lista de módulos padrão está em [BIBLIOTECAS.md](../BIBLIOTECAS.md) e cada
um tem seu manual `BIBLIOTECA-nome.md`. No VS Code, use **AssisScript:
Documentação das bibliotecas nativas** para escolher e abrir um manual.

## namespace e public

Um arquivo de biblioteca começa com `namespace nome;`. Tudo nele é privado ao
arquivo, exceto o que for marcado com `public`.

`medidas.assis`:

<!-- check: file=medidas.assis -->
```assis
namespace medidas;

pure fn interno(n: int): int { return n * 2; }
public pure fn dobro(n: int): int { return interno(n); }
public const VERSAO: int = 1;
```

`main.assis`:

```assis
import "medidas.assis";

safe fn main(): int {
    print(medidas::dobro(21), medidas::VERSAO);
    return 0;
}
```

Fora do arquivo, os nomes são qualificados com `medidas::`. `interno` não é
visível de fora. A função `main` fica sempre num arquivo sem namespace.

## Pacotes .pillow

`assis new projeto` cria um `assis.assis` que importa `src.pillow`. Um
`.pillow` reúne os arquivos de uma pasta como um pacote, e o VS Code navega
por ele (F12 numa função leva à definição).

## Dependências locais (assis.pkg)

Um projeto pode declarar dependências vendorizadas em `assis.pkg` e fixar suas
versões com `assis lock`. Não há download nem registro central. O formato e as
regras estão em [PACOTES-E-NAMESPACES.md](../PACOTES-E-NAMESPACES.md).

## Próximo passo

[Ferramentas](11-ferramentas.md).
