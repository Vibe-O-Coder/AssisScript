#!/usr/bin/env python3
"""Sincroniza as cópias de HTDL, FluxStyle, SansSCript e do motor do AssisBrowser na stdlib.

Desde a etapa 3 do roteiro, cada linguagem tem um repositório oficial e o
AssisScript só distribui uma cópia em stdlib/. Desde a etapa 4, o motor de
página do navegador (page*, frame*, viewer, reader, window, flowpage,
motionpage) vive no AssisBrowser. Este script compara (ou copia)
``std/<módulo>.assis`` de cada checkout para ``stdlib/<módulo>.assis``.

Uso:
    python3 tools/sync-ecosystem.py            # mostra o que difere, sem alterar nada
    python3 tools/sync-ecosystem.py --apply    # copia para stdlib/
    python3 tools/sync-ecosystem.py --check    # sai com 1 se alguma cópia difere

Cada checkout é procurado na variável de ambiente indicada e, sem ela, numa
pasta irmã deste repositório com o nome do repositório no GitHub.
"""
import argparse
import difflib
import os
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent
BROWSER = ('ASSISBROWSER_ROOT', 'AssisBrowser')
# módulo: (variável, pasta irmã / repositório no GitHub)
SOURCES = {
    'htdl': ('HTDL_ROOT', 'Hypertext-Div-Language-HTDL-'),
    'fluxstyle': ('FLUXSTYLE_ROOT', 'FluxStyle-FS-'),
    'sanscript': ('SANSSCRIPT_ROOT', 'SansSCript-SSC-'),
}
# Motor de página do navegador: fonte oficial em AssisBrowser/std/.
for _module in ('flowpage', 'framehost', 'framereader', 'frameworker', 'localresources', 'motionpage', 'page',
                'pageclipboard', 'pagecompiler', 'pageedit', 'pageframe', 'pagehost', 'pageime', 'pagepresent',
                'pagereader', 'pageresources', 'pagevm', 'pagewire', 'pageworker', 'reader', 'viewer', 'window'):
    SOURCES[_module] = BROWSER


def checkout(variable, sibling):
    for candidate in [os.environ.get(variable), ROOT.parent / sibling]:
        if candidate and Path(candidate).is_dir():
            return Path(candidate)
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--apply', action='store_true', help='copiar para stdlib/')
    mode.add_argument('--check', action='store_true', help='falhar se alguma cópia diferir')
    args = parser.parse_args()
    missing, differs = [], []
    for module, (variable, sibling) in SOURCES.items():
        repo = checkout(variable, sibling)
        source = repo / 'std' / f'{module}.assis' if repo else None
        if not source or not source.is_file():
            missing.append(f'{module}: defina {variable} ou clone https://github.com/Vibe-O-Coder/{sibling} em {ROOT.parent / sibling}')
            continue
        target = ROOT / 'stdlib' / f'{module}.assis'
        new, old = source.read_bytes(), target.read_bytes()
        if new == old:
            print(f'{module}: igual')
            continue
        differs.append(module)
        if args.apply:
            target.write_bytes(new)
            print(f'{module}: copiado de {source}')
        else:
            print(f'{module}: difere de {source}')
            if not args.check:
                sys.stdout.writelines(difflib.unified_diff(
                    old.decode('utf-8').splitlines(True), new.decode('utf-8').splitlines(True),
                    f'stdlib/{module}.assis', str(source)))
    for line in missing:
        print('ausente:', line, file=sys.stderr)
    if missing:
        return 2
    return 1 if args.check and differs else 0


if __name__ == '__main__':
    sys.exit(main())
