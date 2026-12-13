# 11. Ferramentas

## Linha de comando

```sh
assis new meu_app                     # cria projeto
assis check meu_app/assis.assis       # verifica sem gerar executável
assis run meu_app/assis.assis         # compila e executa
assis run meu_app/assis.assis --debug # com verificações extras de execução
assis build meu_app/assis.assis -o app                        # executável do sistema atual
assis build meu_app/assis.assis --target windows-x64 -o app   # outro sistema
assis fmt arquivo.assis               # formata (use --check para só conferir)
assis test testes.assis               # roda funções test_...
assis doc biblioteca.assis -o API.md  # documentação da API pública
assis lock assis.assis                # fixa dependências do assis.pkg
```

`--legacy` compila código antigo com memória manual (sem verificação de memória).
Use só para migrar projetos antigos.

## Testes

`assis test` executa toda função global cujo nome começa com `test_`. Ela passa
se retornar `true` (para `bool`), `0` (para `int`) ou simplesmente terminar
(para `void`). Um `assert` falso reprova.

```assis
fn dobro(x: int): int { return x * 2; }

fn test_dobro(): bool {
    return dobro(2) == 4;
}

fn test_zero() {
    assert(dobro(0) == 0);
}
```

```sh
assis test testes.assis
# ASSIS: 2 testes passaram
```

## Documentação de funções

Comentários `///` logo acima de uma declaração viram documentação. Ela aparece
no hover do VS Code, na ajuda de parâmetros e no `assis doc`:

```assis
/// Calcula o preço com desconto.
/// @param preco valor original em centavos
/// @param pct desconto de 0 a 100
/// @return preço final em centavos
fn com_desconto(preco: int, pct: int): int {
    return preco - preco * pct / 100;
}
```

## Mensagens de erro

Cada erro mostra arquivo, linha, coluna, um **código** e uma ajuda:

<!-- check: skip -->
```text
conta.assis:3:24: A500: operação de ponto flutuante exige tipos iguais e operador aritmético/comparação
      print(preco * 3);
                  ^
  Ajuda: Confira os tipos na declaração e na assinatura da função. ...
```

O código diz a categoria: `A100` sintaxe, `A200` nomes e módulos, `A300`
`safe`/`pure`, `A400` ownership, `A500` tipos, `A001` outros e `A002`
ambiente/linha de comando. A tabela com o que fazer em cada caso está em
[Erros comuns](ERROS-COMUNS.md#codigos). Editores e scripts podem pedir o
erro em JSON com `assis check arquivo.assis --diagnostics=json`.

## Desempenho

`assis build` e `assis run` já otimizam: não existe modo "release" separado.
No x86-64 (Linux, Windows e macOS Intel), funções com números, `bool`,
`f64`, campos, listas e métodos passam por um gerador em forma SSA, que guarda
valores em registradores, junta cálculos repetidos e tira leituras de dentro
de laços. O resto do programa usa o gerador antigo; os dois convivem no mesmo
executável. ARM64 usa só o gerador antigo por enquanto.

Opções para comparar e investigar:

| Opção | Para quê |
|---|---|
| `--no-ssa` | Gera tudo pelo gerador antigo. Útil para confirmar se uma diferença de resultado vem do gerador novo. |
| `--no-opt` | Desliga todas as otimizações. |
| `ASSIS_SSA_WHY=1 assis build ...` | Lista, no terminal de erro, as funções que ficaram no gerador antigo e por quê. |
| `ASSIS_SSA_DUMP=1 assis build ...` | Mostra o código SSA das funções otimizadas (para quem trabalha no compilador). |

<!-- check: skip -->
```sh
assis build fib.assis -o fib            # otimizado (padrão)
assis build fib.assis --no-ssa -o fib2  # gerador antigo, para comparar
ASSIS_SSA_WHY=1 assis build app.assis -o app
```

Se `--no-ssa` mudar o resultado de um programa, é um erro do compilador:
guarde o arquivo e abra uma issue. As medições contra C (gcc -O2) estão em
[DESEMPENHO-BACKEND-2026-12.md](../DESEMPENHO-BACKEND-2026-12.md) e em
`benchmarks/c-comparativo`.

## Extensão do VS Code

Instale o `.vsix` da raiz do repositório (Extensões > `...` > **Instalar do
VSIX**). A extensão traz o compilador; não é preciso instalar nada além dela
para editar e rodar.

### O que a extensão faz

| Recurso | Como usar |
|---|---|
| Explicação de palavras-chave | Passe o mouse sobre `own`, `borrow`, `safe`, `closure`, `match`... Aparece uma explicação curta, um exemplo e um link para o capítulo deste guia. |
| Documentação de funções | Hover em funções da stdlib, métodos de `Array`/`HashMap` e funções suas com `///`. |
| Erros enquanto digita | O compilador verifica o arquivo após uma pausa na digitação. |
| Explicação de erros | Os erros mais comuns ganham uma explicação em linguagem simples e um link para [Erros comuns](ERROS-COMUNS.md). Os outros mostram a categoria do código (`A100` a `A500`) e levam à tabela de códigos. |
| Correções rápidas | Na lâmpada (Ctrl+.): trocar `let` por `own`, `val` por `let`, corrigir a declaração de `main`, envolver uma chamada em `unsafe { }`. |
| Modelos (snippets) | Digite `main`, `fn`, `pure`, `struct`, `class`, `enum`, `match`, `for`, `closure`, `test`, `trait`, `interp`... e, para a biblioteca padrão, `lerlinha`, `args`, `lerarquivo`, `gravar`, `pasta`, `json`, `csv`, `ordenar`, `sortear`, `casas`. |
| Navegação | F12 vai à definição; Ctrl+Shift+O lista funções e classes. |
| Ajuda de parâmetros | Aparece ao digitar `(` numa chamada. |
| Executar | Botão ▶ no topo do editor, ou **AssisScript: Compilar e executar**. Ctrl+Shift+B compila. |
| Guia offline | **AssisScript: Abrir guia da linguagem** abre este guia sem internet. |
| Passo a passo | Ajuda > Introdução > **Primeiros passos com AssisScript**. |

### Configurações

| Configuração | Padrão | Para que serve |
|---|---|---|
| `assisscript.compilerPath` | vazio | Caminho de outro compilador. Vazio usa o que vem com a extensão. |
| `assisscript.entryFile` | `assis.assis` | Arquivo de entrada usado pelas tarefas. |
| `assisscript.includePaths` | `[]` | Pastas extras de bibliotecas (como `-I`). |
| `assisscript.diagnostics` | `true` | Verificar enquanto digita. |
| `assisscript.validationDelay` | `350` | Pausa, em ms, antes de verificar. |
| `assisscript.runTimeout` | `10` | Limite de execução, em segundos. |
| `assisscript.legacyMode` | `false` | Compilar com `--legacy`. |
| `assisscript.explainErrors` | `true` | Acrescentar explicações simples aos erros do compilador. |

O compilador só roda em pastas confiáveis. Em modo restrito, cores, hover,
snippets e navegação continuam funcionando.

### Outros editores

`node tools/assis-lsp.js` é um servidor LSP por stdio, para qualquer editor
com cliente LSP. Veja [FERRAMENTAS-ALPHA.8.md](../FERRAMENTAS-ALPHA.8.md).

## Próximo passo

[Traits](12-traits.md).
