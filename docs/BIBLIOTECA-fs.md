# std/fs.assis

Arquivos em código **safe**. Importe `import "std/fs.assis";`. Caminhos são
`slice<byte>`: literais, `val` com literal ou `unicode::String.as_slice()`.

```assis
import "std/fs.assis";
import "std/unicode.assis";

fn main(): int {
    val caminho = "notas.txt";
    if (!fs::write_text(caminho, "primeira linha\n")) { print("erro", fs::error()); return 1; }
    fs::append_text(caminho, "segunda linha\n");
    let texto = new unicode::String();
    if (fs::read_text(caminho, texto)) { print(texto); }
    fs::remove(caminho);
    return 0;
}
```

| Função | Resultado |
|---|---|
| `open(caminho, modo)` | `own File` ou `null`. Modos `fs::READ`, `fs::WRITE` (cria/trunca), `fs::APPEND`. Use com `file_read`/`file_write`; fecha sozinho no fim do escopo. |
| `read_text(caminho, out)` | Conteúdo inteiro em `out` (limpo antes). `false` se não abre, se a leitura falha ou se não é UTF-8 válido. |
| `write_text(caminho, dados)` / `append_text(caminho, dados)` | Grava tudo (trata escritas parciais). `false` em falha. |
| `exists(caminho)` | `true` se abre para leitura. |
| `remove(caminho)` | Apaga o arquivo. |
| `rename(origem, destino)` | Renomeia substituindo o destino; atômico no mesmo sistema de arquivos. Para gravar com segurança: grave num temporário e depois `rename`. |
| `read_binary(caminho, out)` / `write_binary(caminho, dados)` | Arquivo inteiro como bytes, sem exigir UTF-8. `out` é um `binary::Buffer` (limpo antes). |
| `size(caminho)` | Tamanho em bytes; `-1` se não existe ou é pasta. |
| `is_file(caminho)` / `is_dir(caminho)` | Se o caminho existe e é arquivo ou pasta. |
| `make_dir(caminho)` | Cria a pasta (a de cima precisa existir). `false` se já existe. |
| `remove_dir(caminho)` | Apaga uma pasta vazia. |
| `open_dir(caminho)` | `own Dir` para percorrer com `next(nome)`; sem `.` e `..`, na ordem do sistema (não ordenada). `is_open()` diz se abriu. Fecha sozinho no fim do escopo. |
| `error()` | Código nativo da última falha de IO; leia logo depois da falha. |

```assis
import "std/fs.assis";
import "std/unicode.assis";

fn main() {
    own pasta = fs::open_dir(".");
    let nome = new unicode::String();
    while (pasta.next(nome)) {
        if (fs::is_dir(nome.as_slice())) { print("pasta  ", nome); }
        else { print(fs::size(nome.as_slice()), nome); }
    }
}
```

As funções de pasta e tamanho chamam a biblioteca C do sistema (libc,
libSystem ou KERNEL32). Programas que importam `std/fs` mas não as usam
continuam sem libc no Linux.

Caminho com byte zero é recusado. Linux usa os bytes do caminho como estão;
Windows converte de UTF-8 para UTF-16.
