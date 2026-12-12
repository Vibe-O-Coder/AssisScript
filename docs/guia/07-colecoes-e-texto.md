# 7. Coleções e texto

## Array<T>: lista que cresce

```assis
fn main() {
    let numeros = [10, 20, 30];
    numeros.push(40);
    numeros[0] += 1;
    print("tamanho:", len(numeros), "último:", numeros.pop());
    for (let i = 0; i < len(numeros); i++) {
        print(numeros[i]);
    }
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

Passe listas para funções normalmente: o parâmetro é um empréstimo. Se a
função altera a lista com métodos (`push`, `clear`...), o compilador deduz o
empréstimo exclusivo; escreva `mut lista: Array<int>` quando quiser deixar
isso visível.

## HashMap<K, V>: dicionário

```assis
fn main() {
    let idade_por_id = new HashMap<int, int>();
    idade_por_id.set(1, 30);
    idade_por_id.set(2, 25);
    print(idade_por_id.get(1));
    print(idade_por_id.get_or(9, 0));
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
| `slice<byte>` | Uma visão emprestada de bytes | Receber texto em funções. |
| `unicode::String` | Texto que cresce e é dono da memória | Montar texto em tempo de execução. |

### Mostrar na tela

- `print(a, b, c)` separa por espaço e pula linha.
- `write(a, b, c)` escreve tudo junto, sem espaço nem quebra.

```assis
fn main() {
    print("HP", 54, "/", 54);
    write("sem ", "separador", "\n");
}
```

### Montar texto com unicode::String

```assis
import "std/unicode.assis";

fn main() {
    let frase = new unicode::String();
    assert(frase.append("Preço: R$ "));
    assert(frase.append_decimal(19.9, 2));
    print(frase);
}
```

`append` e `append_decimal` devolvem `bool` (`false` significa que faltou
memória ou o valor era inválido); `append_int` não devolve nada. `append_decimal(valor, casas)` é a forma de mostrar `f64`
com casas decimais. Interpolação (`"Olá {nome}"`) ainda não existe.

### Receber texto numa função

```assis
fn contar_a(texto: slice<byte>): int {
    let total = 0;
    for (let i = 0; i < len(texto); i++) {
        if (texto[i] == 'a') { total++; }
    }
    return total;
}

fn main() {
    print(contar_a("banana"));
}
```

`len` e o índice contam **bytes**, não letras. Para caracteres acentuados ou
emojis, use as funções de `std/unicode.assis` e `std/graphemes.assis`.

### Buscar, comparar e dividir texto

`std/str.assis` faz isso em código safe, sem alocar:

```assis
import "std/str.assis";

fn main() {
    val linha = "ana, 30 ,recife";
    let c = 0;
    while (c >= 0) {
        val p = str::split_next(linha, ",", c);
        print(str::trim(str::piece(linha, p)));
        c = p.next;
    }
    print(str::starts_with(linha, "ana"), str::find(linha, "30"));
}
```

Um `val` com texto literal pode ser passado onde se espera `slice<byte>`,
como o próprio literal. Lista completa: [BIBLIOTECA-str.md](../BIBLIOTECA-str.md).

Mais detalhes: [RECURSOS-E-FATIAS.md](../RECURSOS-E-FATIAS.md),
[BIBLIOTECA-unicode.md](../BIBLIOTECA-unicode.md),
[BIBLIOTECA-texto.md](../BIBLIOTECA-texto.md).

## Próximo passo

[Closures](08-closures.md).
