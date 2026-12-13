"""std/casing: maiúsculas, minúsculas e dobra de caixa do Unicode 17.

O oráculo lê os arquivos UCD fixados (tests/fixtures/unicode-17.0.0)
diretamente, sem usar as tabelas geradas nem o unicodedata do Python (que pode
ser de outra versão). Roda no perfil safe padrão, também com --debug."""
import hashlib
import importlib
import json
import os
import subprocess
import unittest

base = importlib.import_module('test-evolution')
DATA = base.ROOT / 'tests/fixtures/unicode-17.0.0'
PREFIX = 'import "std/casing.assis";\n'


def ucd(name):
    for line in (DATA / name).read_text(encoding='utf-8').splitlines():
        line = line.split('#')[0].strip()
        if line:
            yield [field.strip() for field in line.split(';')]


def oracle():
    upper, lower = {}, {}
    for cp, up, low in ucd('UnicodeData-case.txt'):
        if up:
            upper[int(cp, 16)] = int(up, 16)
        if low:
            lower[int(cp, 16)] = int(low, 16)
    fold, full_fold = {}, {}
    for fields in ucd('CaseFolding.txt'):
        cp = int(fields[0], 16)
        mapping = [int(x, 16) for x in fields[2].split()]
        if fields[1] in 'CS':
            fold[cp] = mapping[0]
        if fields[1] in 'CF':
            full_fold[cp] = mapping
    full_upper, full_lower = {}, {}
    for fields in ucd('SpecialCasing.txt'):
        if len(fields) > 4 and fields[4]:
            continue
        cp = int(fields[0], 16)
        full_lower[cp] = [int(x, 16) for x in fields[1].split()]
        full_upper[cp] = [int(x, 16) for x in fields[3].split()]
    return upper, lower, fold, full_upper, full_lower, full_fold


def literal(text):
    return '"' + text.replace('\\', '\\\\').replace('"', '\\"').replace('$', '\\$') + '"'


