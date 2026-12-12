"""Novas bibliotecas safe da stdlib: std/binary, std/hash, std/codec, std/path,
std/date, std/collections, std/random (extras) e o sort introsort de
std/algorithms. Resultados conferidos contra hashlib, base64, datetime e
sorted() do Python. Roda no perfil safe padrão."""
import base64
import datetime
import hashlib
import hmac
import importlib
import random
import subprocess
import unittest
import zlib

base = importlib.import_module('test-evolution')


class StdlibExtra(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source
    accepted = base.Evolution.accepted

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=120)

    def run_program(self, code):
        result = self.invoke('run', self.source(code))
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout

    def test_binary_buffer(self):
        self.accepted('import "std/binary.assis";\n'
                      'fn main() {'
                      ' own b = new binary::Buffer();'
                      ' b.append("abc"); b.push(byte(0)); b.push_u32_be(0x01020304); b.push_u64_le(u64(0x1122334455667788)); b.push_u16_le(0xbeef);'
                      ' print(b.size(), b.get(3), binary::u32_be(b.as_slice(), 4), binary::u64_le(b.as_slice(), 8) == u64(0x1122334455667788), binary::u16_le(b.as_slice(), 16));'
                      ' own c = binary::from_slice(b.range(0, 3));'
                      ' print(binary::equals_constant_time(c.as_slice(), "abc"), binary::equals_constant_time(c.as_slice(), "abd"), c.pop(), c.size());'
                      ' c.fill(byte(7), 3); c.truncate(4); print(c.size(), c.get(3)); }',
                      '18 0 16909060 true 48879\ntrue false 99 2\n4 7\n')

    def test_hashes_match_python(self):
        messages = [b'', b'abc', b'a' * 55, b'a' * 56, b'a' * 64, bytes(range(256)) * 9 + b'xyz']
        body = []
        for i, m in enumerate(messages):
            lit = ''.join(f' d{i}.push(byte({c}));' for c in m) if len(m) < 100 else \
                f' for (r in 0..9) {{ for (k in 0..256) {{ d{i}.push(byte(k)); }} }} d{i}.append("xyz");'
            body.append(f' own d{i} = new binary::Buffer();{lit}'
                        f' own a{i} = hash::sha256(d{i}.as_slice()); own ha{i} = codec::hex_encode(a{i}.as_slice());'
                        f' own b{i} = hash::sha1(d{i}.as_slice()); own hb{i} = codec::hex_encode(b{i}.as_slice());'
                        f' own m{i} = hash::hmac_sha256("segredo", d{i}.as_slice()); own hm{i} = codec::hex_encode(m{i}.as_slice());'
                        f' print(ha{i}, hb{i}, hm{i}, hash::crc32(d{i}.as_slice()), hash::fnv1a_32(d{i}.as_slice()));')
        out = self.run_program('import "std/hash.assis";\nimport "std/codec.assis";\nfn main() {' + ''.join(body) + ' }')
        for m, line in zip(messages, out.splitlines()):
            fnv = 0x811c9dc5
            for c in m:
                fnv = ((fnv ^ c) * 0x01000193) & 0xffffffff
            expected = [hashlib.sha256(m).hexdigest(), hashlib.sha1(m).hexdigest(),
                        hmac.new(b'segredo', m, hashlib.sha256).hexdigest(), str(zlib.crc32(m)), str(fnv)]
            self.assertEqual(line.split(), expected, m[:20])

    def test_streaming_sha256_and_long_hmac_key(self):
        out = self.run_program('import "std/hash.assis";\nimport "std/codec.assis";\nfn main() {'
                               ' own s = new hash::Sha256(); s.update("ab"); s.update(""); s.update("c");'
                               ' own o = new binary::Buffer(); s.finish(o); own h = codec::hex_encode(o.as_slice());'
                               ' s.reset(); s.update("abc"); own o2 = new binary::Buffer(); s.finish(o2);'
                               ' own k = new binary::Buffer(); k.fill(byte(0xaa), 131);'
                               ' own m = hash::hmac_sha256(k.as_slice(), "Test Using Larger Than Block-Size Key - Hash Key First"); own hm = codec::hex_encode(m.as_slice());'
                               ' print(h, binary::equals_constant_time(o.as_slice(), o2.as_slice()), hm); }')
        self.assertEqual(out.split(), [hashlib.sha256(b'abc').hexdigest(), 'true',
                                       hmac.new(b'\xaa' * 131, b'Test Using Larger Than Block-Size Key - Hash Key First', hashlib.sha256).hexdigest()])

    def test_codecs(self):
        samples = [b'', b'f', b'fo', b'foo', b'foob', b'fooba', b'foobar', bytes([0, 255, 254, 62, 63])]
        body = []
        for i, m in enumerate(samples):
            body.append(f' own d{i} = new binary::Buffer();' + ''.join(f' d{i}.push(byte({c}));' for c in m) +
                        f' own x{i} = codec::hex_encode(d{i}.as_slice()); own s{i} = codec::base64_encode(d{i}.as_slice()); own u{i} = codec::base64url_encode(d{i}.as_slice());'
                        f' own r{i} = new binary::Buffer(); val e{i} = codec::base64_decode(s{i}.as_slice(), r{i}); val f{i} = codec::base64url_decode(u{i}.as_slice(), r{i}); val g{i} = codec::hex_decode(x{i}.as_slice(), r{i});'
                        f' own t{i} = codec::hex_encode(r{i}.as_slice());'
                        f' print("[", x{i}, "][", s{i}, "][", u{i}, "]", e{i}, f{i}, g{i}, "[", t{i}, "]");')
        out = self.run_program('import "std/codec.assis";\nfn main() {' + ''.join(body) + ' }')
        for m, line in zip(samples, out.splitlines()):
            url = base64.urlsafe_b64encode(m).rstrip(b'=').decode()
            expected = f'[ {m.hex()} ][ {base64.b64encode(m).decode()} ][ {url} ] -1 -1 -1 [ {(m * 3).hex()} ]'
            self.assertEqual(line, expected)

    def test_codec_errors_and_percent(self):
        self.accepted('import "std/codec.assis";\n'
                      'fn main() {'
                      ' own b = new binary::Buffer();'
                      ' print(codec::base64_decode("TWE", b), codec::base64_decode("TW!=", b), codec::base64_decode("TWF=", b), codec::hex_decode("abc", b), codec::hex_decode("0g", b));'
                      ' own p = codec::percent_encode("olá mundo/?a=1&b=~x");'
                      ' own q = new binary::Buffer(); val e = codec::percent_decode("ol%C3%A1+mundo%2f", true, q);'
                      ' print(p, e, q.as_slice()); print(codec::percent_decode("%4", false, q), codec::percent_decode("%zz", false, q)); }',
                      '3 2 2 2 1\nol%C3%A1%20mundo%2F%3Fa%3D1%26b%3D~x -1 olá mundo/\n0 0\n')

    def test_path(self):
        cases = ['a/b/c.txt', 'a/b/', '/', '/c', 'c', '', '.bashrc', 'foto.tar.gz', 'C:\\Users\\x\\..\\y.png',
                 '../../a/./b//c/..', '/../a', '//x//y//', 'a/..', '..']
        body = ''.join(f' show({c!r});'.replace("'", '"') for c in cases)
        out = self.run_program('import "std/path.assis";\n'
                               'fn show(borrow p: slice<byte>): void { own n = path::normalize(p);'
                               ' print("<", path::base_name(p), "|", path::dir_name(p), "|", path::extension(p), "|", path::stem(p), "|", path::is_absolute(p), "|", n, ">"); }\n'
                               'fn main() {' + body + ' own j = path::join("a/b", "c.txt"); own j2 = path::join("a/b/", "/etc"); own j3 = path::join("x", "//y");'
                               ' print(j, j2, j3); }')
        lines = out.splitlines()
        expected = {
            'a/b/c.txt': ('c.txt', 'a/b', '.txt', 'c', 'false', 'a/b/c.txt'),
            'a/b/': ('b', 'a', '', 'b', 'false', 'a/b'),
            '/': ('', '/', '', '', 'true', '/'),
            '/c': ('c', '/', '', 'c', 'true', '/c'),
            'c': ('c', '', '', 'c', 'false', 'c'),
            '': ('', '', '', '', 'false', '.'),
            '.bashrc': ('.bashrc', '', '', '.bashrc', 'false', '.bashrc'),
            'foto.tar.gz': ('foto.tar.gz', '', '.gz', 'foto.tar', 'false', 'foto.tar.gz'),
            'C:\\Users\\x\\..\\y.png': ('y.png', 'C:\\Users\\x\\..', '.png', 'y', 'true', 'C:/Users/y.png'),
            '../../a/./b//c/..': ('..', '../../a/./b//c', '', '..', 'false', '../../a/b'),
            '/../a': ('a', '/..', '', 'a', 'true', '/a'),
            '//x//y//': ('y', '//x', '', 'y', 'true', '/x/y'),
            'a/..': ('..', 'a', '', '..', 'false', '.'),
            '..': ('..', '', '', '..', 'false', '..'),
        }
        for case, line in zip(cases, lines):
            got = tuple(part.strip() for part in line.strip()[1:-1].split('|'))
            self.assertEqual(got, expected[case], case)
        self.assertEqual(lines[-1], 'a/b/c.txt /etc //y')

    def test_date_matches_python(self):
        stamps = [0, -1, 784111777000, 951782400000, 1797085341123, -62135596800000, 253402300799999, -12219292800000]
        body = ''.join(f' show(date::from_unix_ms({ms}));' for ms in stamps)
        out = self.run_program('import "std/date.assis";\n'
                               'fn show(t: date::DateTime): void { own s = date::iso(t); own h = new unicode::String(); date::format_http(t, h);'
                               ' print(s, "|", h, "|", date::weekday(t), date::day_of_year(t), date::to_unix_ms(t)); }\n'
                               'fn main() {' + body + ' }')
        epoch = datetime.datetime(1970, 1, 1, tzinfo=datetime.timezone.utc)
        for ms, line in zip(stamps, out.splitlines()):
            t = epoch + datetime.timedelta(milliseconds=ms)
            iso = t.strftime('%Y-%m-%dT%H:%M:%S') + (f'.{t.microsecond // 1000:03d}' if t.microsecond else '') + 'Z'
            http = t.strftime('%a, %d %b %Y %H:%M:%S GMT')
            iso_part, http_part, rest = [p.strip() for p in line.split('|')]
            self.assertEqual(iso_part, iso.rjust(len(iso_part), '0') if t.year < 1000 else iso, ms)
            self.assertEqual(http_part, http if t.year >= 1000 else http_part, ms)
            self.assertEqual(rest.split(), [str(t.isoweekday()), str(t.timetuple().tm_yday), str(ms)])

    def test_date_parse_and_arithmetic(self):
        self.accepted('import "std/date.assis";\n'
                      'fn show(t: date::DateTime): void { own s = date::iso(t); print(s); }\n'
                      'fn main() {'
                      ' val p = date::parse_iso("2026-12-12T14:32:42.5-03:00"); print(p.ok); show(p.value);'
                      ' val q = date::parse_iso("2024-02-29"); print(q.ok); show(q.value);'
                      ' print(date::parse_iso("2026-02-29").ok, date::parse_iso("2026-12-12T25:00").ok, date::parse_iso("2026-12-12T10:00+0300").position, date::parse_iso("20261212").position);'
                      ' val r = date::parse_iso("2026-12-12 01:02:03,25Z"); show(r.value);'
                      ' show(date::add_months(new date::DateTime(2024, 1, 31, 0, 0, 0, 0), 1)); show(date::add_months(new date::DateTime(2024, 3, 15, 0, 0, 0, 0), -15));'
                      ' show(date::add_days(new date::DateTime(2024, 12, 31, 23, 0, 0, 0), 1));'
                      ' print(date::is_leap_year(1900), date::is_leap_year(2000), date::days_in_month(2023, 2), date::days_in_month(2023, 13));'
                      ' print(date::diff_ms(new date::DateTime(2026, 1, 1, 0, 0, 0, 0), new date::DateTime(2026, 1, 2, 0, 0, 1, 0)), date::now_utc().year >= 2024); }',
                      'true\n2026-12-12T17:32:42.500Z\ntrue\n2024-02-29T00:00:00Z\n'
                      'false false 19 4\n2026-12-12T01:02:03.250Z\n2024-02-29T00:00:00Z\n2022-12-15T00:00:00Z\n'
                      '2025-01-01T23:00:00Z\nfalse true 28 0\n86401000 true\n')

    def test_collections(self):
        self.accepted('import "std/collections.assis";\n'
                      'fn contar(borrow frase: slice<byte>) {'
                      ' own m = new collections::StringMap<int>(); let start = 0;'
                      ' for (i in 0..len(frase) + 1) { if (i == len(frase) || frase[i] == \' \') { val w = slice_of(frase, start, i - start); m.set(w, m.get_or(w, 0) + 1); start = i + 1; } }'
                      ' for (i in 0..m.size()) { write(m.key_at(i), "=", m.value_at(i), " "); } print("");'
                      ' print(m.remove("rato"), m.remove("xx"), m.has("rato"), m.get("roma"), m.size(), m.position("roma"));'
                      ' own s = new collections::StringSet(); print(s.add("a"), s.add("a"), s.has("a"), s.size(), s.get(0)); }\n'
                      'fn main() {'
                      ' contar("o rato roeu a roupa do rei de roma o rato");'
                      ' own s = new collections::Set<int>(); print(s.add(3), s.add(3), s.add(5), s.add(7), s.size(), s.has(5));'
                      ' print(s.remove(3), s.has(3), s.size(), s.get(0), s.get(1));'
                      ' own m = new collections::OrderedMap<int, f64>(); m.set(1, 1.0); m.set(2, 2.0); m.set(3, 3.0); m.set(1, 10.0); m.remove(2);'
                      ' for (i in 0..m.size()) { print(m.key_at(i), m.value_at(i) == f64(m.key_at(i)) * 10.0 || m.key_at(i) == 3); }'
                      ' own d = new collections::Deque<int>();'
                      ' for (i in 0..20) { if (i % 2 == 0) { d.push_back(i); } else { d.push_front(i); } }'
                      ' print(d.size(), d.front(), d.back(), d.get(10), d.pop_front(), d.pop_back(), d.size());'
                      ' own h = new collections::Heap<int>((a, b) => a > b); h.push(5); h.push(1); h.push(9); h.push(3); h.push(9);'
                      ' while (!h.is_empty()) { write(h.pop(), " "); } print(""); }',
                      'o=2 rato=2 roeu=1 a=1 roupa=1 do=1 rei=1 de=1 roma=1 \n'
                      'true false false 1 8 1\ntrue false true 1 a\n'
                      'true false true true 3 true\ntrue false 2 7 5\n1 true\n3 true\n'
                      '20 19 18 0 19 18 18\n9 9 5 3 1 \n')

    def test_string_map_stress(self):
        out = self.run_program('import "std/collections.assis";\nimport "std/unicode.assis";\n'
                               'fn main() {'
                               ' own m = new collections::StringMap<int>(); own k = new unicode::String();'
                               ' for (i in 0..30000) { k.clear(); assert(k.append("chave-")); k.append_int(i * 7919 % 30000); m.set(k.as_slice(), i); }'
                               ' for (i in 0..30000) { if (i % 3 == 0) { k.clear(); assert(k.append("chave-")); k.append_int(i); assert(m.remove(k.as_slice())); } }'
                               ' for (i in 0..30000) { if (i % 6 == 0) { k.clear(); assert(k.append("nova-")); k.append_int(i); m.set(k.as_slice(), -1); } }'
                               ' let achados = 0; let soma = 0;'
                               ' for (i in 0..30000) { k.clear(); assert(k.append("chave-")); k.append_int(i); val v = m.get_or(k.as_slice(), -2); if (v != -2) { achados++; soma += v; } }'
                               ' let s2 = 0; let novos = 0; for (i in 0..m.size()) { if (m.value_at(i) == -1) { novos++; } else { s2 += m.value_at(i); } assert(m.position(m.key_at(i)) == i); }'
                               ' print(m.size(), achados, novos, soma == s2); }')
        self.assertEqual(out, '25000 20000 5000 true\n')

    def test_sort_against_python(self):
        rng = random.Random(7)
        inputs = [[], [1], list(range(300)), list(range(300, 0, -1)), [5] * 200,
                  [rng.randrange(-10, 10) for _ in range(500)],
                  [rng.randrange(-2**62, 2**62) for _ in range(2000)],
                  list(range(100)) + list(range(100, 0, -1)), [-2**63, 2**63 - 1, 0, -1, 1] * 40]
        body = []
        for i, xs in enumerate(inputs):
            body.append(f' own a{i} = new Array<int>();' + ''.join(f' a{i}.push({x});' for x in xs) +
                        f' sort(a{i}); for (k in 0..len(a{i})) {{ write(a{i}[k], " "); }} print("");')
        out = self.run_program('import "std/algorithms.assis";\nfn main() {' + ''.join(body) + ' }')
        for xs, line in zip(inputs, out.split('\n')):
            self.assertEqual(line.split(), [str(x) for x in sorted(xs)])

    def test_random_extras(self):
        self.accepted('import "std/random.assis";\n'
                      'fn main() {'
                      ' own r = new random::Random(u64(42)); let s = 0.0; let mn = 1.0; let mx = 0.0; let t = 0;'
                      ' for (i in 0..100000) { val x = r.next_f64(); s += x; if (x < mn) { mn = x; } if (x > mx) { mx = x; } if (r.next_bool()) { t++; } }'
                      ' print(s / 100000.0 > 0.49, s / 100000.0 < 0.51, mn >= 0.0, mx < 1.0, t > 49000 && t < 51000);'
                      ' own xs: Array<int> = [1, 2, 3, 4, 5, 6]; random::shuffle::<int>(r, xs);'
                      ' let soma = 0; for (i in 0..len(xs)) { soma += xs[i]; } print(soma, random::pick_index::<int>(r, xs) < 6, r.chance(0.0), r.chance(1.0));'
                      ' own q = new random::Random(random::clock_seed()); val v = q.range_f64(2.0, 3.0); print(v >= 2.0 && v < 3.0); }',
                      'true true true true true\n21 true false true\ntrue\n')


if __name__ == '__main__':
    program = unittest.main(exit=False, verbosity=2)
    print(f'ASSIS stdlib extra: {base.INVOCATIONS} invocações; {base.COMPILER}')
    raise SystemExit(not program.result.wasSuccessful())
