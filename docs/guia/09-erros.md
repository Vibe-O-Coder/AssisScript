# 9. Erros e resultados

AssisScript não tem exceções. Uma função que pode falhar devolve um valor que
diz se deu certo, e quem chama trata os dois casos.

## Option<T>: pode não ter valor

```assis
import "std/errors.assis";

pure fn buscar(id: int): Option<int> {
    if (id == 7) { return new Option<int>.Some(700); }
    return new Option<int>.None();
}

safe fn main(): int {
    match (buscar(7)) {
        Some(valor) { print("achou", valor); }
        None { print("não achou"); }
    }
    print(option_or::<int>(buscar(3), -1));
    return 0;
}
```

`option_or` devolve o valor ou um padrão. `option_map` transforma o valor se
existir.

## Result<T, E>: deu certo ou deu erro

```assis
import "std/errors.assis";

pure fn dividir(a: int, b: int): Result<int, int> {
    if (b == 0) { return new Result<int, int>.Err(1); }
    return new Result<int, int>.Ok(a / b);
}

safe fn main(): int {
    match (dividir(10, 0)) {
        Ok(valor) { print("resultado", valor); }
        Err(codigo) { print("erro", codigo); }
    }
    return 0;
}
```

`Ok` leva o resultado e `Err` leva o motivo. Para resultados que são recursos
(com dono), use `OwnedOption`/`OwnedResult`. Veja [ERROS.md](../ERROS.md) e
[BIBLIOTECA-erros.md](../BIBLIOTECA-erros.md).

## Falta de memória recuperável

`new` e `alloc` encerram o programa se o sistema recusar memória. Quando você
quer tratar essa falha, use as versões `try_`, que devolvem `null`:

```assis
safe fn main(): int {
    own buffer: *int = try_alloc<int>(4);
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
