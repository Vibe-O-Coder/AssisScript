# 6. Structs, enums e classes

## struct: um registro com campos

```assis
struct Pessoa {
    let idade: int;
    let altura: f64;
}

fn main() {
    let p = new Pessoa(30, 1.75);
    p.idade += 1;
    print(p.idade);
}
```

`new Pessoa(30, 1.75)` preenche os campos na ordem em que foram declarados.
Um `struct` vive na memória dinâmica (heap): `p` é o dono e o libera no fim do bloco.

## value struct: um registro copiado como número

```assis
value struct Cor { let r: int; let g: int; let b: int; }

fn escurecer(c: Cor): Cor {
    return new Cor(c.r / 2, c.g / 2, c.b / 2);
}

fn main() {
    val vermelho = new Cor(255, 0, 0);
    val escuro = escurecer(vermelho);
    print(vermelho.r, escuro.r);
}
```

`value struct` não aloca memória: é copiado inteiro a cada atribuição, como um
`int`. Por isso não tem dono e pode ser usado em funções `pure`. Use para
dados pequenos (pontos, cores, medidas). Seus campos não mudam depois de criados.

| | `struct` | `value struct` |
|---|---|---|
| Onde vive | Heap | Inline (pilha/registradores) |
| Atribuição | Transfere ou empresta | Copia |
| Tem dono | Sim | Não (é copiado) |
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

fn area(f: Forma): int {
    match (f) {
        Circulo(raio) { return 3 * raio * raio; }
        Retangulo(largura, altura) { return largura * altura; }
        Vazio { return 0; }
    }
}

fn main() {
    print(area(new Forma.Retangulo(3, 4)));
    print(area(new Forma.Vazio()));
}
```

- Crie com `new Forma.Variante(dados)`; variantes sem dados usam `()`.
- `match` precisa tratar **todas** as variantes. Se você acrescentar uma
  variante nova, o compilador aponta cada `match` que esqueceu dela.
- Os nomes entre parênteses (`raio`, `largura`) recebem os dados da variante.
- `_ { ... }`, como último braço, vale para todas as variantes que não
  apareceram antes. Use quando várias variantes têm o mesmo tratamento:

```assis
enum Forma {
    Circulo(int);
    Retangulo(int, int);
    Vazio;
}

fn tem_cantos(f: Forma): bool {
    match (f) {
        Retangulo(largura, altura) { return true; }
        _ { return false; }
    }
}

fn main() {
    print(tem_cantos(new Forma.Retangulo(3, 4)), tem_cantos(new Forma.Vazio()));
}
```

Um enum cujo payload é `own` (um recurso) vira Move: `match (x)` empresta os
dados e `match (move(x))` os consome. Veja
[CAPTURAS-E-VARIANTES-MOVE.md](../CAPTURAS-E-VARIANTES-MOVE.md).

## class: dados com comportamento

```assis
class Conta {
    private let saldo: int;

    fn init(mut self, inicial: int) {
        self.saldo = inicial;
    }

    fn depositar(mut self, valor: int) {
        self.saldo += valor;
    }

    fn consultar(self): int {
        return self.saldo;
    }
}

fn main() {
    let conta = new Conta(100);
    conta.depositar(50);
    print(conta.consultar());
}
```

- `init` é o construtor, chamado por `new Conta(100)`.
- `self` é o próprio objeto e vem como primeiro parâmetro de todo método. Se o
  método altera um campo, o compilador deduz que ele precisa de acesso exclusivo;
  escreva `mut self` quando quiser deixar isso visível (como no `init`).
- `private` esconde o campo de fora da classe.

### Herança

```assis
class Animal {
    let patas: int;
    fn init(mut self, patas: int) { self.patas = patas; }
    fn som(self): int { return 0; }
}

class Gato extends Animal {
    fn init(mut self) { super.init(4); }
    fn som(self): int { return 1; }
}

fn main() {
    own bicho: Animal = new Gato();
    print(bicho.patas, bicho.som());
    if (bicho is Gato) {
        let gato = bicho as Gato;
        print(gato.som());
    }
}
```

- `extends` herda campos e métodos. Métodos são virtuais: `bicho.som()` chama
  a versão de `Gato`.
- `super.init(...)` chama o construtor da base; deve ser a primeira instrução.
- `is` testa o tipo real do objeto; `as` converte a referência (ou dá `null`).
- `final class` impede herança. Uma `final class` pode ter
  `fn drop(mut self)`, chamado automaticamente ao liberar.

Classes genéricas (`class Caixa<T>`) seguem as regras do
[capítulo 4](04-funcoes-e-efeitos.md#generics).

## Próximo passo

[Coleções e texto](07-colecoes-e-texto.md).
