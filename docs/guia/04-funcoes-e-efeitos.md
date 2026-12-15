# 4. Funções e efeitos

## Declarar uma função

```assis
fn dobro(x: int): int {
    return x * 2;
}

fn saudar() {
    print("Olá!");
}

fn main() {
    saudar();
    print(dobro(21));
}
```

A forma geral é `fn nome(parametro: Tipo, ...): TipoDeRetorno { ... }`.
Parâmetros sempre têm tipo. Funções que não devolvem nada omitem o retorno
(ou escrevem `: void`) e podem usar `return;` para sair antes.

## safe, pure e unsafe: o que a função pode fazer

Toda função tem um **nível de efeito**, e o compilador o descobre sozinho
olhando o corpo:

| Nível | A função... | Exemplo |
|---|---|---|
| `pure` | Só calcula com os parâmetros: não imprime, não lê arquivos, não aloca, não usa ponteiros. | `dobro` acima |
| `safe` | Tem efeitos verificados: imprime, usa arquivos, aloca memória com dono. | `saudar` acima |
| `unsafe` | Usa operações que o compilador não consegue verificar (memória manual, ponteiros crus, C). | Integração com bibliotecas C |

Uma função `pure` também pode **ler** texto e bytes recebidos como
`slice<byte>` (o parâmetro é sempre um empréstimo de leitura): `len(s)` e
`s[i]` são permitidos; alterar a fatia (`borrow mut`) não é.

Por que isso importa? Uma função `pure` sempre devolve o mesmo resultado para
os mesmos argumentos, então é fácil de testar e o compilador pode otimizá-la.
Uma função `safe` não corrompe memória. Passe o mouse sobre o nome de uma
função no VS Code para ver a assinatura.

### Escrever o nível como promessa

Você pode escrever `pure` ou `safe` antes de `fn`. Aí o nível vira uma
**promessa** que o compilador cobra: se alguém acrescentar um `print` numa
função `pure`, a compilação falha naquele ponto, em vez de a função virar
`safe` silenciosamente. Use em bibliotecas e em regras de negócio que precisam
continuar puras.

```assis
pure fn area(largura: int, altura: int): int {
    return largura * altura;
}
```

Quebrar a promessa é erro:

<!-- check: fail -->
```assis
pure fn errado(x: int): int {
    print(x);
    return x;
}
```

O compilador responde `efeito não permitido em pure: print`.

### unsafe: a fronteira explícita

Código que o compilador não consegue verificar é marcado com `unsafe fn`. Para
chamá-lo, o código seguro usa um bloco `unsafe { }`, que mostra, de forma
visível, o ponto em que as garantias dependem de você:

```assis
unsafe fn legado(x: int): int { return x + 1; }

fn main() {
    unsafe {
        print(legado(41));
    }
}
```

`unsafe` não desliga a checagem de tipos, privacidade nem `pure`; ele só
permite operações manuais. Mantenha esses blocos pequenos.

Se uma função sem marcador fizer algo inseguro sem perceber, quem a chama
recebe um erro que aponta a causa: `cru não é safe; causa em arquivo:linha: ...`.
Corrija a causa, declare `unsafe fn` ou chame dentro de `unsafe { }`.

## Parâmetros que são recursos

Quando um parâmetro aponta para dados na memória (structs, classes, coleções,
fatias), a função **pega emprestado** por padrão: quem chama continua dono.

```assis
fn soma(numeros: Array<int>): int {
    let total = 0;
    for (let i = 0; i < len(numeros); i++) { total += numeros[i]; }
    return total;
}

fn saudar(nome: slice<byte>) {
    print("Olá,", nome);
}

fn main() {
    let lista = [1, 2, 3];
    print(soma(lista));
    saudar("Hugo");
}
```

Se o corpo altera o parâmetro, o empréstimo vira exclusivo; se o devolve, a
função recebe a posse. O [capítulo 5](05-memoria.md) explica essas regras e
quando escrever `own`/`borrow` à mão.

> Texto como parâmetro usa `nome: slice<byte>` (um literal `"Hugo"` é aceito
> ali). `nome: text` ainda é recusado; veja [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md).

## Funções como valores

Funções podem ser guardadas em variáveis e passadas como argumento. No tipo de
um parâmetro, o efeito é escrito: `pure fn(int): int` é "uma função pura que
recebe `int` e devolve `int`".

```assis
fn dobro(x: int): int { return x * 2; }
fn aplicar(f: pure fn(int): int, x: int): int { return f(x); }

fn main() {
    val f = dobro;
    print(aplicar(f, 5));
}
```

Uma função curta também pode ser escrita no lugar: `aplicar(x => x + 1, 5)`.
Funções globais não guardam estado. Para uma função que leva dados junto,
use uma [closure](08-closures.md).

## Generics

Uma função genérica funciona para vários tipos. O parâmetro de tipo fica entre
`< >` depois do nome. Na chamada, o compilador deduz `T` pelos argumentos:

```assis
fn primeiro<T>(a: T, b: T): T { return a; }

fn main() {
    print(primeiro(3, 7));
}
```

O compilador gera uma versão especializada para cada tipo usado, sem custo em
tempo de execução. Quando não há argumento de onde deduzir o tipo, escreva-o
explicitamente: `primeiro::<int>(3, 7)`. Detalhes em [GENERICS.md](../GENERICS.md).

## Recursão

Funções podem chamar a si mesmas. Em funções `pure`, a recursão de cauda é otimizada
para um laço no modo otimizado.

```assis
fn fatorial(n: int): int {
    if (n < 2) { return 1; }
    return n * fatorial(n - 1);
}
```

## Próximo passo

[Memória: donos, empréstimos e move](05-memoria.md).
