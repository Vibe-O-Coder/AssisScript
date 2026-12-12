# 7. Coleções e texto

## Array<T>: lista que cresce

```assis
safe fn main(): int {
    own numeros: Array<int> = [10, 20, 30];
    numeros.push(40);
    numeros[0] += 1;
    print("tamanho:", len(numeros), "último:", numeros.pop());
    for (let i: int = 0; i < len(numeros); i++) {
        print(numeros[i]);
    }
    return 0;
}
```

| Operação | Efeito |
|---|---|
| `[a, b, c]` | Cria com valores iniciais. |
| `lista.push(x)` | Acrescenta no fim. |
| `lista.pop()` | Remove e devolve o último. |
| `lista.insert(i, x)` / `lista.remove(i)` | Insere / remove na posição `i`. |
| `lista[i]` | Lê ou altera; índice fora do limite encerra o programa com erro. |
| `len(lista)` | Quantidade de elementos. |
| `lista.try_get(i, saida)` | Leitura que devolve `false` em vez de falhar. |

`Array<T>` guarda valores simples (números, `bool`, `value struct`). Para
guardar recursos com dono, use `owned::OwnedArray<T>` (veja
[COLECOES.md](../COLECOES.md)).

Passe listas para funções com `borrow` (só ler) ou `borrow mut` (alterar).

## HashMap<K, V>: dicionário

```assis
safe fn main(): int {
    own idade_por_id: HashMap<int, int> = new HashMap<int, int>();
    idade_por_id.set(1, 30);
    idade_por_id.set(2, 25);
    print(idade_por_id.get(1));
    print(idade_por_id.get_or(9, 0));
    return 0;
}
```

- `set(chave, valor)` grava; `get(chave)` lê e falha se a chave não existir.
- `get_or(chave, padrao)` devolve `padrao` quando a chave não existe.
- `has(chave)`, `remove(chave)` e `keys()` completam o básico.

## Texto

Existem três formas de texto, cada uma para um uso:

| Forma | O que é | Quando usar |
|---|---|---|
| `"literal"` / `text` | Texto fixo do programa | Mensagens e constantes. |
| `slice<byte>` | Uma visão emprestada de bytes | Receber texto em funções `safe`. |
| `unicode::String` | Texto que cresce e é dono da memória | Montar texto em tempo de execução. |

### Mostrar na tela

- `print(a, b, c)` separa por espaço e pula linha.
- `write(a, b, c)` escreve tudo junto, sem espaço nem quebra.

```assis
safe fn main(): int {
    print("HP", 54, "/", 54);
    write("sem ", "separador", "\n");
    return 0;
}
```

### Montar texto com unicode::String

```assis
import "std/unicode.assis";

safe fn main(): int {
    own frase: unicode::String = new unicode::String();
    assert(frase.append("Preço: R$ "));
    assert(frase.append_decimal(19.9, 2));
    print(frase);
    return 0;
}
```

`append` e `append_decimal` devolvem `bool` (`false` significa que faltou
memória ou o valor era inválido); `append_int` não devolve nada. `append_decimal(valor, casas)` é a forma de mostrar `f64`
com casas decimais. Interpolação (`"Olá {nome}"`) ainda não existe.

### Receber texto numa função

```assis
safe fn contar_a(borrow texto: slice<byte>): int {
    let total: int = 0;
    for (let i: int = 0; i < len(texto); i++) {
        if (texto[i] == 'a') { total++; }
    }
    return total;
}

safe fn main(): int {
    print(contar_a("banana"));
    return 0;
}
```

`len` e o índice contam **bytes**, não letras. Para caracteres acentuados ou
emojis, use as funções de `std/unicode.assis` e `std/graphemes.assis`.

Mais detalhes: [RECURSOS-E-FATIAS.md](../RECURSOS-E-FATIAS.md),
[BIBLIOTECA-unicode.md](../BIBLIOTECA-unicode.md),
[BIBLIOTECA-texto.md](../BIBLIOTECA-texto.md).

## Próximo passo

[Closures](08-closures.md).
