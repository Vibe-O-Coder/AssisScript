# 12. Traits: comportamentos em comum

Um **trait** é uma lista de métodos que vários tipos prometem ter. Ele
responde à pergunta "o que este objeto sabe fazer?", sem dizer qual classe ele
é. Serve para escrever uma função que funciona com qualquer forma, qualquer
widget ou qualquer fonte de dados.

## Declarar e implementar

```assis
trait Forma {
    fn area(self): int;
    fn nome(self): String;

    // Método padrão: quem não escrever o seu recebe este.
    fn descrever(self): String {
        return "${self.nome()} com área ${self.area()}";
    }
}

class Quadrado implements Forma {
    let lado: int;
    fn init(mut self, lado: int) { self.lado = lado; }
    fn area(self): int { return self.lado * self.lado; }
    fn nome(self): String { return "quadrado"; }
}

class Circulo implements Forma {
    let raio: int;
    fn init(mut self, raio: int) { self.raio = raio; }
    fn area(self): int { return 3 * self.raio * self.raio; }
    fn nome(self): String { return "círculo"; }
    fn descrever(self): String { return "círculo de raio ${self.raio}"; }
}

fn main() {
    val q = new Quadrado(2);
    print(q.descrever());
}
```

- Um método do trait **sem corpo** (`;` no fim) é obrigatório: cada classe
  em `implements` precisa escrever um com os mesmos parâmetros e retorno.
- Um método **com corpo** é o padrão: vale para a classe que não escrever o
  seu. Dentro dele, `self` é a própria classe.
- `class X implements A, B` implementa vários traits. `extends` vem antes:
  `class Gato extends Animal implements Fofo`.
- Se o método altera o objeto, o trait declara `mut self`:
  `fn crescer(mut self, quanto: int);`.

## Usar um trait como tipo

Um parâmetro, variável, campo ou lista do tipo `Forma` aceita objetos de
qualquer classe que implementa `Forma`. A chamada `f.area()` executa o método
da classe verdadeira do objeto.

```assis
trait Forma {
    fn area(self): int;
}

class Quadrado implements Forma {
    let lado: int;
    fn init(mut self, lado: int) { self.lado = lado; }
    fn area(self): int { return self.lado * self.lado; }
}

class Retangulo implements Forma {
    let w: int;
    let h: int;
    fn init(mut self, w: int, h: int) { self.w = w; self.h = h; }
    fn area(self): int { return self.w * self.h; }
}

fn total(formas: Array<Forma>): int {
    let soma = 0;
    for (f in formas) { soma += f.area(); }
    return soma;
}

fn main() {
    let formas: Array<Forma> = [];
    formas.push(new Quadrado(2));
    formas.push(new Retangulo(2, 3));
    print("total:", total(formas));

    val f: Forma = new Quadrado(5);
    if (f is Quadrado) {
        val q = f as Quadrado;
        print("lado", q.lado);
    }
}
```

- `Array<Forma>` é dona dos objetos: `push` recebe a posse e a lista libera
  tudo no fim.
- `f is Quadrado` e `f as Quadrado` recuperam a classe verdadeira.
- Só `class` entra num valor do tipo trait. `struct` não tem métodos.

## Restringir generics: `<T: Trait>`

Numa função genérica, `T: Forma` exige que o tipo passado implemente
`Forma`. Assim o corpo pode chamar os métodos de `Forma` em `T`, e o erro
aparece na chamada errada, com uma mensagem clara.

```assis
trait Forma {
    fn area(self): int;
}

class Quadrado implements Forma {
    let lado: int;
    fn init(mut self, lado: int) { self.lado = lado; }
    fn area(self): int { return self.lado * self.lado; }
}

fn maior<T: Forma>(a: T, b: T): int {
    if (a.area() > b.area()) { return a.area(); }
    return b.area();
}

fn main() {
    val a = new Quadrado(3);
    val b = new Quadrado(4);
    print(maior(a, b));
}
```

Com `<T: Forma>` cada tipo usado gera sua própria cópia da função, então a
chamada é direta, sem custo extra. Com `f: Forma` (tipo trait) o compilador
descobre a classe na hora da chamada: é mais flexível (listas com classes
misturadas) e custa um teste por classe que implementa o trait.

