# json — UTF-8 com limites

Opcional; depende de `unicode`, `parse` e `fmt`. Importe `import "std/json.assis";`; namespace `json`.

## Ler e escrever (código safe, `slice<byte>`)

```assis
import "std/json.assis";
import "std/unicode.assis";

fn main() {
    own doc = json::parse("{\"nome\": \"Ana\", \"idade\": 31, \"tags\": [\"a\", \"b\"]}");
    if (!doc.ok()) { print("JSON inválido no byte", doc.error_at()); return; }
    val raiz = doc.root();
    let nome = new unicode::String();
    doc.string(doc.get(raiz, "nome"), nome);
    print(nome, doc.int_or(doc.get(raiz, "idade"), 0));
    val tags = doc.get(raiz, "tags");
    let e = doc.first(tags);
    while (e >= 0) { doc.string(doc.value(e), nome); print(nome); e = doc.next(e); }

    own w = new json::Writer();
    w.begin_object(); w.key("ok"); w.boolean(true); w.key("total"); w.number(2.5); w.end_object();
    print(w.output());   // {"ok":true,"total":2.5}
}
```

`parse(entrada)` copia a entrada e monta uma árvore de nós. Um nó é um `int`;
`-1` significa "não existe", e todas as consultas aceitam `-1`, então
`doc.get(doc.get(raiz, "a"), "b")` não precisa de checagem no meio.

| Método de `Document` | Resultado |
|---|---|
| `ok()`, `error_at()`, `root()` | Validade, offset do primeiro erro, nó raiz (`-1` se inválido). Profundidade máxima 1000; a leitura não usa recursão, então não depende da pilha. |
| `kind(no)` | `json::OBJECT`, `ARRAY`, `STRING`, `NUMBER`, `BOOL`, `NULL` ou `MISSING`. |
| `get(objeto, chave)` | Valor da chave (a última, se repetida), ou `-1`. Chaves com escapes são comparadas já decodificadas. |
| `size(no)`, `at(no, i)`, `key_at(objeto, i, out)` | Tamanho de array/objeto e acesso por posição (O(i)). |
| `first(no)`, `next(entrada)`, `value(entrada)`, `key(entrada, out)` | Percorre em O(n). |
| `string(no, out)` | Texto sem escapes (inclui `\uXXXX` e pares de surrogates). |
| `number_or(no, padrão)`, `int_or(no, padrão)`, `bool_or(no, padrão)` | Valores escalares; o padrão quando o tipo não confere. `int_or` só aceita inteiro exato. |
| `raw(no)` | Bytes do nó como estão na entrada. |

`Writer` monta JSON compacto: `begin_object`, `end_object`, `begin_array`,
`end_array`, `key`, `string`, `number` (NaN e infinitos viram `null`;
números com o menor decimal exato de `fmt::append_f64`), `integer`, `boolean`,
`null_value`, `output()` e `ok()`, que fica `false` se a ordem foi violada
(chave fora de objeto, valor sem chave, fechamento trocado, dois documentos)
ou um texto não era UTF-8. `append_string(out, s)` acrescenta só uma string
JSON. Os testes leem e reescrevem centenas de documentos gerados e comparam
com o módulo `json` do Python.

## API de baixo nível (lexer e validador)


`validate(borrow data,size,profundidade,max_tokens): ValidationResult` verifica exatamente um documento. Resultado Copy contém `valid`, `position` em bytes e contagem de tokens. Profundidade de contêineres 1..64; orçamento explícito inclui pontuação. Strings exigem UTF-8 estrito, escapes conhecidos e pares de surrogates corretos. NUL não escapado é inválido; `\u0000` é válido. BOM é rejeitado. Números seguem a gramática JSON e não têm conversão ou overflow numérico nesta fase. Chaves duplicadas são aceitas e preservadas pelo lexer.

`next(borrow data,size,start): Token` permite percorrer spans de bytes sem reter referências. Tipos 0 EOF, 1 string, 2 number, 3 true, 4 false, 5 null; pontuação usa ASCII. Não substitui `validate`: tokenização isolada não confere gramática. Consumidores mantêm vivo o buffer e interpretam offsets somente dentro de seu tamanho.

`quote(borrow data,size,borrow mut destino): int` serializa uma string UTF-8 sem terminador; retorna comprimento ou -1. Pré-valida capacidade/UTF-8 e preserva o destino em falha. Bytes de controle usam `\u00xx`, inclusive NUL; aspas/backslash são escapados.

Validador: O(bytes), memória O(profundidade), sem árvore ou retenção proporcional a tokens. Serializador: duas passagens, sem alocação. Para árvore, conversão de números e busca por chave, use `parse` acima. Não há JSON incremental entre blocos. Exemplo 24 define limite de documento de 1 MiB. Testes confrontam casos válidos/serialização com o decoder JSON independente do Python e incluem limites/erros que aquele decoder tolera, como surrogate isolado.
