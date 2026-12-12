# AssisScript 3.3 alpha no VS Code

> O resumo do que a extensão faz, com tabelas de comandos, modelos e
> configurações, está no [capítulo 11 do guia](guia/11-ferramentas.md#extensão-do-vs-code)
> e na página da própria extensão (`vscode-assisscript/README.md`). Esta página
> registra o histórico e os detalhes de cada entrega.

## Novidades desta continuação

- Hover de palavras-chave com explicação simples, exemplo, detalhes técnicos e
  link para o [guia](guia/README.md). O texto fica em `vscode-assisscript/src/guide.json`.
- Erros comuns com "Como resolver" e link para [Erros comuns](guia/ERROS-COMUNS.md);
  regras em `vscode-assisscript/src/diagnostics.json`.
- Correções rápidas (`Ctrl+.`): `let` → `own`, `val` → `let`, `safe fn main`,
  envolver chamada legada em `unsafe { }`.
- Snippets reescritos, todos com descrição e código que compila.
- Passo a passo **Primeiros passos com AssisScript** (Ajuda > Introdução).
- `python tools/check-guide-examples.py` compila os exemplos do guia, do hover,
  do passo a passo e dos snippets.

O [VSIX atual](../assisscript-3.3.0-alpha.17.vsix) é `3.3.0-alpha.17`. Em Extensões, escolha
**Instalar do VSIX** ou execute `code --install-extension <caminho-do-vsix> --force`
para atualizar um build anterior da mesma versão. O compilador usado
pelo editor vem do pacote quando `assisscript.compilerPath` está vazio.
[Build e verificação desta rodada](relatorios/2026-11-14-crawler-e-selecao.md).
O [histórico da atualização anterior](relatorios/2026-11-13-compilador-vsix.md)
registra o candidato de 13/11.

O pacote inclui binários nativos, bibliotecas, referência de API, manuais
e ícones. `val`, `pure` e `private` têm destaque, documentação e navegação.
O editor oferece assinaturas para callbacks, métodos e construtores
genéricos. `own`, `borrow`, retornos com origem de vida e callbacks `safe`
aparecem na navegação e na ajuda de assinatura.

Funções `f<T>` e structs `Caixa<T>` são reconhecidas pelo editor. Navegação preserva a declaração original; ajuda de parâmetros em `f::<int>(...)` e `new Caixa<int>(...)` e campos de `Caixa<int>` exibem tipos substituídos. Os snippets `genericafuncao`, `genericstruct` e `genericachamada` inserem a sintaxe. O compilador é a autoridade para aridade, tipos, pureza e ownership; o editor não infere constraints ou vidas.

Use **AssisScript: Documentação das bibliotecas nativas** para escolher o manual individual offline. Hover e assinaturas acompanham novas funções e métodos recuperáveis. Diagnósticos mostram a indicação de correção e o intervalo informado pelo compilador. Veja [tratamento de erros](ERROS.md).

Abra AssisScript.code-workspace ou um projeto criado por assis new. Use os comandos AssisScript: Verificar arquivo, Compilar programa e Compilar e executar; Ctrl+Shift+B também oferece a tarefa de compilação.

## Ajuda técnica

Passe o mouse sobre palavras da linguagem, funções de stdlib, funções próprias ou métodos de Array<T>/HashMap<K, V>. A ajuda mostra assinatura, tipos concretos, efeitos, precondições, propriedade da memória e complexidade quando pertinente. Os métodos intrínsecos usam src/reference.json como fonte de documentação; funções padrão são documentadas nos próprios fontes.

Funções de biblioteca própria devem ter comentários ///, miyabi ou /** ... */ imediatamente acima. O texto chega ao hover e à ajuda de parâmetros. @param e @return são preservados na documentação. Sem comentário, a extensão oferece a assinatura.

Sugestões após ponto, F12, assinaturas e símbolos reconhecem nomes livres, structs, tipos genéricos, #yuri e #body. Pacotes .pillow são reconhecidos, percorridos e observados para atualização. Diagnósticos usam o compilador e incluem dependências não salvas.

O comando AssisScript: Abrir guia da linguagem abre o guia incluído em pré-visualização Markdown, sem internet; AssisScript: Escolher capítulo do guia vai direto a um capítulo.

## Entrada tipada e constantes locais

Em um arquivo `.assis` vazio, expanda o snippet `readint` para criar um leitor
e tratar erros de entrada. O VSIX inclui `exemplos/68_typed_input.assis` e os
manuais de [stdin](BIBLIOTECA-cli.md) e [parsers](BIBLIOTECA-parse.md). Abra o
exemplo em uma pasta confiável e use **AssisScript: Compilar e executar**.
Informe nome, quantidade, preço com ponto decimal e `true` ou `false`, um valor
por linha. Em um bloco, `const LIMITE: int = 256;` declara um vínculo imutável
com inicializador constante. O editor limita navegação e sugestões ao escopo.

Para validar um pacote de desenvolvimento, reconstrua os compiladores dos
hosts a distribuir e execute `python tools/package-vscode.py --bin-dir build/vsix-compilers`.
O candidato desta unidade usa Windows x64 e Linux x64.
Em outros hosts, configure `assisscript.compilerPath` para um compilador
compatível quando o pacote não incluir um para a plataforma.

## Ícones

Execute AssisScript: Ativar ícones de arquivos ou selecione o tema AssisScript (Miyabi). A primeira imagem identifica .assis e .pillow. A contribuição da linguagem também fornece esse ícone como padrão quando o tema ativo permite. Temas de ícones de terceiros podem prevalecer; o tema incluído garante a associação. O workspace fornecido já seleciona esse tema.

O ícone do programa compilado é o segundo fornecido, incorporado no próprio PE Windows. Não depende do VS Code ou do tema. ELF Linux não tem recurso de ícone de Explorer.

## Configuração

- assisscript.compilerPath: caminho opcional do compilador; vazio usa o binário do VSIX.
- assisscript.entryFile: entrada do projeto, padrão assis.assis.
- assisscript.includePaths: diretórios adicionais, equivalentes a -I.
- assisscript.diagnostics: habilita análise durante a edição.
- assisscript.validationDelay: espera após digitação, padrão 350 ms.
- assisscript.runTimeout: limite de execução, padrão 10 segundos.

Execução e análise de código exigem workspace confiável; cores, documentação e navegação continuam disponíveis em modo restrito. Windows x64 e Linux x86_64 são os destinos suportados.

## Continuação alpha.8

Inteiros de largura fixa e f32/f64 têm [contrato numérico](NUMEROS.md). Módulos `namespace`/`public` e resolução offline com `assis.pkg`/`assis.lock` estão em [pacotes](PACOTES-E-NAMESPACES.md). `cli`, `json`, `time`, `log`, `iterators` e `events` são bibliotecas opcionais novas, com empréstimos explícitos e limites documentados.

Comandos `fmt`, `test`, `doc`, LSP independente e símbolos/DWARF: [ferramentas](FERRAMENTAS-ALPHA.8.md). Relógio civil, espera, saída binária, cancelamento e persistência: [contratos](EVENTOS-E-PERSISTENCIA.md). Classes/Texto gerenciados gerais, variantes Move, capturas e slices gerais permanecem abertos; os caminhos C continuam com a fronteira legada documentada.
