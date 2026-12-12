# std/path.assis

Caminhos de arquivo como texto, sem acessar o disco. Importe
`import "std/path.assis";` e use o prefixo `path::`.

Aceita `/` e `\` como separadores e `C:` no começo (Linux, macOS e Windows).
Caminhos montados pela biblioteca usam `/`, que o Windows também aceita.
`base_name`, `dir_name`, `extension` e `stem` devolvem recortes emprestados da
entrada, sem alocar; `join` e `normalize` devolvem `unicode::String` novo.

```assis
import "std/path.assis";

fn main() {
    val arquivo = "fotos/2026/praia.jpg";
    print(path::base_name(arquivo), path::dir_name(arquivo), path::extension(arquivo), path::stem(arquivo));
    // praia.jpg fotos/2026 .jpg praia
    own limpo = path::normalize("a/./b/../c//d.txt");
    print(limpo);   // a/c/d.txt
    own junto = path::join("saida", "relatorio.csv");
    print(junto);   // saida/relatorio.csv
}
```

| Função | Exemplo |
|---|---|
| `base_name(p)` | `"a/b/c.txt"` → `"c.txt"`; `"a/b/"` → `"b"`; `"/"` → `""` |
| `dir_name(p)` | `"a/b/c"` → `"a/b"`; `"c"` → `""`; `"/c"` → `"/"` |
| `extension(p)` | `"foto.tar.gz"` → `".gz"`; `".bashrc"` e `".."` → `""` |
| `stem(p)` | `"a/foto.png"` → `"foto"` |
| `is_absolute(p)` | `"/x"`, `"\x"`, `"C:\x"` → `true` |
| `join(base, parte)` | um separador entre os dois; `parte` absoluta substitui `base` |
| `normalize(p)` | separadores viram `/`, some `.`, `x/..` se cancela, barras repetidas se juntam, vazio vira `"."`; `..` acima da raiz é descartado e no começo de caminho relativo é mantido. Não segue links simbólicos. |
| `is_separator(c)` | `/` ou `\` |
