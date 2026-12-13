'use strict';
// Didactic help shared by hover, completion and diagnostics.
// Content lives in guide.json (keywords) and diagnostics.json (compiler
// messages) so it can be updated without touching code.
const guide = require('./guide.json').entries;
const diagnosticRules = require('./diagnostics.json');
const reference = require('./reference.json');

const rules = diagnosticRules.rules.map(rule => ({ ...rule, regex: new RegExp(rule.pattern) }));
const genericHints = new Set(diagnosticRules.genericHints);

function commandLink(title, command, args) {
    return `[${title}](command:${command}?${encodeURIComponent(JSON.stringify(args))})`;
}

/** Markdown for a keyword: plain explanation, example, technical note and guide link. */
function keywordMarkdown(word, options = {}) {
    const entry = guide[word], technical = reference.keywords[word];
    if (!entry && !technical) return '';
    const parts = [];
    if (entry) {
        parts.push(`**${entry.title}**`, entry.summary);
        if (entry.example && options.example !== false) parts.push('```assisscript\n' + entry.example + '\n```');
    }
    if (technical) parts.push(entry ? `*Detalhes técnicos:* ${technical}` : technical);
    if (entry?.doc && options.links !== false) parts.push(commandLink('Abrir no guia da linguagem', 'assisscript.openGuide', [entry.doc]));
    return parts.join('\n\n');
}

/** Words that have didactic help, used to offer keyword completions. */
function helpWords() {
    return [...new Set([...Object.keys(guide), ...Object.keys(reference.keywords)])];
}

const codes = diagnosticRules.codes || {};

/** Category of a compiler code (A100 syntax, A200 names...), or undefined. */
function category(code) {
    const entry = typeof code === 'string' && code[0] !== '$' ? codes[code] : undefined;
    return entry ? { code, name: entry.name, explanation: entry.explanation || undefined } : undefined;
}

/**
 * Finds the plain-language explanation for a compiler message. A specific
 * rule wins; otherwise the code's category explains the kind of error.
 */
function explain(message, hint, code) {
    const rule = rules.find(r => r.regex.test(message));
    const kind = category(code);
    return {
        rule,
        category: kind,
        explanation: rule?.explanation ?? kind?.explanation,
        // Generic compiler hints add noise next to a specific explanation.
        hint: hint && !(rule && genericHints.has(hint)) ? hint : undefined
    };
}

/**
 * Quick fixes for one diagnostic. Works on plain text so it can be tested
 * without VS Code. Returns edits as { title, line, start, end, text }.
 */
function quickFixes(message, lines, line) {
    const { rule } = explain(message); if (!rule?.fixes) return [];
    const text = lines[line] ?? '', fixes = [];
    for (const fix of rule.fixes) {
        if (fix === 'add-safe-main') {
            for (let i = 0; i < lines.length; i++) {
                const m = /^(\s*)(unsafe\s+)?fn\s+main\s*\(/.exec(lines[i]);
                if (!m) continue;
                // With inferred effects a plain `fn main` is checked as safe; only an explicit unsafe marker needs removing.
                if (m[2]) fixes.push({ title: 'Remover unsafe de main (a entrada precisa ser segura)', line: i, start: m[1].length, end: m[1].length + m[2].length, text: '' });
                else fixes.push({ title: 'Declarar como safe fn main', line: i, start: m[1].length, end: m[1].length, text: 'safe ' });
                break;
            }
        } else if (fix === 'let-to-own') {
            const m = /^(\s*)let(\s+[A-Za-z_]\w*\s*:)/.exec(text);
            if (m) fixes.push({ title: 'Trocar let por own (esta variável é dona do recurso)', line, start: m[1].length, end: m[1].length + 3, text: 'own' });
        } else if (fix === 'val-to-let') {
            const name = /reatribuído:\s*([A-Za-z_]\w*)/.exec(message)?.[1];
            for (let i = line; i >= 0; i--) {
                const m = new RegExp(`^(\\s*)val(\\s+${name || '[A-Za-z_]\\w*'}\\s*:)`).exec(lines[i]);
                if (m) { fixes.push({ title: `Declarar ${name || 'a variável'} com let (permite mudar)`, line: i, start: m[1].length, end: m[1].length + 3, text: 'let' }); break; }
            }
        } else if (fix === 'annotate-closure-param') {
            const name = /deduzir o tipo de ([A-Za-z_]\w*)/.exec(message)?.[1];
            if (!name) continue;
            // `(a, b) => ...`: annotate inside the list; bare `x => ...`: add the parentheses too.
            const inList = new RegExp(`([(,]\\s*)${name}(\\s*)(?=[,)][^=]*=>|\\)\\s*=>)`).exec(text);
            const bare = new RegExp(`(^|[^\\w(,\\s]\\s*|[=(,]\\s*)\\b${name}(\\s*)=>`).exec(text);
            if (inList) {
                const start = inList.index + inList[1].length;
                fixes.push({ title: `Anotar ${name} como int (troque se for outro tipo)`, line, start, end: start + name.length, text: `${name}: int` });
            } else if (bare) {
                const start = bare.index + bare[1].length;
                fixes.push({ title: `Anotar ${name} como int (troque se for outro tipo)`, line, start, end: start + name.length, text: `(${name}: int)` });
            }
        } else if (fix === 'wrap-unsafe') {
            const indent = /^\s*/.exec(text)[0], body = text.slice(indent.length);
            if (body.trim()) fixes.push({ title: 'Envolver esta linha em unsafe { }', line, start: 0, end: text.length, text: `${indent}unsafe { ${body.trimEnd()} }` });
        }
    }
    return fixes;
}

module.exports = { guide, keywordMarkdown, helpWords, explain, category, quickFixes, commandLink };
