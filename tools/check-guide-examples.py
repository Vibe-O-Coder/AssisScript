#!/usr/bin/env python3
"""Compile every AssisScript example in the guide and in the editor help.

Sources checked:
  * every ```assis block in docs/guia/*.md
  * every ```assis block in vscode-assisscript/walkthrough/*.md
  * every "example" in vscode-assisscript/src/guide.json
  * every snippet in vscode-assisscript/snippets/assis.json, with each
    placeholder replaced by its default text (fragments listed in
    SNIPPET_FRAGMENTS are skipped because they are not complete code)

How a block is compiled depends on what it contains:
  * it declares `fn main`        -> checked as a whole program
  * it declares something at top level (fn, struct, class, enum, const,
    namespace, import...)        -> an empty `safe fn main` is appended
  * otherwise                    -> wrapped inside `safe fn main(): int { ... return 0; }`

Markers in Markdown, on the line right before the opening fence:
  <!-- check: skip -->           do not compile this block (pseudo-code)
  <!-- check: fail -->           the block must be REJECTED by the compiler
  <!-- check: file=name.assis --> write the block to that file name; later
                                 blocks of the same page can import it
In guide.json, an entry may set "check": "skip" | "fail".

When the language syntax changes, run this script: every example that no
longer compiles is listed with its page and line, so the guide and the editor
help can be updated together.

Usage: python tools/check-guide-examples.py [--compiler bin/assis] [-v]
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FENCE = re.compile(r"^```assis\s*$")
MARKER = re.compile(r"<!--\s*check:\s*([^>]*?)\s*-->")
SNIPPET_FRAGMENTS = {
    # Need surrounding declarations (a class, a variable, a function) to make sense.
    "Chamada genérica", "Empréstimo", "Empréstimo mutável", "Fatia gerenciada",
    "Método que lê", "Método que altera", "Subclasse", "Match", "Função como valor",
    "Condicional", "Condicional com else", "Laço while", "Laço for", "Percorrer lista",
    "Comentário de documentação", "Módulo público", "Pacote", "Importar", "Fronteira unsafe",
    "Bloco", "Função que altera um recurso", "Função que lê um recurso",
    "Match valores", "If valor",
}
# Imports a snippet expects the file to already have.
SNIPPET_PRELUDE = {"Result": 'import "std/errors.assis";\n'}
PLACEHOLDER = re.compile(r"\$\{\d+:((?:[^{}]|\{[^{}]*\})*)\}|\$\{\d+\}|\$\d+")
TOP_LEVEL = re.compile(r"^(?:public\s+|final\s+|pure\s+|safe\s+|unsafe\s+|value\s+)*(?:fn|struct|class|enum|const|namespace|import|extern|platform|trait)\b", re.M)


def program_for(code: str) -> str:
    if re.search(r"\bfn\s+main\s*\(", code):
        return code
    if TOP_LEVEL.search(code):
        return code.rstrip() + "\n\nfn main() { }\n"
    body = "\n".join("    " + line for line in code.splitlines())
    return "fn main() {\n" + body + "\n}\n"


def expand_snippet(body) -> str:
    text = "\n".join(body) if isinstance(body, list) else body
    previous = None
    while previous != text:
        previous = text
        text = PLACEHOLDER.sub(lambda m: m.group(1) or "", text)
    return text + "\n"


def markdown_blocks(path: Path):
    lines = path.read_text(encoding="utf-8").splitlines()
    i = 0
    while i < len(lines):
        if FENCE.match(lines[i]):
            marker = MARKER.search(lines[i - 1]) if i else None
            start = i + 1
            j = start
            while j < len(lines) and not lines[j].startswith("```"):
                j += 1
            yield start + 1, "\n".join(lines[start:j]) + "\n", (marker.group(1) if marker else "")
            i = j
        i += 1


def compile_check(compiler: str, folder: Path, name: str, code: str):
    file = folder / name
    file.write_text(program_for(code), encoding="utf-8")
    result = subprocess.run([compiler, "check", str(file)], cwd=folder, capture_output=True, text=True, timeout=60)
    return result.returncode == 0, (result.stderr or result.stdout).strip()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    default = ROOT / "bin" / ("assis.exe" if os.name == "nt" else "assis")
    parser.add_argument("--compiler", default=str(default))
    parser.add_argument("-v", "--verbose", action="store_true")
    args = parser.parse_args()
    if os.sep in args.compiler or "/" in args.compiler:
        args.compiler = str(Path(args.compiler).resolve())

    failures, total = [], 0
    pages = sorted((ROOT / "docs" / "guia").glob("*.md")) + sorted((ROOT / "vscode-assisscript" / "walkthrough").glob("*.md"))
    for page in pages:
        with tempfile.TemporaryDirectory(prefix="assis-guide-") as tmp:
            folder = Path(tmp)
            for index, (line, code, marker) in enumerate(markdown_blocks(page)):
                if marker == "skip":
                    continue
                total += 1
                name = marker[5:].strip() if marker.startswith("file=") else f"exemplo_{index}.assis"
                if marker.startswith("file="):
                    (folder / name).write_text(code, encoding="utf-8")
                    ok, message = True, ""
                else:
                    ok, message = compile_check(args.compiler, folder, name, code)
                expect_fail = marker == "fail"
                if ok == expect_fail:
                    why = "deveria ser recusado e compilou" if expect_fail else message
                    failures.append(f"{page.relative_to(ROOT)}:{line}: {why}")
                elif args.verbose:
                    print(f"ok  {page.relative_to(ROOT)}:{line}")

    guide = json.loads((ROOT / "vscode-assisscript" / "src" / "guide.json").read_text(encoding="utf-8"))
    with tempfile.TemporaryDirectory(prefix="assis-guide-") as tmp:
        for word, entry in guide["entries"].items():
            if not entry.get("example") or entry.get("check") == "skip":
                continue
            total += 1
            ok, message = compile_check(args.compiler, Path(tmp), "hover.assis", entry["example"])
            expect_fail = entry.get("check") == "fail"
            if ok == expect_fail:
                failures.append(f"guide.json[{word}]: " + ("deveria ser recusado e compilou" if expect_fail else message))
            elif args.verbose:
                print(f"ok  guide.json[{word}]")

    snippets = json.loads((ROOT / "vscode-assisscript" / "snippets" / "assis.json").read_text(encoding="utf-8"))
    with tempfile.TemporaryDirectory(prefix="assis-guide-") as tmp:
        for name, snippet in snippets.items():
            if name in SNIPPET_FRAGMENTS:
                continue
            total += 1
            ok, message = compile_check(args.compiler, Path(tmp), "snippet.assis", SNIPPET_PRELUDE.get(name, "") + expand_snippet(snippet["body"]))
            if not ok:
                failures.append(f"snippets/assis.json[{name}]: {message}")
            elif args.verbose:
                print(f"ok  snippet {name}")

    for failure in failures:
        print("FALHA " + failure, file=sys.stderr)
    print(f"{total - len(failures)}/{total} exemplos conferidos com o compilador.")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
