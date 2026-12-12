# Guia do AssisScript

Este guia ensina a linguagem do zero, em ordem. Cada capítulo explica **o que**
é um recurso, **por que** ele existe e **como** usar, com exemplos que compilam
na versão atual (3.3.0-alpha.17, com as mudanças da revisão de dezembro de 2026). Os manuais técnicos em `docs/` continuam
sendo a referência completa de contratos; este guia é a porta de entrada.

> Todos os blocos ` ```assis ` deste guia são verificados pelo compilador com
> `python tools/check-guide-examples.py`. Se um exemplo deixar de compilar,
> o guia está desatualizado e a verificação falha.

## Capítulos

1. [Primeiros passos](01-primeiros-passos.md): instalar, criar, rodar e usar o VS Code.
2. [Valores e tipos](02-valores-e-tipos.md): `let`, `val`, `const`, números, texto e conversões.
3. [Controle de fluxo](03-controle-de-fluxo.md): `if`, `while`, `for`, `break`, `continue`.
4. [Funções e efeitos](04-funcoes-e-efeitos.md): `fn`, `safe`, `pure`, `unsafe` e generics.
5. [Memória: own, borrow e move](05-memoria.md): quem é dono de cada recurso.
6. [Structs, enums e classes](06-tipos-compostos.md): `struct`, `value struct`, `enum`, `match`, `class`.
7. [Coleções e texto](07-colecoes-e-texto.md): `Array`, `HashMap`, `String`, `+`, `"${...}"`, slices e `print`.
8. [Closures](08-closures.md): funções que carregam dados, peça por peça.
9. [Erros e resultados](09-erros.md): `Option`, `Result`, `try_alloc`, `try_new` e `assert`.
10. [Módulos e pacotes](10-modulos-e-pacotes.md): `import`, `namespace`, `public`, `.pillow`.
11. [Ferramentas](11-ferramentas.md): linha de comando, testes, formatação e a extensão do VS Code.
12. [Traits](12-traits.md): `trait`, `implements`, métodos padrão, `<T: Trait>`, traits genéricos e listas de objetos diferentes.
13. [A biblioteca padrão no dia a dia](13-biblioteca-padrao.md): entrada e argumentos, arquivos e pastas, números com casas decimais, ordenar listas, JSON, CSV e sorteios.

Apoio:

- [Referência rápida](REFERENCIA-RAPIDA.md): a sintaxe inteira em uma página.
- [Erros comuns do compilador](ERROS-COMUNS.md): o que cada mensagem e cada código (`A100` a `A500`) quer dizer e como corrigir.
- [Sintaxe em revisão](SINTAXE-EM-MUDANCA.md): partes que devem mudar e onde atualizar quando mudarem.

## Como ler

Se você vem de C, C++ ou Rust, leia os capítulos 1, 4 e 5 com atenção: são as
diferenças principais. Se vem de Python ou JavaScript, siga a ordem; o
capítulo 5 é o mais novo para você e merece calma.

Três ideias resumem a linguagem:

1. **Tudo é tipado e explícito.** Não há conversão automática entre números
   nem entre `int` e `bool`.
2. **O compilador sabe quem é dono de cada recurso.** Não há coletor de lixo;
   a memória é liberada sozinha quando o dono sai de escopo (`own`).
3. **Funções declaram o que podem fazer.** `pure` não tem efeitos, `safe` tem
   efeitos verificados, e código sem garantias fica dentro de `unsafe { }`.
