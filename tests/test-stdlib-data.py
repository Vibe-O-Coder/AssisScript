"""std/json (Document, Writer) e std/table (CSV) em código safe, conferidos
contra os módulos json e csv do Python com documentos gerados."""
import csv
import importlib
import io
import json
import math
import os
import random
import subprocess
import unittest

base = importlib.import_module('test-evolution')

READ_STDIN = ('own buffer: *byte = alloc<byte>(1048576); own chunk: *byte = alloc<byte>(65536); let n = 0;'
              ' while (true) { val got = read_bytes(chunk, 65536); if (got <= 0 || n + got > 1048576) { break; }'
              ' for (i in 0..got) { buffer[n + i] = chunk[i]; } n += got; }\n')


class StdlibData(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=60)

    def build(self, name, code):
        file = self.source(code, name + '.assis')
        program = self.temp / (name + '.exe' if os.name == 'nt' else name)
        built = self.invoke('build', file, '-o', program)
        self.assertEqual(built.returncode, 0, built.stderr)
        for target in ('windows-x64', 'linux-arm64', 'macos-arm64'):
            cross = self.invoke('build', file, '--target', target, '-o', self.temp / f'{name}-{target}')
            self.assertEqual(cross.returncode, 0, (target, cross.stderr))
        return program

    def run_program(self, program, data):
        result = subprocess.run([str(program)], input=data, capture_output=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout.decode('utf-8')

    # Copia a árvore lida por json::parse para um json::Writer: se a saída,
    # lida pelo Python, é igual ao valor original, leitura e escrita estão certas.
    ECHO = '''import "std/json.assis";
import "std/unicode.assis";
safe fn copy(borrow doc: json::Document, node: int, borrow mut w: json::Writer): void {
    val k = doc.kind(node);
    if (k == json::OBJECT) {
        w.begin_object(); let s = new unicode::String(); let e = doc.first(node);
        while (e >= 0) { doc.key(e, s); w.key(s.as_slice()); copy(doc, doc.value(e), w); e = doc.next(e); }
        w.end_object();
    } else if (k == json::ARRAY) {
        w.begin_array(); for (i in 0..doc.size(node)) { copy(doc, doc.at(node, i), w); } w.end_array();
    } else if (k == json::STRING) {
        let s = new unicode::String(); doc.string(node, s); w.string(s.as_slice());
    } else if (k == json::NUMBER) {
        val raw = doc.raw(node); let real = false;
        for (i in 0..len(raw)) { if (raw[i] == '.' || raw[i] == 'e' || raw[i] == 'E') { real = true; } }
        if (real) { w.number(doc.number_or(node, 0.0)); } else { w.integer(doc.int_or(node, 0)); }
    } else if (k == json::BOOL) { w.boolean(doc.bool_or(node, false)); }
    else { w.null_value(); }
}
fn main() {
''' + READ_STDIN + '''
    own doc = json::parse(slice_of(buffer, 0, n));
    if (!doc.ok()) { print("erro", doc.error_at()); return; }
    own w = new json::Writer();
    copy(doc, doc.root(), w);
    print(w.ok(), w.output());
}
'''

    def random_value(self, rng, depth=0):
        choice = rng.randrange(9 if depth < 4 else 5)
        if choice == 0: return None
        if choice == 1: return rng.random() < 0.5
        if choice == 2: return rng.randint(-10**15, 10**15)
        if choice == 3:
            x = rng.choice([rng.random() * 10 ** rng.randint(-30, 30), -rng.random(), 0.5, 1e-7, 123.0])
            return x
        if choice == 4:
            alphabet = 'aZ09 ç日😀"\\/\n\t\r\x00\x1f\u2028'
            return ''.join(rng.choice(alphabet) for _ in range(rng.randrange(8)))
        if choice in (5, 6):
            return [self.random_value(rng, depth + 1) for _ in range(rng.randrange(5))]
        return {self.random_value(rng, 4) if False else ''.join(rng.choice('abcç"\\') for _ in range(rng.randrange(4))):
                self.random_value(rng, depth + 1) for _ in range(rng.randrange(5))}

    def test_json_document_round_trip(self):
        program = self.build('json-echo', self.ECHO)
        rng = random.Random(2026)
        values = [self.random_value(rng) for _ in range(150)] + [{}, [], '', 0, -0.0, 1e300, 5e-324, {'a': {'b': {'c': [1, [2, [3]]]}}}]
        for value in values:
            for ascii_mode in (False, True):
                data = json.dumps(value, ensure_ascii=ascii_mode, indent=rng.choice([None, 1])).encode()
                with self.subTest(data=data[:80]):
                    out = self.run_program(program, data)
                    self.assertTrue(out.startswith('true '), out)
                    # Números grandes podem sair sem ponto (6398086845591000000, como no
                    # JavaScript); o valor numérico é o mesmo.
                    self.assertEqual(json.loads(out[5:], parse_int=float), value)

    def test_json_document_rejects_invalid(self):
        program = self.build('json-echo', self.ECHO)
        invalid = [b'', b'+1', b'01', b'1.', b'--1', b'NaN', b'[1,]', b'{"a":1,}', b'{1:2}', b'{"a" 1}', b'true false',
                   b'"\x00"', b'"\\uD800"', b'"\xc0\x80"', b'[', b'{"a":[}', b'[1 2]', b'"abc']
        for data in invalid:
            with self.subTest(data=data):
                self.assertTrue(self.run_program(program, data).startswith('erro '))
        # A leitura não é recursiva: 1000 níveis funcionam em qualquer pilha
        # (inclusive a de 1 MiB do Windows); 1001 é erro, não estouro.
        deep = self.build('json-deep', 'import "std/json.assis";\nfn main() {\n' + READ_STDIN +
                          ' own d = json::parse(slice_of(buffer, 0, n)); let node = d.root(); let levels = 0;'
                          ' while (d.kind(node) == json::OBJECT) { node = d.get(node, "a"); levels++; }'
                          ' print(d.ok(), d.error_at(), levels, d.int_or(node, -1)); }')
        self.assertEqual(self.run_program(deep, b'{"a":' * 1000 + b'7' + b'}' * 1000), 'true -1 1000 7\n')
        self.assertEqual(self.run_program(deep, b'{"a":' * 1001 + b'7' + b'}' * 1001), 'false 5000 0 -1\n')
        self.assertTrue(self.run_program(program, b'[' * 100000).startswith('erro '))

    def test_json_access_and_writer_order(self):
        self.accepted('import "std/json.assis";\nimport "std/unicode.assis";\n'
                      'fn main() { own d = json::parse("{\\"a\\": {\\"b\\": [10, 2.5, \\"x\\"]}, \\"a\\": {\\"b\\": [7]}, \\"k\\\\u00e7\\": true}");'
                      ' val b = d.get(d.get(d.root(), "a"), "b"); print(d.ok(), d.size(b), d.int_or(d.at(b, 0), -1), d.int_or(d.at(b, 9), -1));'
                      ' print(d.kind(d.get(d.root(), "kç")), d.bool_or(d.get(d.root(), "kç"), false), d.get(d.get(d.root(), "zz"), "b"), d.kind(-1));'
                      ' let s = new unicode::String(); print(d.key_at(d.root(), 2, s), s); print(d.string(b, s), d.number_or(d.at(b, 0), 0.0) == 7.0);'
                      ' own w = new json::Writer(); w.integer(1); w.integer(2); print(w.ok());'
                      ' own v = new json::Writer(); v.begin_object(); v.string("x"); print(v.ok());'
                      ' own u = new json::Writer(); u.begin_array(); u.end_object(); print(u.ok());'
                      ' own t = new json::Writer(); t.begin_array(); print(t.ok()); t.end_array(); print(t.ok(), t.output()); }',
                      'true 1 7 -1\n5 true -1 0\ntrue kç\nfalse true\nfalse\nfalse\nfalse\nfalse\ntrue []\n')

    TABLE = '''import "std/table.assis";
import "std/unicode.assis";
fn main() {
''' + READ_STDIN + '''
    own t = table::parse_csv(slice_of(buffer, 0, n), ',');
    if (!t.ok()) { print("erro", t.error_at()); return; }
    own w = new table::CsvWriter(',');
    for (r in 0..t.rows()) { for (c in 0..t.columns(r)) { w.field(t.field(r, c)); } w.end_row(); }
    print(w.ok(), t.rows());
    write(w.output());
}
'''

    def test_table_csv_matches_python(self):
        program = self.build('table-echo', self.TABLE)
        rng = random.Random(77)
        alphabet = ['a', 'Zé', '日本', '😀', ',', '"', '\n', '\r\n', ' ', '', '0']
        for _ in range(120):
            rows = [[''.join(rng.choice(alphabet) for _ in range(rng.randrange(4))) for _ in range(rng.randrange(1, 5))]
                    for _ in range(rng.randrange(1, 6))]
            buffer = io.StringIO()
            csv.writer(buffer, lineterminator=rng.choice(['\n', '\r\n']), quoting=rng.choice([csv.QUOTE_MINIMAL, csv.QUOTE_ALL])).writerows(rows)
            data = buffer.getvalue().encode()
            with self.subTest(data=data[:80]):
                out = self.run_program(program, data)
                header, body = out.split('\n', 1)
                expected = list(csv.reader(io.StringIO(data.decode(), newline='')))
                self.assertEqual(header, f'true {len(expected)}')
                self.assertEqual(list(csv.reader(io.StringIO(body, newline=''))), expected)
        for data, position in ((b'a,b"c', 3), (b'"abc', 4), (b'a\rb', 1), (b'"a"b', 3)):
            with self.subTest(data=data):
                self.assertEqual(self.run_program(program, data), f'erro {position}\n')
        self.assertEqual(self.run_program(program, b''), 'true 0\n')

    def test_table_access(self):
        self.accepted('import "std/table.assis";\n'
                      'fn main() { own t = table::parse_csv("nome\\tidade\\nAna\\t31\\n\\nBia", \'\\t\');'
                      ' print(t.ok(), t.rows(), t.columns(0), t.columns(2), len(t.field(2, 0)), t.field(3, 0), t.column_of("idade"), t.column_of("x"));'
                      ' print(len(t.field(1, 5)), len(t.field(-1, 0)), t.columns(9));'
                      ' own bad = table::parse_csv("a", \'"\'); print(bad.ok(), bad.error_at(), bad.rows()); }',
                      'true 4 2 1 0 Bia 1 -1\n0 0 0\nfalse 0 0\n')


if __name__ == '__main__':
    unittest.main(verbosity=2)
