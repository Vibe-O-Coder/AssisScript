'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const help = require('../src/help');
const rules = require('../src/diagnostics.json').rules;
const snippets = require('../snippets/assis.json');
const manifest = require('../package.json');
const docs = path.resolve(__dirname, '../../docs');

test('cada palavra do guia tem título, explicação e link para uma página existente', () => {
    for (const [word, entry] of Object.entries(help.guide)) {
        assert(entry.title && entry.summary, word);
        assert(entry.doc, `${word} sem doc`);
        assert(fs.existsSync(path.join(docs, entry.doc.split('#')[0])), `${word}: ${entry.doc} não existe`);
    }
});

test('hover de palavra-chave mostra explicação simples, exemplo, detalhe técnico e link do guia', () => {
    const markdown = help.keywordMarkdown('own');
    assert.match(markdown, /dono do recurso/);
    assert.match(markdown, /```assisscript\n/);
    assert.match(markdown, /Detalhes técnicos/);
    assert.match(markdown, /command:assisscript\.openGuide\?/);
    assert.equal(help.keywordMarkdown('palavra_que_nao_existe'), '');
    assert(help.helpWords().includes('closure') && help.helpWords().includes('try_new'));
});

test('cada regra de erro aponta para uma seção de ERROS-COMUNS.md', () => {
    const page = fs.readFileSync(path.join(docs, 'guia', 'ERROS-COMUNS.md'), 'utf8');
    for (const rule of rules) {
        assert.doesNotThrow(() => new RegExp(rule.pattern), rule.id);
        assert(page.includes(`id="${rule.id}"`), `${rule.id} sem seção`);
    }
});

test('mensagens reais do compilador recebem explicação e perdem a dica genérica', () => {
    const generic = 'Encerre o empréstimo anterior em um bloco antes de mutar, mover ou liberar o proprietário.';
    const own = help.explain('safe exige own/borrow; operação legada exige unsafe { ... }', generic);
    assert.equal(own.rule.id, 'e-own-borrow'); assert.equal(own.hint, undefined); assert.match(own.explanation, /own/);
    const moved = help.explain('uso de proprietário movido ou liberado: a', 'Use o novo proprietário após move; não reutilize um recurso consumido.');
    assert.equal(moved.rule.id, 'e-movido'); assert.match(moved.hint, /novo proprietário/);
    assert.equal(help.explain('mensagem desconhecida', 'dica').hint, 'dica');
});

test('código do compilador explica a categoria quando nenhuma regra serve', () => {
    const unknown = help.explain('algo novo que nenhuma regra conhece', 'dica', 'A400');
    assert.equal(unknown.rule, undefined); assert.equal(unknown.category.name, 'ownership e empréstimos');
    assert.match(unknown.explanation, /move/); assert.equal(unknown.hint, 'dica');
    const specific = help.explain('uso de proprietário movido ou liberado: a', undefined, 'A400');
    assert.equal(specific.rule.id, 'e-movido'); assert.equal(specific.explanation, specific.rule.explanation);
    assert.equal(help.explain('x', undefined, 'A001').explanation, undefined);
    assert.equal(help.category('$comment'), undefined); assert.equal(help.category(undefined), undefined);
    const lexer = fs.readFileSync(path.resolve(__dirname, '../../src/lexer.h'), 'utf8');
    for (const code of new Set(lexer.match(/"A\d{3}"/g).map(c => c.slice(1, -1)))) assert(help.category(code), `${code} sem categoria em diagnostics.json`);
    assert.match(fs.readFileSync(path.resolve(__dirname, '../../docs/guia/ERROS-COMUNS.md'), 'utf8'), /<a id="codigos"><\/a>/);
});

test('correções rápidas produzem o texto esperado', () => {
    const lines = ['fn main(): int {', '    let p: Ponto = new Ponto(1, 2);', '    val x: int = 1;', '    x = 2;', '    print(legado(1));', '}'];
    const apply = fix => { const copy = [...lines]; copy[fix.line] = copy[fix.line].slice(0, fix.start) + fix.text + copy[fix.line].slice(fix.end); return copy[fix.line]; };
    assert.equal(apply(help.quickFixes('--safe exige entrada declarada safe fn (padrão)', lines, 0)[0]), 'safe fn main(): int {');
    assert.equal(apply(help.quickFixes('safe exige own/borrow; operação legada exige unsafe { ... }', lines, 1)[0]), '    own p: Ponto = new Ponto(1, 2);');
    assert.equal(apply(help.quickFixes('vínculo imutável não pode ser reatribuído: x', lines, 3)[0]), '    let x: int = 1;');
    assert.equal(apply(help.quickFixes('chamada legada em safe exige unsafe { ... }', lines, 4)[0]), '    unsafe { print(legado(1)); }');
    assert.deepEqual(help.quickFixes('condição deve ser bool', lines, 0), []);
    const unsafeMain = help.quickFixes('--safe exige entrada declarada safe fn (padrão)', ['unsafe fn main() {'], 0)[0];
    assert.equal('unsafe fn main() {'.slice(0, unsafeMain.start) + unsafeMain.text + 'unsafe fn main() {'.slice(unsafeMain.end), 'fn main() {');
    assert.equal(help.explain('cru não é safe; causa em a.assis:1: safe exige own/borrow na assinatura').rule.id, 'e-nao-safe');
    assert.equal(help.explain('pure não permite função com efeitos: imprime').rule.id, 'e-pure');
    const deduce = 'não foi possível deduzir o tipo de x; escreva x: Tipo';
    const applyTo = (line, fix) => line.slice(0, fix.start) + fix.text + line.slice(fix.end);
    for (const [before, after] of [['    let f = x => x;', '    let f = (x: int) => x;'], ['    let g = (a, x) => a + x;', '    let g = (a, x: int) => a + x;']])
        assert.equal(applyTo(before, help.quickFixes(deduce, [before], 0)[0]), after);
    assert.equal(help.explain('closure curta captura k, mas o destino exige fn sem capturas; use um tipo closure(...)').rule.id, 'e-captura-fn');
});

test('snippets têm descrição e o passo a passo aponta para arquivos existentes', () => {
    for (const [name, snippet] of Object.entries(snippets)) assert(snippet.description, `${name} sem descrição`);
    const root = path.resolve(__dirname, '..');
    for (const walkthrough of manifest.contributes.walkthroughs || []) for (const step of walkthrough.steps) {
        if (step.media?.markdown) assert(fs.existsSync(path.join(root, step.media.markdown)), step.media.markdown);
    }
    assert(manifest.contributes.commands.some(c => c.command === 'assisscript.openGuide'));
});

test('capítulos do seletor do guia existem e cobrem todos os capítulos', () => {
    const source = fs.readFileSync(path.resolve(__dirname, '../src/extension.js'), 'utf8');
    const listed = new Set([...source.matchAll(/'(guia\/[^'#]+\.md)'/g)].map(m => m[1]));
    const docs = path.resolve(__dirname, '../../docs');
    for (const page of listed) assert(fs.existsSync(path.join(docs, page)), page);
    for (const chapter of fs.readdirSync(path.join(docs, 'guia')).filter(f => /^\d\d-/.test(f)))
        assert(listed.has('guia/' + chapter), `${chapter} fora do seletor de capítulos`);
});
