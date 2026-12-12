# Erros comuns do compilador

O compilador mostra o arquivo, a linha, a coluna e a mensagem. Esta página
explica as mensagens mais frequentes em linguagem simples. A extensão do VS Code
mostra essas explicações direto no erro (configuração
`assisscript.explainErrors`).

Cada seção tem um identificador estável (`#e-...`) usado pela extensão.

<a id="codigos"></a>
## Códigos de erro

Todo erro vem com um código que diz a categoria. Ele aparece antes da mensagem
(`arquivo.assis:3:5: A400: ...`), no painel Problemas do VS Code e no campo
`code` de `--diagnostics=json`.

| Código | Categoria | O que costuma ser | Onde ler |
|---|---|---|---|
| `A100` | Sintaxe | falta `;`, `}` ou `)`; caractere inesperado; `${` sem `}` | [capítulo 1](01-primeiros-passos.md) e a [referência rápida](REFERENCIA-RAPIDA.md) |
| `A200` | Nomes e módulos | função, campo ou módulo com nome errado ou sem `import`; membro privado | [capítulo 10](10-modulos-e-pacotes.md) |
| `A300` | `safe`, `pure` e efeitos | chamada a função que não é safe; efeito dentro de `pure` | [capítulo 4](04-funcoes-e-efeitos.md) |
| `A400` | Ownership e empréstimos | uso depois de `move`; mudar algo emprestado; referência que escapa | [capítulo 5](05-memoria.md) |
| `A500` | Tipos e chamadas | tipos diferentes (`f64 * int`); argumentos errados; trait não implementado | [capítulo 2](02-valores-e-tipos.md) e [capítulo 12](12-traits.md) |
| `A001` | Outros | o que não se encaixa acima | esta página |
| `A002` | Ambiente e linha de comando | arquivo não encontrado, opção inválida | [capítulo 11](11-ferramentas.md) |