## Traits genéricos: `trait Comparavel<T>`

Um trait pode ter parâmetros de tipo. Cada uso com tipos concretos, como
`Comparavel<int>` ou `Comparavel<Ponto>`, vira um trait próprio: uma classe
implementa `Comparavel<int>` e outra `Comparavel<Ponto>`, e uma variável do
tipo `Comparavel<int>` aceita só as primeiras.

```assis
trait Comparavel<T> {
    fn compare(self, other: T): int;
    fn maior_que(self, other: T): bool { return self.compare(other) > 0; }
}

class Ponto implements Comparavel<Ponto> {
    let x: int;
    fn init(mut self, x: int) { self.x = x; }
    fn compare(self, other: Ponto): int { return self.x - other.x; }
}

class Nota implements Comparavel<int> {
    let v: int;
    fn init(mut self, v: int) { self.v = v; }
    fn compare(self, other: int): int { return self.v - other; }
}

// T precisa saber se comparar com outro T.
fn primeiro_maior<T: Comparavel<T>>(a: T, b: T): bool {
    return a.compare(b) > 0;
}

fn acima(c: Comparavel<int>, limite: int): bool {
    return c.maior_que(limite);
}

fn main() {
    val p = new Ponto(3);
    val q = new Ponto(7);
    print(primeiro_maior(q, p));
    val n = new Nota(9);
    print(acima(n, 5));
}
```

- `<T: Comparavel<T>>` é conferido em cada chamada: `primeiro_maior(n, n)`
  com `Nota` falha, porque `Nota` implementa `Comparavel<int>`, não
  `Comparavel<Nota>`.
- `trait Par<A, B>` aceita vários parâmetros: `Par<int, String>`.
- Um trait genérico pode usar outro (ou ele mesmo) nos métodos:
  `fn antes(self, outro: Comparavel<T>, x: T): bool`.
- Um trait genérico sempre recebe argumentos: `implements Comparavel` sem
  `<...>` é erro.
- Num módulo, escreva `public trait Comparavel<T>`; quem importa usa
  `ordem::Comparavel<Ponto>`, mesmo com `Ponto` privado no próprio módulo.

## Classes genéricas também implementam

Uma `class Caixa<T>` pode declarar `implements`. Cada `Caixa<int>`,
`Caixa<String>`... implementa o trait, e todas entram numa mesma lista
`Array<Forma>` ou num parâmetro `f: Forma`:

```assis
trait Forma {
    fn area(self): int;
    fn nome(self): String { return "forma"; }
}

class Moldura<T> implements Forma {
    let conteudo: T;
    let lado: int;
    fn init(mut self, conteudo: T, lado: int) { self.conteudo = conteudo; self.lado = lado; }
    fn area(self): int { return self.lado * self.lado; }
}

fn main() {
    val formas: Array<Forma> = [];
    formas.push(new Moldura<int>(7, 2));
    formas.push(new Moldura<bool>(true, 3));
    let total = 0;
    for (f in formas) { total += f.area(); }
    print(total, formas[0].nome());
}
```

- Métodos padrão do trait valem para todas as instâncias.
- Com trait genérico, use argumentos concretos: `class Caixa<T> implements
  Comparavel<int>` funciona; `implements Comparavel<T>` (com o próprio `T` da
  classe) ainda não.

## Erros comuns

<!-- check: fail -->
```assis
trait Nomeado {
    fn nome(self): String;
}

class Gato implements Nomeado {
    fn init(self) {}
}
```

`Gato não implementa Nomeado.nome`: escreva o método com a mesma assinatura.
Outras mensagens: `nome deve retornar String como em Nomeado` (retorno
diferente), `parâmetro x de f deve ser int` (parâmetro diferente),
`maior exige T: Forma, mas B não implementa Forma` (generic restrito) e
`inc altera self, mas Contador declara self sem mut` (o trait precisa de
`mut self`).

## Limites atuais

- Uma classe genérica não implementa um trait genérico com o próprio
  parâmetro (`class Caixa<T> implements Comparavel<T>`); use um tipo concreto.
- Tipos que já existem (`int`, `String`) não recebem traits novos.

## Próximo passo

[A biblioteca padrão no dia a dia](13-biblioteca-padrao.md).
