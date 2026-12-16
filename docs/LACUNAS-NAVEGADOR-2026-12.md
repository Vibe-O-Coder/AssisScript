# Lacunas da linguagem achadas pelo AssisBrowser (dezembro de 2026)

Lista de origem: `AssisBrowser/docs/LACUNAS-ASSISSCRIPT.md`. Testes: `tests/test-language-gaps.py`.

| # | Lacuna | Como ficou |
| --- | --- | --- |
| 1 | Empréstimos não se separavam por campo | Empréstimos vivem no campo (`self.a`, `self.b`). `self.b.usa(self.a)` compila; conflito só no mesmo campo, num campo que contém o outro, ou num uso do objeto inteiro (`le(self)` com `self.a` emprestado mut). |
| 2 | Função não devolvia texto literal | `fn nome(): borrow(static) slice<byte>` aceita só literais, `b"..."` e outras funções `borrow(static)`. Sem anotação, uma função `slice<byte>` cujos retornos são todos literais é deduzida como `borrow(static)`. `borrow mut(static)` é erro. |
| 3 | Literais não se juntavam | `"a" "b"` (também em linhas diferentes) vira um literal só, em tempo de compilação. Textos com `${}` não se juntam. `b"..."` adjacentes também se juntam. |
| 4 | `utf8("\x89")` gravava U+0089 | `b"\x89PNG\r\n\x1a\n"`: `\xHH` grava o byte. Mesmo tipo de `utf8("...")` (slice estático). `\u` é recusado. |
| 5 | `val` sem slice; `pure fn` sem slices | `val s: slice<byte> = "abc";` e `pure fn f(s: slice<byte>): int` (parâmetro vira borrow; pode indexar e usar `len`). Chamada com slice lê memória, então não entra no inline escalar nem na troca de cauda. |
| 6 | Inteiro para buffer | `binary::Buffer.append_int(v)` e `append_hex(v: u64, largura)`. |
| 7 | Classe com `drop` não movia campo | Métodos com `borrow mut self` podem `move(self.campo)` desde que devolvam um valor antes de sair (inclusive `self.a = f(move(self.a))`). Esquecer é erro A400. |
| 8 | Sem endereço de buffer para struct C | `address_of(buffer): u64`, só dentro de `unsafe`. |
| 9 | `own` local não era reatribuível | `dono = new T(...)` libera o valor anterior (se não foi movido). Recusado com borrow ativo ou se o `own` foi movido fora do laço onde é reatribuído. |