class Casing(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted
    rejected = base.Evolution.rejected

    @classmethod
    def setUpClass(cls):
        cls.upper, cls.lower, cls.fold, cls.full_upper, cls.full_lower, cls.full_fold = oracle()

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=180)

    def run_program(self, code, *flags):
        result = self.invoke('run', self.source(PREFIX + code), *flags)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout

    def test_pinned_data_and_reproducible_tables(self):
        provenance = json.loads((DATA / 'PROVENANCE.json').read_text())
        for item in provenance['files']:
            self.assertEqual(hashlib.sha256((DATA / item['path']).read_bytes()).hexdigest(), item['sha256'], item['path'])
        run = subprocess.run([os.sys.executable, base.ROOT / 'tools/generate-case-data.py', '--check'],
                             capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stderr)

    def test_simple_mappings_for_every_code_point(self):
        # The program lists every code point any of the three functions changes.
        out = self.run_program(
            'fn main() {\n'
            '    for (cp in 0..1114112) {\n'
            '        val u = casing::upper_code(cp); val l = casing::lower_code(cp); val f = casing::fold_code(cp);\n'
            '        if (u != cp || l != cp || f != cp) { print(cp, u, l, f); }\n'
            '    }\n'
            '    print(casing::upper_code(-1), casing::lower_code(1114112));\n'
            '}\n')
        lines = out.splitlines()
        self.assertEqual(lines[-1], '-1 1114112')
        got = {}
        for line in lines[:-1]:
            cp, u, l, f = map(int, line.split())
            got[cp] = (u, l, f)
        expected = {}
        for cp in set(self.upper) | set(self.lower) | set(self.fold):
            value = (self.upper.get(cp, cp), self.lower.get(cp, cp), self.fold.get(cp, cp))
            if value != (cp, cp, cp):
                expected[cp] = value
        self.assertEqual(len(got), len(expected))
        self.assertEqual(got, expected)

    def expected_text(self, text, simple, full):
        out = []
        for ch in text:
            cp = ord(ch)
            out.extend(full.get(cp, [simple.get(cp, cp)]))
        return ''.join(map(chr, out))

    def test_full_conversions_of_all_cased_characters(self):
        # Every mapped character, each followed by a space (so no Σ closes a
        # word), against the UCD oracle with the full mappings.
        cps = sorted(set(self.upper) | set(self.lower) | set(self.fold) | set(self.full_upper) | set(self.full_fold))
        chunks = [cps[i:i + 700] for i in range(0, len(cps), 700)]
        for chunk in chunks:
            text = ''.join(chr(cp) + ' ' for cp in chunk) + 'abc XYZ 123 é'
            out = self.run_program(
                'fn main() {\n'
                f'    val s = {literal(text)};\n'
                '    own u = casing::to_upper(s); own l = casing::to_lower(s); own f = casing::fold(s);\n'
                '    print(u); print(l); print(f);\n'
                '}\n')
            upper, lower, folded = out.split('\n')[:3]
            self.assertEqual(upper, self.expected_text(text, self.upper, self.full_upper))
            self.assertEqual(lower, self.expected_text(text, self.lower, self.full_lower))
            self.assertEqual(folded, self.expected_text(text, self.fold, self.full_fold))

    def test_examples_sigma_and_comparisons(self):
        code = ('fn main() {\n'
                '    own a = casing::to_upper("Olá, straße ﬁ ǆ ação ὀδυσσεύς 🙂");\n'
                '    own b = casing::to_lower("OLÁ, İSTANBUL ΟΔΥΣΣΕΥΣ ΣΑ Σ ΑΣ. Ǆ");\n'
                '    own c = casing::fold("Straße ΣΊΣΥΦΟΣ");\n'
                '    print(a); print(b); print(c);\n'
                '    print(casing::equals_ignore_case("STRASSE", "straße"), casing::equals_ignore_case("Ação", "AÇÃO"),'
                ' casing::equals_ignore_case("a", "b"), casing::equals_ignore_case("", ""));\n'
                '    print(casing::compare_ignore_case("abc", "ABD"), casing::compare_ignore_case("Zeta", "zeta"),'
                ' casing::compare_ignore_case("b", "A"));\n'
                '    print(casing::has_case(65), casing::has_case(48), casing::has_case(0x1F600));\n'
                '    own s = new String(); s += "Ünïcödé"; own t = casing::to_upper(s);\n'
                '    print(t, len(s), len(t));\n'
                '}\n')
        expected = ('OLÁ, STRASSE FI Ǆ AÇÃO ὈΔΥΣΣΕΎΣ 🙂\n'
                    'olá, i̇stanbul οδυσσευς σα σ ας. ǆ\n'
                    'strasse σίσυφοσ\n'
                    'true true false true\n'
                    '-1 0 1\n'
                    'true false false\n'
                    'ÜNÏCÖDÉ 11 11\n')
        self.assertEqual(self.run_program(code), expected)
        self.assertEqual(self.run_program(code, '--debug'), expected)
        self.assertEqual(self.run_program(code, '--no-opt'), expected)

    def test_large_text_and_invalid_utf8(self):
        out = self.run_program(
            'fn main() {\n'
            '    own s = new String();\n'
            '    for (i in 0..20000) { s += "Ação Ωmega straße "; }\n'
            '    own u = casing::to_upper(s); own l = casing::to_lower(u);\n'
            '    print(len(s), len(u), len(l), casing::equals_ignore_case(s, u));\n'
            '}\n')
        self.assertEqual(out, f'{20000 * 22} {20000 * 22} {20000 * 22} true\n')
        bad = self.source(PREFIX + 'import "std/binary.assis";\nfn main() {\n'
                          '    own b = new binary::Buffer(); b.push(byte(255));\n'
                          '    own u = casing::to_upper(b.as_slice());\n}\n', 'bad.assis')
        result = self.invoke('run', bad)
        self.assertEqual(result.returncode, 70, result.stderr)


if __name__ == '__main__':
    program = unittest.main(exit=False, verbosity=2)
    print(f'ASSIS casing: {base.INVOCATIONS} invocações; {base.COMPILER}')
    raise SystemExit(not program.result.wasSuccessful())
