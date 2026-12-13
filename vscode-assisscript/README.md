# AssisScript para VS Code

Suporte completo à linguagem [AssisScript](https://github.com/Vibe-O-Coder/AssisScript):
explicações com exemplos, erros explicados, correções rápidas, modelos de código,
guia offline e o compilador nativo incluído. Não é preciso instalar mais nada
para editar, compilar e executar.

## Comece aqui

1. Abra uma pasta e confie nela quando o VS Code perguntar.
2. Crie `ola.assis`, digite `main` e escolha a sugestão.
3. Clique em ▶ no topo do editor.

```assis
safe fn main(): int {
    print("Olá, AssisScript!");
    return 0;
}
```

O passo a passo **Primeiros passos com AssisScript** está em Ajuda > Introdução.

## O que a extensão faz

### Explica a linguagem enquanto você escreve

Passe o mouse sobre qualquer palavra-chave (`own`, `borrow`, `safe`, `pure`,
`closure`, `match`, `class`, `for`/`in`, `trait`, `String`, `Result`,
`Option`...) para ver:

- o que ela significa, em linguagem simples;
- um exemplo curto que compila;
- os detalhes técnicos do contrato;
- um link para o capítulo correspondente do guia.

Funções da biblioteca padrão, métodos de `Array`/`HashMap` e funções suas com
comentário `///` também mostram assinatura e documentação.

### Explica os erros e sugere correções

Os erros do compilador aparecem enquanto você digita. Os mais comuns ganham uma
linha **Como resolver** e um link para a página de
**Erros comuns** do guia (clique no código do erro). Os demais mostram a
categoria do código (`A100` sintaxe, `A200` nomes, `A300` safe/pure, `A400`
ownership, `A500` tipos) com uma orientação geral e o link para a tabela de
códigos.

Com o cursor sobre o erro, `Ctrl+.` oferece correções rápidas:

| Erro | Correção |
|---|---|
| `safe exige own/borrow` numa variável `let` | Trocar `let` por `own` |
| `vínculo imutável não pode ser reatribuído` | Trocar `val` por `let` |
| `--safe exige entrada declarada safe fn` | Declarar `safe fn main` |
| `chamada legada em safe exige unsafe` | Envolver a linha em `unsafe { }` |

### Modelos de código

Digite o prefixo e escolha a sugestão. Cada modelo tem uma descrição.

| Prefixo | Insere |
|---|---|
| `main` | Programa completo |
| `fn`, `pure`, `fntexto`, `fnborrow`, `fnmut` | Funções (safe, pura, recebendo texto, lendo ou alterando um recurso) |
| `let`, `val`, `const`, `own` | Declarações |
| `struct`, `valuestruct`, `enum`, `match` | Tipos compostos |
| `class`, `extends`, `metodo`, `metodomut` | Classes e métodos |
| `if`, `ifelse`, `ifv`, `for`, `forin`, `forrange`, `while`, `matchv`, `defer` | Controle de fluxo |
| `array`, `hashmap`, `stringmap`, `deque`, `interp` | Coleções e texto |
| `closure`, `closuremut` | Closures |
| `trait`, `implements` | Traits |
| `result`, `test`, `namespace`, `import` | Erros, testes e módulos |
| `lerlinha`, `args`, `lerarquivo`, `gravar`, `pasta` | Entrada, argumentos, arquivos e pastas (`std/io`, `std/fs`) |
| `json`, `csv`, `ordenar`, `casas`, `sortear`, `sha256`, `agora` | JSON, CSV, ordenação, casas decimais, sorteio, hash e data |

### Guia offline

- **AssisScript: Abrir guia da linguagem**: índice do guia em pré-visualização.
- **AssisScript: Escolher capítulo do guia**: vai direto a um capítulo.
- **AssisScript: Documentação das bibliotecas nativas**: manual de cada módulo `std/`.

### Compilar, executar e testar

| Comando | Atalho |
|---|---|
| AssisScript: Compilar e executar | Botão ▶ |
| AssisScript: Compilar programa | `Ctrl+Shift+B` |
| AssisScript: Verificar arquivo | |
| AssisScript: Executar testes do arquivo | |
| AssisScript: Formatar arquivo | |
| AssisScript: Gerar documentação da API | |

F12 vai à definição, `Ctrl+Shift+O` lista funções e classes e a ajuda de
parâmetros aparece ao digitar `(`. Pacotes `.pillow` e arquivos `.htdl` também
são reconhecidos.

## Configurações

| Configuração | Padrão | Para que serve |
|---|---|---|
| `assisscript.compilerPath` | vazio | Outro compilador. Vazio usa o incluído. |
| `assisscript.entryFile` | `assis.assis` | Entrada usada pelas tarefas. |
| `assisscript.includePaths` | `[]` | Pastas extras de bibliotecas (`-I`). |
| `assisscript.diagnostics` | `true` | Verificar enquanto digita. |
| `assisscript.validationDelay` | `350` | Pausa antes de verificar (ms). |
| `assisscript.runTimeout` | `10` | Limite de execução (s). |
| `assisscript.legacyMode` | `false` | Compilar com `--legacy`. |
| `assisscript.explainErrors` | `true` | Explicações e links nos erros. |

O compilador só roda em pastas confiáveis. Em modo restrito, cores, explicações,
modelos e navegação continuam disponíveis.

## Plataformas

O compilador incluído cobre Windows x64, Linux x64/ARM64 e macOS x64/ARM64
(experimental). Em outra plataforma, configure `assisscript.compilerPath`.
