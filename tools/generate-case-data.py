"""Generate the Unicode 17 case tables of stdlib/casing.assis from the pinned UCD.

Sources (tests/fixtures/unicode-17.0.0, hashes in PROVENANCE.json):
- UnicodeData-case.txt: the simple upper/lower mappings extracted from
  UnicodeData.txt (`--extract UnicodeData.txt` rebuilds it);
- SpecialCasing.txt: unconditional full mappings (ß -> SS, İ -> i̇, ...);
- CaseFolding.txt: status C+S (simple folding) and F (full folding).
"""
import argparse
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'tests/fixtures/unicode-17.0.0'
TARGET = ROOT / 'stdlib/casing.assis'
BEGIN = '// BEGIN GENERATED UNICODE 17.0.0 CASE DATA; tools/generate-case-data.py'
END = '// END GENERATED UNICODE CASE DATA'


def lines(name):
    for line in (DATA / name).read_text(encoding='utf-8').splitlines():
        line = line.split('#')[0].strip()
        if line:
            yield [field.strip() for field in line.split(';')]


def codes(field):
    return [int(part, 16) for part in field.split()]


def tables():
    upper, lower = {}, {}
    for cp, up, low in lines('UnicodeData-case.txt'):
        if up:
            upper[int(cp, 16)] = int(up, 16)
        if low:
            lower[int(cp, 16)] = int(low, 16)
    fold, full_fold = {}, {}
    for fields in lines('CaseFolding.txt'):
        cp, status, mapping = int(fields[0], 16), fields[1], codes(fields[2])
        if status in ('C', 'S'):
            fold[cp] = mapping[0]
        elif status == 'F':
            full_fold[cp] = mapping
    special_upper, special_lower = {}, {}
    for fields in lines('SpecialCasing.txt'):
        if len(fields) > 4 and fields[4]:
            continue  # conditional (final sigma, locale): handled in code or skipped
        cp = int(fields[0], 16)
        low, up = codes(fields[1]), codes(fields[3])
        if low != [lower.get(cp, cp)]:
            special_lower[cp] = low
        if up != [upper.get(cp, cp)]:
            special_upper[cp] = up
    return upper, lower, fold, special_upper, special_lower, full_fold


def ranges(mapping):
    """Disjoint runs (start, end, delta, stride). Stride 2 covers the
    alternating upper/lower pairs; the skipped code points keep identity."""
    items = sorted(mapping.items())
    out, i = [], 0
    while i < len(items):
        cp, target = items[i]
        delta = target - cp
        j = i
        while j + 1 < len(items) and items[j + 1][0] == items[j][0] + 1 and items[j + 1][1] - items[j + 1][0] == delta:
            j += 1
        k = i
        while (k + 1 < len(items) and items[k + 1][0] == items[k][0] + 2 and items[k + 1][1] - items[k + 1][0] == delta
               and items[k][0] + 1 not in mapping):
            k += 1
        if k > j:
            out.append((cp, items[k][0], delta, 2))
            i = k + 1
        else:
            out.append((cp, items[j][0], delta, 1))
            i = j + 1
    return out


def leaf(start, end, delta, stride, indent):
    sign = f'+{delta}' if delta >= 0 else str(delta)
    if stride == 1 or start == end:
        return f'{indent}if(cp<={end}){{return cp{sign};}}\n'
    return f'{indent}if(cp<={end}){{if(((cp-{start})&1)==0){{return cp{sign};}}return cp;}}\n'


def tree(items, indent):
    if not items:
        return indent + 'return cp;\n'
    middle = len(items) // 2
    start, end, delta, stride = items[middle]
    return (f'{indent}if(cp<{start}){{\n' + tree(items[:middle], indent + '    ') + f'{indent}}}\n' +
            leaf(start, end, delta, stride, indent) + tree(items[middle + 1:], indent))


def packed(sequence):
    assert 1 <= len(sequence) <= 3
    value = 0
    for shift, cp in enumerate(sequence):
        assert 0 < cp < 1 << 21
        value |= cp << (21 * shift)
    return value


def exact_tree(items, indent):
    if not items:
        return indent + 'return 0;\n'
    middle = len(items) // 2
    cp, value = items[middle]
    return (f'{indent}if(cp<{cp}){{\n' + exact_tree(items[:middle], indent + '    ') + f'{indent}}}\n' +
            f'{indent}if(cp=={cp}){{return {value};}}\n' + exact_tree(items[middle + 1:], indent))


def simple_function(name, mapping, doc):
    rs = ranges(mapping)
    return (f'/// {doc}\npublic pure fn {name}(cp:int):int{{\n    if(cp<0 || cp>1114111){{return cp;}}\n' +
            tree(rs, '    ') + '}\n'), len(rs)


def special_function(name, mapping):
    items = sorted((cp, packed(seq)) for cp, seq in mapping.items())
    return (f'pure fn {name}(cp:int):int{{\n' + exact_tree(items, '    ') + '}\n'), len(items)


def generate():
    provenance = json.loads((DATA / 'PROVENANCE.json').read_text())
    for item in provenance['files']:
        assert hashlib.sha256((DATA / item['path']).read_bytes()).hexdigest() == item['sha256'], item['path']
    upper, lower, fold, special_upper, special_lower, full_fold = tables()
    parts, counts = [], []
    for name, mapping, doc in [
            ('upper_code', upper, 'Maiúscula simples (1 para 1) de um code point; sem mapeamento, devolve cp.'),
            ('lower_code', lower, 'Minúscula simples (1 para 1) de um code point; sem mapeamento, devolve cp.'),
            ('fold_code', fold, 'Dobra de caixa simples (CaseFolding C+S), para comparar sem caixa.')]:
        text, count = simple_function(name, mapping, doc)
        parts.append(text)
        counts.append(count)
    for name, mapping in [('special_upper', special_upper), ('special_lower', special_lower),
                          ('special_fold', full_fold)]:
        text, count = special_function(name, mapping)
        parts.append(text)
        counts.append(count)
    content = (BEGIN + '\n// Unicode License V3: docs/licenses/UNICODE-LICENSE.txt.\n'
               '// special_*: 0 ou até 3 code points de 21 bits (o primeiro nos bits baixos).\n' +
               ''.join(parts) + END)
    text = TARGET.read_text(encoding='utf-8')
    begin = text.index(BEGIN)
    end = text.index(END) + len(END)
    return text[:begin] + content + text[end:], counts


def extract(source):
    out = ['# Extract of UnicodeData-17.0.0.txt: code point; Simple_Uppercase_Mapping; Simple_Lowercase_Mapping',
           '# Only lines with a mapping. Rule: tools/generate-case-data.py --extract UnicodeData.txt']
    for line in Path(source).read_text(encoding='utf-8').splitlines():
        fields = line.split(';')
        if fields[12] or fields[13]:
            out.append(f'{fields[0]};{fields[12]};{fields[13]}')
    (DATA / 'UnicodeData-case.txt').write_text('\n'.join(out) + '\n', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--extract', metavar='UnicodeData.txt')
    args = parser.parse_args()
    if args.extract:
        extract(args.extract)
    content, counts = generate()
    if args.check:
        assert TARGET.read_text(encoding='utf-8') == content, 'Regenerate case data: python3 tools/generate-case-data.py'
    else:
        TARGET.write_text(content, encoding='utf-8', newline='\n')
    print('Unicode 17.0.0 case data: ranges upper/lower/fold = %d/%d/%d; special upper/lower/fold = %d/%d/%d' % tuple(counts))
