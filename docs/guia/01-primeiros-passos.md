# 1. Primeiros passos

## Instalar

- **Windows:** execute `instalar-windows.cmd` na raiz do repositório.
- **Linux:** execute `sh instalar.sh`.

Abra um terminal novo e confira:

```sh
assis version
```

Detalhes e opções estão em [INSTALACAO.md](../INSTALACAO.md).

## O primeiro programa

Crie `ola.assis`:

```assis
safe fn main(): int {
    print("Olá, AssisScript!");
    return 0;
}
```

Linha por linha:

- `safe fn main(): int` declara a função de entrada. `fn` abre uma função,
  `main` é o nome obrigatório da entrada e `: int` é o tipo de retorno.
- `safe` diz que a função só usa operações que o compilador consegue verificar
  (memória, tipos e efeitos). A entrada precisa ser `safe` por padrão. O
  [capítulo 4](04-funcoes-e-efeitos.md) explica o porquê.
- `print(...)` escreve na tela e pula linha.
- `return 0;` devolve o código de saída do programa. Zero significa sucesso.
- Toda instrução termina com `;` e todo bloco usa `{ }`.

Rode:

```sh
assis run ola.assis
```

## Os comandos principais

| Comando | O que faz |
|---|---|
| `assis new projeto` | Cria uma pasta com `assis.assis` e um pacote de exemplo. |
| `assis check arquivo.assis` | Verifica tipos, memória e efeitos sem gerar executável. |
| `assis run arquivo.assis` | Compila e executa. |
| `assis build arquivo.assis -o programa` | Gera o executável nativo. |
| `assis test testes.assis` | Executa as funções `test_...` do arquivo. |
| `assis fmt arquivo.assis` | Formata o código. |
| `assis doc arquivo.assis` | Gera a documentação da API pública. |

O executável gerado não depende de Node, Python nem de um compilador C. Para
outros sistemas, use `--target`: `linux-x64`, `linux-arm64`, `windows-x64`,
`macos-x64` ou `macos-arm64`.

## Usar no VS Code

1. Instale o arquivo `.vsix` da raiz do repositório: em Extensões, menu `...`,
   **Instalar do VSIX**.
2. Abra a pasta do projeto e confie nela quando o VS Code perguntar. Sem
   confiança, o editor colore e explica o código, mas não roda o compilador.
3. Abra um `.assis`. Erros aparecem sublinhados enquanto você digita.
4. Passe o mouse sobre qualquer palavra-chave (`own`, `borrow`, `safe`...)
   para ver uma explicação curta com exemplo.
5. Digite `main`, `fn`, `class`, `for` ou `closure` e escolha a sugestão para
   inserir um modelo pronto.
6. Use o botão ▶ no canto superior do editor para compilar e executar.

O passo a passo **Primeiros passos com AssisScript** também aparece na tela de
boas-vindas do VS Code (Ajuda > Introdução). Mais detalhes no
[capítulo 11](11-ferramentas.md).

## Próximo passo

[Valores e tipos](02-valores-e-tipos.md).
