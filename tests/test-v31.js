'use strict';
const { test, after } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { spawnSync } = require('node:child_process');
const root = path.resolve(__dirname, '..');
const compiler = process.env.ASSIS_BIN || path.join(root, 'bin', process.platform === 'win32' ? 'assis.exe' : 'assis');
const temp = fs.mkdtempSync(path.join(os.tmpdir(), 'assis-v31-'));
after(() => { assert(path.dirname(temp) === path.resolve(os.tmpdir()) && path.basename(temp).startsWith('assis-v31-')); fs.rmSync(temp, { recursive: true, force: true }); });
function run(args) { if (["build","run","check","doc","test","lock","ir"].includes(args[0]) && !args.includes("--safe") && !args.includes("--legacy")) args = [...args, "--legacy"]; const r = spawnSync(compiler, args, { encoding: 'utf8', timeout: 30000, windowsHide: true }); assert.ifError(r.error); return r; }
function source(text) { const file = path.join(temp, 'main.assis'); fs.writeFileSync(file, text); return file; }
function execute(imports, body, expected = '') {
    const file = source(imports.map(lib => `import "std/${lib}.assis";`).join('\n') + `\nfn main(): int { ${body}\nreturn 0; }`);
    if (process.env.ASSIS_FIXTURE_DIR) {
        const directory = path.resolve(process.env.ASSIS_FIXTURE_DIR); fs.mkdirSync(directory, {recursive:true});
        const name = String(execute.fixture = (execute.fixture || 0) + 1).padStart(3, '0');
        fs.writeFileSync(path.join(directory, name + '.assis'), fs.readFileSync(file)); fs.writeFileSync(path.join(directory, name + '.stdout'), expected);
    }
    for (const flags of [[], ['--no-opt']]) { const r = run(['run', file, ...flags]); assert.equal(r.status, 0, r.stderr); assert.equal(r.stdout, expected); }
}
test('decimal: limites, overflow, posição e formatação int64', () => {
    const valid = ['0', '-0', '+42', '-42', '9223372036854775807', '-9223372036854775808'];
    let body = valid.map(s => `{ let r: IntResult = parse_int("${s}"); assert(r.ok); assert(r.value == ${BigInt(s)}); let t: String = int_to_string(r.value); assert(t.view() == "${BigInt(s)}"); t.dispose(); free(t); free(r); }`).join('\n');
    for (const [s, code, position] of [['', 1, 0], ['+', 2, 1], ['12x', 2, 2], [' 1', 2, 0], ['9223372036854775808', 3, 18], ['-9223372036854775809', 3, 19]]) body += `{ let r: IntResult = parse_int("${s}"); assert(!r.ok && r.code == ${code} && r.position == ${position}); free(r); }`;
    execute(['convert'], body);
});
test('errors recuperáveis: soma, divisão, mapas e arrays preservam saída em falha', () => {
    execute(['errors'], `let a: IntResult = checked_add(0x7fff_ffff_ffff_ffff, 1); assert(!a.ok && a.code == 3); free(a);
let b: IntResult = checked_add(-0x8000_0000_0000_0000, -1); assert(!b.ok); free(b);
let c: IntResult = checked_div(1, 0); assert(!c.ok && c.code == 4); free(c);
let d: IntResult = checked_div(-0x8000_0000_0000_0000, -1); assert(!d.ok); free(d);
let e: IntResult = checked_add(-40, 82); assert(e.ok && e.value == 42); free(e);
let arr: Array<int> = [42]; let write_output: int = 77;
assert(!arr.try_get(-1, &write_output) && write_output == 77); assert(!arr.try_get(1, &write_output)); assert(!arr.try_pop(null) && len(arr) == 1);
assert(arr.try_get(0, &write_output) && write_output == 42); assert(arr.try_pop(&write_output)); assert(!arr.try_pop(&write_output) && write_output == 42); free(arr);
let mapa: HashMap<text, int> = new HashMap<text, int>(); mapa.set("ação", 19);
assert(!mapa.try_get("ausente", &write_output) && write_output == 42); assert(!mapa.try_get("ação", null)); assert(mapa.try_get("ação", &write_output) && write_output == 19); free(mapa);`);
});
test('String: autoacréscimo com/sem realocação, vida própria, UTF-8 e KMP', () => {
    execute(['strings'], String.raw`let t: String = new String(); assert(t.view() == "");
t.append("ação"); t.append(t.view()); assert(t.view() == "açãoação");
t.append("123456789012345678901234567890"); let antes: int = t.size(); t.append(t.view()); assert(t.size() == antes * 2);
let copia: String = substring(t.view(), 0, 6); t.dispose(); assert(copia.view() == "ação"); free(t);
let limpo: String = trim(" \t ação \r\n"); assert(limpo.view() == "ação");
assert(find_text("ababababac", "ababac") == 4); assert(find_text("", "") == 0); assert(find_text("aaa", "b") == -1);
assert(starts_with("ação", "aç") && ends_with("ação", "ão")); assert(contains("abc", ""));
copia.dispose(); copia.dispose(); free(copia); limpo.dispose(); free(limpo);`);
});
test('heapsort e busca: comparação com ordenação independente em entradas adversas', () => {
    let seed = 1234567; const next = () => (seed = (Math.imul(seed, 1664525) + 1013904223) | 0);
    const cases = [[], [1], [2, 1], [3, 1, 2], Array(50).fill(7), Array.from({length: 100}, (_, i) => 99 - i), Array.from({length: 250}, next)];
    let body = '';
    for (const values of cases) {
        const sorted = [...values].sort((a, b) => a - b);
        body += `{ let a: Array<int> = [${values}]; sort_ints(a); ${sorted.map((v,i) => `assert(a[${i}] == ${v});`).join('')} assert(binary_search(a, 0x7fff_ffff_ffff_ffff) == -1); assert(unique_sorted(a) == ${new Set(values).size}); free(a); }`;
    }
    execute(['algorithms'], body);
});
test('CSV: campos vazios, CRLF, aspas escapadas, multilinha e errors recuperáveis', () => {
    execute(['csv'], String.raw`let d: CsvDocument = read_csv("nome;value\r\n\"ação; teste\";\"12\"\r\n\"a\"\"b\";\"x\ny\"\r\n;", byte(59));
assert(d.ok && len(d.rows) == 4); assert(d.rows[1][0] == "ação; teste"); assert(d.rows[2][0] == "a\"b"); assert(d.rows[2][1] == "x\ny"); assert(len(d.rows[3]) == 2 && d.rows[3][1] == ""); d.dispose(); d.dispose(); free(d);
let v: CsvDocument = read_csv("", byte(44)); assert(v.ok && len(v.rows) == 0); v.dispose(); free(v);
let r: CsvDocument = read_csv("\"sem end", byte(44)); assert(!r.ok && r.position == 8); r.dispose(); free(r);
let s: CsvDocument = read_csv("\"a\"x", byte(44)); assert(!s.ok && s.position == 3); s.dispose(); free(s);
let u: CsvDocument = read_csv("a\rb", byte(44)); assert(!u.ok && u.position == 1); u.dispose(); free(u);
let z: CsvDocument = read_csv("a,b", byte(0)); assert(!z.ok); z.dispose(); free(z);`);
});
test('Base64 e hexadecimal: comparação com Buffer, todos os bytes e padding inválido', () => {
    let body = '';
    for (const bytes of [[], [0], [255,0], [77,97,110], Array.from({length: 256}, (_, i) => i)]) {
        const data = Buffer.from(bytes);
        body += `{ let a: Array<byte> = [${bytes.map(b => `byte(${b})`)}]; let b: String = base64_encode(a); assert(b.view() == "${data.toString('base64')}"); let c: BytesResult = base64_decode(b.view()); assert(c.ok && len(c.data) == len(a)); let h: String = hex_encode(a); assert(h.view() == "${data.toString('hex')}"); let x: BytesResult = hex_decode(h.view()); assert(x.ok); let i: int = 0; while(i < len(a)) { assert(a[i] == c.data[i] && a[i] == x.data[i]); i += 1; } free(a); b.dispose(); free(b); c.dispose(); free(c); h.dispose(); free(h); x.dispose(); free(x); }`;
    }
    for (const bad of ['A', '====', 'A===', 'AA=A', 'AB==', 'AAB=', 'AA==AAAA', 'AA A']) body += `{ let r: BytesResult = base64_decode("${bad}"); assert(!r.ok); r.dispose(); free(r); }`;
    for (const bad of ['0', 'xz', '0x00']) body += `{ let r: BytesResult = hex_decode("${bad}"); assert(!r.ok); r.dispose(); free(r); }`;
    execute(['encoding'], body);
});
test('otimizador: aritmética int64 confrontada com BigInt e ordem dos efeitos', () => {
    let body = 'let zero: int = 0; assert(!(false && (1 / zero == 0))); assert(true || (1 / zero == 0));';
    let seed = 19n; const next = () => { seed = BigInt.asUintN(64, seed * 6364136223846793005n + 1442695040888963407n); return BigInt.asIntN(64, seed); };
    for (let i = 0; i < 100; i++) {
        const a = next(), b = next();
        for (const [op, expected] of [['+', a+b], ['-', a-b], ['*', a*b], ['^', a^b]]) body += `assert((${a} ${op} (${b})) == ${BigInt.asIntN(64, expected)}); { let x: int = ${a}; let y: int = ${b}; assert((x ${op} y) == ${BigInt.asIntN(64, expected)}); }`;
        body += `{ let x: int = ${a}; assert(x * 8 == ${BigInt.asIntN(64, a * 8n)}); }`;
    }
    body += 'let n: int = 0; let p: *int = &n; n += 3; *p *= 8; assert(n == 24); let b: byte = byte(255); b += 2; assert(b == 1); assert((-0x8000_0000_0000_0000 / -1) == -0x8000_0000_0000_0000);';
    execute([], body);
    const file = source('fn alterar(p: *int): int { *p = 10; return 2; } fn main(): int { let n: int = 3; n += alterar(&n); assert(n == 5); return 0; }');
    for (const flags of [[], ['--no-opt']]) assert.equal(run(['run', file, ...flags]).status, 0);
});
test('diagnósticos incluem ajuda e intervalo UTF-16; ponteiros de strings exigem tipos corretos', () => {
    const r = run(['check', source('fn main(): int { let errado: int = true; return 0; }'), '--diagnostics=json']);
    assert.equal(r.status, 1); const d = JSON.parse(r.stderr); assert.equal(d.code, 'A500'); assert(d.endColumn > d.column); assert.match(d.hint, /tipos/); assert.equal(d.severity, 'error');
    for (const expr of ['text(1)', 'bytes(12)']) assert.equal(run(['check', source(`fn main(): int { ${expr}; return 0; }`)]).status, 1);
});
test('funções com quadro grande podem chamar antes de inicializar variáveis locais', () => {
    const declarations = Array.from({length: 6000}, (_, i) => `let local_${i}: int = ${i};`).join('\n');
    execute([], `print("pilha valida"); ${declarations} assert(local_5999 == 5999);`, 'pilha valida\n');
});
test('assert aceita mensagem e só a avalia na falha', () => {
    const file = source('fn mensagem(): text { print("efeito indevido"); return "contexto"; } fn main(): int { assert(true, mensagem()); return 0; }');
    const success = run(['run', file]); assert.equal(success.status, 0, success.stderr); assert.equal(success.stdout, '');
    const r = run(['run', source('fn main(): int { assert(false, "estoque insuficiente"); return 0; }')]);
    assert.equal(r.status, 70); assert.match(r.stderr, /estoque insuficiente/); assert.match(r.stderr, /assert/);
});
test('exemplos de aplicação produzem relatório e transporte binário corretos', () => {
    const sales = run(['run', path.join(root, 'exemplos/12_relatorio_vendas.assis')]); assert.equal(sales.status, 0, sales.stderr); assert.equal(sales.stdout, 'Cafe, centavos: 5000\nCha, centavos: 1700\nMenor venda: 1250\n');
    const binary = run(['run', path.join(root, 'exemplos/13_codificacao.assis')]); assert.equal(binary.status, 0, binary.stderr); assert.equal(binary.stdout, 'Base64: AAH+/w==\nHex: 0001feff\n');
});
test('instalação: núcleo obrigatório, seleção de opcionais e remoção isolada', {skip: process.platform !== 'win32'}, () => {
    const setup = process.env.ASSIS_SETUP_BIN || path.join(root, 'bin/assis-setup.exe');
    function setupRun(args) { const r = spawnSync(setup, args, {encoding:'utf8', timeout:20000, windowsHide:true}); assert.ifError(r.error); return r; }
    for (const [name, flags, optional] of [['minimal', ['--minimal'], []], ['selected', ['--with', 'csv,algorithms'], ['csv','algorithms']], ['full', [], JSON.parse(fs.readFileSync(path.join(root,'stdlib/catalogo.json'))).libraries.filter(lib=>!lib.required).map(lib=>lib.name)], ['log', ['--with','log'], ['log','cli','parse','unicode']], ['cli', ['--with','cli'], ['cli','parse','unicode']], ['worker', ['--with','pageworker'], ['pageworker','pagewire']], ['pagereader', ['--with','pagereader'], ['pagereader','pagecompiler','pagevm','reader','viewer','htdl','window','graphemes','unicode','documents','doctree','buffers','owned','pageworker','pagewire']], ['presentation', ['--with','sanscript'], ['sanscript','fluxstyle','htdl','documents','doctree','buffers','owned','unicode']], ['compiler', ['--with','pagecompiler'], ['pagecompiler','pagevm']], ['reader', ['--with','reader'], ['reader','viewer','htdl','window','graphemes','unicode','documents','doctree','buffers','owned']], ['page', ['--with','page,pagehost'], ['page','pagehost','pagevm','htdl','documents','doctree','buffers','owned','unicode']]]) {
        const prefix = path.join(temp, 'instalacao-' + name);
        const result = setupRun(['install', '--prefix', prefix, '--no-path', '--no-associations', ...flags]); assert.equal(result.status, 0, result.stderr);
        const catalog = JSON.parse(fs.readFileSync(path.join(prefix, 'stdlib/catalogo.json')));
        for (const lib of catalog.libraries) {
            assert.equal(fs.existsSync(path.join(prefix, 'stdlib', lib.name + '.assis')), lib.required || optional.includes(lib.name), lib.name);
            assert(fs.existsSync(path.join(prefix, 'docs', lib.doc)));
        }
        const app = source('import "std/convert.assis";\nfn main(): int { let r: IntResult = parse_int("42"); assert(r.ok && r.value == 42); free(r); return 0; }');
        const checked = spawnSync(path.join(prefix, 'bin/assis.exe'), ['run', app, '--legacy'], {encoding:'utf8', timeout:20000, windowsHide:true}); assert.ifError(checked.error); assert.equal(checked.status, 0, checked.stderr);
        if (optional.includes('cli')) {
            const ran = spawnSync(path.join(prefix, 'bin/assis.exe'),
                ['run', path.join(root, 'exemplos/68_typed_input.assis'), '--debug'],
                {input: 'Júlia\n3\n12.50\ntrue\n', encoding: 'utf8', timeout: 20000, windowsHide: true});
            assert.ifError(ran.error);
            assert.equal(ran.status, 0, ran.stderr);
            assert(ran.stdout.endsWith('Júlia 3 37.50\n'), ran.stdout);
        }
        if (optional.includes('sanscript')) {
            const ran = spawnSync(path.join(prefix,'bin/assis.exe'), ['run',path.join(root,'exemplos/54_fluxstyle_sanscript.assis'),'--safe','--debug'], {encoding:'utf8',timeout:20000,windowsHide:true});
            assert.ifError(ran.error);assert.equal(ran.status,0,ran.stderr);assert.equal(ran.stdout,'FLOW-TARGET -524288\nSSC-REST -524288 true\n');
        }
        if (optional.includes('graphemes')) {
            const graphemes = source('import "std/graphemes.assis";safe fn main():int{own index:graphemes::Index=try_new graphemes::Index(utf8("é"));assert(index!=null && index.status()==0 && index.count()==1);return 0;}');
            const ran = spawnSync(path.join(prefix, 'bin/assis.exe'), ['run', graphemes, '--safe'], {encoding:'utf8',timeout:20000,windowsHide:true}); assert.ifError(ran.error); assert.equal(ran.status,0,ran.stderr);
        }
        if (optional.includes('pagecompiler')) {
            const input = Buffer.from('safe fn main():int{return 42;}');
            const header = Buffer.alloc(12); header.write('ASC1'); header.writeUInt32LE(input.length,4);
            const compiled = spawnSync(path.join(prefix,'bin/assis.exe'), ['page-compile-worker'], {input:Buffer.concat([header,input]), timeout:20000, windowsHide:true});
            assert.ifError(compiled.error); assert.equal(compiled.status,0,compiled.stderr.toString());
            assert.equal(compiled.stdout.readUInt32LE(0),compiled.stdout.length-4);assert.equal(compiled.stdout.subarray(4,8).toString(),'ASV2');
        }
        if (optional.includes('pagevm')) {
            const ran = spawnSync(path.join(prefix, 'bin/assis.exe'), ['run', path.join(root,'exemplos/47_pagevm_counter.assis'), '--safe'], {encoding:'utf8',timeout:20000,windowsHide:true}); assert.ifError(ran.error); assert.equal(ran.status,0,ran.stderr); assert.equal(ran.stdout,'42\n');
        }
        if (optional.includes('page') && optional.includes('pagehost')) {
            const compiler = path.join(prefix, 'bin/assis.exe');
            const artifact = path.join(temp, name + '-counter.asv2');
            const host = path.join(temp, name + '-page-host.exe');
            for (const args of [['build',path.join(root,'exemplos/pages/counter.assis'),'--target','page-asv2','-o',artifact],['build',path.join(root,'exemplos/48_page_runtime.assis'),'-o',host]]) {
                const built = spawnSync(compiler,args,{encoding:'utf8',timeout:20000,windowsHide:true});assert.ifError(built.error);assert.equal(built.status,0,built.stderr);
            }
            const ran = spawnSync(host,[artifact],{encoding:'utf8',timeout:20000,windowsHide:true});assert.ifError(ran.error);assert.equal(ran.status,0,ran.stderr);assert.equal(ran.stdout,'PAGE 2 STATE 2\n');
        }
        fs.writeFileSync(path.join(prefix, 'pessoal.txt'), 'preservar');
        const uninstalled = setupRun(['uninstall', '--prefix', prefix, '--no-path', '--no-associations']);
        assert.equal(uninstalled.status, 0, name + ': ' + uninstalled.stderr);
        assert(fs.existsSync(path.join(prefix, 'pessoal.txt'))); assert(!fs.existsSync(path.join(prefix, 'stdlib')));
    }
    const invalid = path.join(temp, 'instalacao-invalida'); assert.notEqual(setupRun(['install', '--prefix', invalid, '--no-path', '--no-associations', '--with', 'nao-existe']).status, 0); assert(!fs.existsSync(invalid));
});
test('catálogo: cada biblioteca e documento existe e a análise de tipos passa', () => {
    const catalog = JSON.parse(fs.readFileSync(path.join(root, 'stdlib/catalogo.json')));
    assert.equal(catalog.libraries.filter(lib => lib.required).length, 13);
    for (const lib of catalog.libraries) { assert(fs.existsSync(path.join(root, 'docs', lib.doc))); const r = run(['check', path.join(root, 'stdlib', lib.name + '.assis'), '--library']); assert.equal(r.status, 0, r.stderr); }
});