Até a 3.3.0-alpha.17 todo erro saía como `A001`. Tabela técnica em
[ERROS.md](../ERROS.md#códigos).

<a id="e-safe-main"></a>
## `--safe exige entrada declarada safe fn`

**O que significa:** a entrada `main` está marcada de um jeito que desliga a
verificação (por exemplo, `unsafe fn main`), ou o código é de uma versão antiga.
A entrada precisa ser segura para que o programa inteiro tenha memória verificada.

**Como corrigir:** escreva só `fn main()` (o compilador confere a segurança
sozinho) ou `safe fn main()`. A correção rápida do VS Code faz isso. Para código antigo que ainda usa memória manual, use `--legacy`
(ou `assisscript.legacyMode`).

<a id="e-own-borrow"></a>
## `safe exige own/borrow`

**O que significa:** o compilador não conseguiu deduzir quem é dono de um
recurso. Os casos mais comuns: `let` com tipo escrito guardando um `new`
(`let p: Ponto = new Ponto(1, 2);`), um parâmetro `text`, ou uma função de
biblioteca padrão antiga.

**Como corrigir:**

- Tire o tipo (`let p = new Ponto(1, 2);`) ou troque `let` por `own`. A correção
  rápida do VS Code faz a troca.
- Texto como parâmetro: `fn f(nome: slice<byte>)`.

Veja o [capítulo 5](05-memoria.md).

<a id="e-nao-safe"></a>
## `X não é safe; causa em arquivo:linha: ...`

**O que significa:** você chamou uma função sem marcador, e o compilador
descobriu que ela faz algo que não consegue verificar (memória manual, ponteiro
cru, chamada a código legado). A mensagem aponta a linha da causa. A variante
`X não é safe porque chama Y` mostra a cadeia de chamadas até a causa.

**Como corrigir:** abra a linha indicada e corrija a causa (por exemplo, use
`own`/`borrow` na assinatura). Se a função é mesmo de baixo nível, declare
`unsafe fn` e chame-a dentro de `unsafe { ... }`.

<a id="e-movido"></a>
## `uso de proprietário movido ou liberado`

**O que significa:** a variável já entregou seu recurso com `move(...)` (ou ele
foi liberado), e o código tentou usá-la depois.

**Como corrigir:** use a variável que recebeu o recurso, ou só faça o `move`
depois do último uso. Se a função chamada só precisa ler, mude o parâmetro dela
para `borrow` e não use `move`.

<a id="e-borrow-ambiguo"></a>
## `retorno borrow sem origem é ambíguo`

**O que significa:** a função devolve um empréstimo (`: borrow T`) e tem mais
de um parâmetro emprestado (ou `self` e outro parâmetro), então o compilador não
sabe de qual deles o resultado depende.

**Como corrigir:** diga a origem: `: borrow(self) T` ou `: borrow(nome) T`.

<a id="e-borrow-ativo"></a>
## `não é possível mover/liberar proprietário com borrow ativo`

**O que significa:** há um empréstimo (`borrow`) do recurso ainda vivo, e o
código tentou mover, alterar ou liberar o dono.

**Como corrigir:** use a variável emprestada pela última vez antes de mover ou
alterar o dono (um `let leitura = p;` termina no último uso), ou reorganize a
ordem das linhas. Um `borrow x: T = ...` escrito com tipo dura até o fim do
bloco: coloque-o num bloco `{ ... }` que acabe antes. Veja o
[capítulo 5](05-memoria.md#até-quando-dura-um-empréstimo).

<a id="e-unsafe"></a>
## `chamada legada em safe exige unsafe { ... }`

**O que significa:** a função chamada não é `safe` nem `pure` (é código legado
ou uma biblioteca antiga), então o compilador não pode garantir a segurança da
chamada.

**Como corrigir:** se a função é sua, corrija o que a torna insegura (ou
declare-a `unsafe fn` de propósito). Se é de uma biblioteca, envolva só a
chamada em `unsafe { ... }`. A correção rápida do
VS Code faz isso na linha.

<a id="e-pure"></a>
## `efeito não permitido em pure`

**O que significa:** uma função `pure` tentou imprimir, ler arquivo, alocar ou
chamar algo que não é `pure`.

**Como corrigir:** tire o efeito da função (devolva o valor e imprima em quem
chama) ou apague o `pure` (a função passa a ser `safe`). A variante
`pure não permite função com efeitos: f` aparece quando a função `pure` chama
outra que imprime ou aloca.

<a id="e-imutavel"></a>
## `vínculo imutável não pode ser reatribuído`

**O que significa:** a variável foi declarada com `val` ou `const` e o código
tentou mudar seu valor.

**Como corrigir:** declare com `let` se ela precisa mudar. A correção rápida
faz a troca.

<a id="e-interrogacao-retorno"></a>
## `? devolve o Err cedo, então a função precisa devolver Result`

**O que significa:** o `?` sai da função devolvendo o erro (ou o `None`). Para
isso, a própria função precisa devolver `Result` com o mesmo tipo de erro (ou
`Option`). Em `fn main()`, que não devolve nada, não há para onde mandar o erro.

**Como corrigir:** mude o tipo de retorno da função ou trate o caso com
`match (valor) { Ok(v) { ... } Err(e) { ... } }`.

<a id="e-interrogacao-lugar"></a>
## `? não pode ser usado aqui`

**O que significa:** o `?` é calculado antes do resto da instrução. Em uma
condição de `while`/`for`, em `else if`, depois de `&&`/`||`, dentro de `if`
como valor ou numa closure curta, isso mudaria quando (ou quantas vezes) ele roda.

**Como corrigir:** guarde o valor numa variável antes: `val n = ler()?;` e use `n`.

<a id="e-bool"></a>
## `condição deve ser bool`

**O que significa:** `if`, `while` e `for` só aceitam `bool`. Números não viram
verdadeiro/falso sozinhos.

**Como corrigir:** compare explicitamente: `if (x != 0)`, `if (lista_vazia == false)`.

<a id="e-tipo"></a>
## `não é possível usar X como Y`

**O que significa:** o valor tem um tipo e o lugar espera outro. Não há
conversão automática, nem entre números.

**Como corrigir:** converta explicitamente: `byte(valor)`, `f64(valor)`,
`int(valor)`. Literais inteiros são `int`; para um campo `byte`, escreva
`byte(255)`.

<a id="e-slice-retorno"></a>
## `slice exige retorno borrow com origem explícita`

**O que significa:** uma função devolve uma fatia (`slice<byte>`), que é só uma
visão de memória de outra pessoa. O compilador precisa saber de quem.

**Como corrigir:** declare a origem: `fn nome(self): borrow(self) slice<byte>`.
Veja [OWNERSHIP-FUNCOES.md](../OWNERSHIP-FUNCOES.md).

<a id="e-colecao-text"></a>
## `safe exige coleções sem text de vida externa`

**O que significa:** `Array<text>` e `HashMap<text, ...>` guardam referências a
textos cuja memória o compilador não controla.

**Como corrigir:** use `String` (texto com dono): `Array<String>`, campo
`own nome: String`. Veja o [capítulo 7](07-colecoes-e-texto.md#texto-em-funções-campos-e-listas).

<a id="e-texto-montado"></a>
## `texto montado com + ou "${...}" não pode ficar na condição de um laço`

**O que significa:** o compilador monta o texto numa variável escondida antes
da instrução. Numa condição de `while` (avaliada várias vezes) ou do lado
direito de `&&`/`||` (que pode nem ser avaliado), isso mudaria o resultado.

**Como corrigir:** monte o texto antes, numa variável, e use a variável na
condição; num laço, atualize a variável no fim do corpo.

<a id="e-interpolacao"></a>
## `interpolação ${ sem } de fechamento`

**O que significa:** um `${` dentro de um texto abriu uma expressão que não foi
fechada com `}` na mesma linha.

**Como corrigir:** feche a expressão: `"total: ${n}"`. Para escrever `${`
literalmente, use `\${`.

<a id="e-trait-implementa"></a>
## `X não implementa T.metodo`

**O que significa:** a classe declarou `implements T`, mas falta um método
obrigatório do trait (um método sem corpo padrão).

**Como corrigir:** escreva o método com os mesmos parâmetros e retorno do
trait. Mensagens parecidas: `metodo deve retornar R como em T`,
`parâmetro p de metodo deve ser R`, `metodo altera self, mas T declara self sem
mut`. Veja o [capítulo 12](12-traits.md).

<a id="e-trait-restricao"></a>
## `f exige T: Trait, mas X não implementa Trait`

**O que significa:** uma função genérica com `<T: Trait>` foi chamada com um
tipo que não declara `implements Trait`.

**Como corrigir:** acrescente `implements Trait` à classe (com os métodos) ou
passe outro tipo.

<a id="e-deduzir-tipo"></a>
## `não foi possível deduzir o tipo de x; escreva x: Tipo`

**O que significa:** uma closure curta como `x => x + 1` foi criada sem nada
que diga o tipo de `x`: ela não vai direto para um parâmetro com tipo, e o
parâmetro não tem anotação.

**Como corrigir:** anote o parâmetro (`(x: int) => x + 1`) ou escreva o tipo da
variável (`own f: closure(int): int = x => x + 1;`). A correção rápida do VS
Code insere a anotação. Veja o [capítulo 8](08-closures.md#de-onde-vêm-os-tipos).

<a id="e-captura-fn"></a>
## `closure curta captura k, mas o destino exige fn sem capturas`

**O que significa:** a função que recebe a closure pede `fn(...)` ou
`pure fn(...)`, um tipo que não leva dados junto, mas o corpo usa uma variável
de fora (`k`).

**Como corrigir:** passe o valor como parâmetro em vez de capturá-lo, ou mude o
parâmetro da função que recebe para `closure(...)`. Veja o
[capítulo 8](08-closures.md#com-funções-da-biblioteca).

<a id="e-captura-self"></a>
## `closure curta não captura self`

**O que significa:** dentro de um método, uma closure curta usou `self`. Ela
não pode guardar um empréstimo do próprio objeto.

**Como corrigir:** copie o que precisa para uma variável antes
(`val taxa = self.taxa;`) e use a variável na closure.

<a id="e-esperado"></a>
## `esperado X; encontrado Y`

**O que significa:** erro de sintaxe. Falta um símbolo, como `;`, `)` ou `}`,
ou há uma palavra no lugar errado.

**Como corrigir:** olhe a coluna indicada e a linha anterior. Causas comuns:
`;` esquecido no fim da linha anterior, variante de enum sem `()`
(`new Forma.Vazio()`), ou uma palavra que não é aceita naquele ponto (por exemplo,
`defer` só aceita `free(...)`).
