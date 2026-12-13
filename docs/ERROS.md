# Diagnósticos e tratamento de erros 3.1

Erros de compilação mostram arquivo, linha, coluna, trecho e uma indicação de correção. `--diagnostics=json` acrescenta `hint`, `severity` e `endColumn` exclusivo, preservando os campos anteriores. Códigos: veja a tabela abaixo; A002 é ambiente/CLI. As colunas são unidades UTF-16 para o VS Code; offsets retornados por bibliotecas são bytes a partir de zero. O editor mostra a ajuda no painel Problemas e destaca o intervalo informado.

Falhas de programação em execução mantêm status 70: índice fora do limite, ponteiro nulo, divisão por zero, deslocamento fora de 0..63 e assert. O diagnóstico identifica linha e, para módulos, arquivo. `assert(condicao, "contexto do problema")` acrescenta uma mensagem de aplicação; essa mensagem só é avaliada quando a condição falha. Verificações de segurança continuam ativas mesmo com otimização.

Para dados externos, use resultados explícitos:

```assis
import "std/convert.assis";
fn main(): int {
    let count: IntResult = parse_int("12x");
    if (!count.ok) {
        print("Quantidade invalida:", error_message(count.code), count.position);
        free(count); return 1;
    }
    print(count.value); free(count); return 0;
}
```

`Array.try_get(indice, &saida)`, `Array.try_pop(&saida)` e `HashMap.try_get(chave, &saida)` retornam false em ausência/índice inválido/saída nula. Na falha preservam a saída e a coleção. A saída pode guardar qualquer tipo da especialização, incluindo referência. CSV e decodificações também têm ok e posicao.

## Códigos

| Código | Categoria | Exemplos |
|---|---|---|
| A100 | Sintaxe | `esperado ;`, caractere inesperado, declaração fora do lugar |
| A200 | Nomes, membros e módulos | função desconhecida, método inexistente, campo privado, módulo não encontrado |
| A300 | safe, pure e efeitos | chamada a função que não é safe, `text` em assinatura safe |
| A400 | Ownership e empréstimos | mutação com borrow ativo, uso após `move`, referência que escapa |
| A500 | Tipos e chamadas | tipos incompatíveis, número de argumentos, vínculo imutável |
| A001 | Outros erros de fonte | o que não se encaixa acima |
| A002 | Ambiente e linha de comando | arquivo ausente, opção inválida |

Até a 3.3.0-alpha.17 todo erro de fonte saía como A001. Ferramentas que
testavam `code == "A001"` devem aceitar `A001` e `A100` a `A500`.

A linguagem não possui try/catch nem exceções. `Result`/`Option` com `?` propagam a falha para quem chamou, e valores `own` são liberados no fim do escopo; ponteiros brutos em `unsafe` continuam manuais. Falta de memória continua fatal; ponteiros brutos exigem disciplina de propriedade. Este modelo é explícito e permite recuperar erros de entrada sem abortar o processo.
