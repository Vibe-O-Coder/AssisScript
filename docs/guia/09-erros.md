# 9. Erros e resultados

AssisScript não tem exceções. Uma função que pode falhar devolve um valor que
diz se deu certo, e quem chama trata os dois casos.

## Option<T>: pode não ter valor

```assis
import "std/errors.assis";

fn buscar(id: int): Option<int> {
    if (id == 7) { return new Option<int>.Some(700); }
    return new Option<int>.None();
}

fn main() {
    match (buscar(7)) {
        Some(valor) { print("achou", valor); }
        None { print("não achou"); }
    }
    print(option_or(buscar(3), -1));
}
```

`option_or` devolve o valor ou um padrão. `option_map` transforma o valor se
existir.

## Result<T, E>: deu certo ou deu erro

```assis
import "std/errors.assis";

fn dividir(a: int, b: int): Result<int, int> {
    if (b == 0) { return new Result<int, int>.Err(1); }
    return new Result<int, int>.Ok(a / b);
}

fn main() {
    match (dividir(10, 0)) {
        Ok(valor) { print("resultado", valor); }
        Err(codigo) { print("erro", codigo); }
    }
}
```

`Ok` leva o resultado e `Err` leva o motivo. Para resultados que são recursos
(com dono), use `OwnedOption`/`OwnedResult`. Veja [ERROS.md](../ERROS.md) e
[BIBLIOTECA-erros.md](../BIBLIOTECA-erros.md).

## O operador ?

Quando uma função chama várias outras que podem falhar, escrever um `match`
para cada uma fica longo. O `?` faz isso por você: se o resultado for `Ok`, ele
entrega o valor; se for `Err`, a função **devolve o mesmo erro na hora**.

```assis
import "std/errors.assis";

fn dividir(a: int, b: int): Result<int, int> {
    if (b == 0) { return new Result<int, int>.Err(1); }
    return new Result<int, int>.Ok(a / b);
}

fn media(total: int, partes: int, ajuste: int): Result<int, int> {
    val base = dividir(total, partes)?;
    val fina = dividir(base, ajuste)? + 1;
    return new Result<int, int>.Ok(fina);
}

fn main() {
    match (media(100, 5, 2)) {
        Ok(valor) { print("média", valor); }
        Err(codigo) { print("erro", codigo); }
    }
    match (media(100, 0, 2)) {
        Ok(valor) { print("média", valor); }
        Err(codigo) { print("erro", codigo); }
    }
}
```

Com `Option`, o `?` entrega o valor de `Some` ou devolve `None`:

```assis
import "std/errors.assis";

fn buscar(id: int): Option<int> {
    if (id == 7) { return new Option<int>.Some(700); }
    return new Option<int>.None();
}

fn dobro(id: int): Option<int> {
    return new Option<int>.Some(buscar(id)? * 2);
}

fn main() {
    print(option_or(dobro(7), -1), option_or(dobro(3), -1));
}
```

- A função que usa `?` precisa devolver o mesmo tipo de família: `Result`
  (com o mesmo tipo de erro) para `Err`, `Option` para `None`.
- Também funciona com `OwnedResult` e `OwnedOption`.
- O `?` é calculado antes do resto da instrução. Por isso ele não é aceito em
  lugares que rodam várias vezes ou talvez não rodem: condição de `while` e
  `for`, `else if`, depois de `&&`/`||`, dentro de `if` como valor e em closures
  curtas. Nesses casos, guarde o valor numa variável antes.
- Um `defer` do bloco roda antes de o erro sair da função.

## Falta de memória recuperável

`new` e `alloc` encerram o programa se o sistema recusar memória. Quando você
quer tratar essa falha, use as versões `try_`, que devolvem `null`:

```assis
fn main(): int {
    let buffer = try_alloc<int>(4);
    if (buffer == null) {
        print("sem memória");
        return 1;
    }
    buffer[0] = 5;
    print(len(buffer), buffer[0]);
    return 0;
}
```

`try_new Tipo(args)` faz o mesmo para objetos. Detalhes em
[ALOCACAO-FALLIVEL.md](../ALOCACAO-FALLIVEL.md) e
[INSERCAO-FALLIVEL.md](../INSERCAO-FALLIVEL.md).

## assert

`assert(condicao)` encerra o programa se a condição for falsa. Use para
verificar o que "nunca deveria acontecer" e nos testes:

```assis
assert(1 + 1 == 2);
```

## Próximo passo

[Módulos e pacotes](10-modulos-e-pacotes.md).
