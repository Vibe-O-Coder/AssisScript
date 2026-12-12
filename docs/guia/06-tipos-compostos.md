# 6. Structs, enums e classes

## struct: um registro com campos

```assis
struct Pessoa {
    let idade: int;
    let altura: f64;
}

safe fn main(): int {
    own p: Pessoa = new Pessoa(30, 1.75);
    p.idade += 1;
    print(p.idade);
    return 0;
}
```

`new Pessoa(30, 1.75)` preenche os campos na ordem em que foram declarados.
Um `struct` vive na memória dinâmica (heap), por isso usa `own`.

## value struct: um registro copiado como número

```assis
value struct Cor { let r: int; let g: int; let b: int; }

pure fn escurecer(c: Cor): Cor {
    return new Cor(c.r / 2, c.g / 2, c.b / 2);
}

safe fn main(): int {
    val vermelho: Cor = new Cor(255, 0, 0);
    val escuro: Cor = escurecer(vermelho);
    print(vermelho.r, escuro.r);
    return 0;
}
```

`value struct` não aloca memória: é copiado inteiro a cada atribuição, como um
`int`. Por isso não precisa de `own` e pode ser usado em `pure fn`. Use para
dados pequenos (pontos, cores, medidas). Seus campos não mudam depois de criados.

| | `struct` | `value struct` |
|---|---|---|
| Onde vive | Heap | Inline (pilha/registradores) |
| Atribuição | Transfere ou empresta | Copia |
| Precisa de `own` | Sim | Não |
| Campos mudam | Sim | Não |

## enum e match

Um `enum` é um valor que é **uma** entre várias opções. Cada opção (variante)
pode carregar dados.

```assis
enum Forma {
    Circulo(int);
    Retangulo(int, int);
    Vazio;
}

pure fn area(f: Forma): int {
    match (f) {
        Circulo(raio) { return 3 * raio * raio; }
        Retangulo(largura, altura) { return largura * altura; }
        Vazio { return 0; }
    }
}

safe fn main(): int {
    print(area(new Forma.Retangulo(3, 4)));
    print(area(new Forma.Vazio()));
    return 0;
}
```

- Crie com `new Forma.Variante(dados)`; variantes sem dados usam `()`.
- `match` precisa tratar **todas** as variantes. Se você acrescentar uma
  variante nova, o compilador aponta cada `match` que esqueceu dela.
- Os nomes entre parênteses (`raio`, `largura`) recebem os dados da variante.

Um enum cujo payload é `own` (um recurso) vira Move: `match (x)` empresta os
dados e `match (move(x))` os consome. Veja
[CAPTURAS-E-VARIANTES-MOVE.md](../CAPTURAS-E-VARIANTES-MOVE.md).

## class: dados com comportamento

```assis
class Conta {
    private let saldo: int;

    fn init(borrow mut self, inicial: int): void {
        self.saldo = inicial;
    }

    fn depositar(borrow mut self, valor: int): void {
        self.saldo += valor;
    }

    fn consultar(borrow self): int {
        return self.saldo;
    }
}

safe fn main(): int {
    own conta: Conta = new Conta(100);
    conta.depositar(50);
    print(conta.consultar());
    return 0;
}
```

- `init` é o construtor, chamado por `new Conta(100)`.
- `self` é o próprio objeto. Todo método diz como usa o objeto:
  `borrow self` só lê; `borrow mut self` altera.
- `private` esconde o campo de fora da classe.

> O `borrow self`/`borrow mut self` obrigatório em cada método está entre as
> partes em revisão (veja [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md)).

### Herança

```assis
class Animal {
    let patas: int;
    fn init(borrow mut self, patas: int): void { self.patas = patas; }
    fn som(borrow self): int { return 0; }
}

class Gato extends Animal {
    fn init(borrow mut self): void { super.init(4); }
    fn som(borrow self): int { return 1; }
}

safe fn main(): int {
    own bicho: Animal = new Gato();
    print(bicho.patas, bicho.som());
    if (bicho is Gato) {
        borrow gato: Gato = bicho as Gato;
        print(gato.som());
    }
    return 0;
}
```

- `extends` herda campos e métodos. Métodos são virtuais: `bicho.som()` chama
  a versão de `Gato`.
- `super.init(...)` chama o construtor da base; deve ser a primeira instrução.
- `is` testa o tipo real do objeto; `as` converte a referência (ou dá `null`).
- `final class` impede herança. Uma `final class` pode ter
  `fn drop(borrow mut self): void`, chamado automaticamente ao liberar.

Classes genéricas (`class Caixa<T>`) seguem as regras do
[capítulo 4](04-funcoes-e-efeitos.md#generics).

## Próximo passo

[Coleções e texto](07-colecoes-e-texto.md).
