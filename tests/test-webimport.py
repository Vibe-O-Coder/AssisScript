"""std/webimport: HTML tolerante -> HTDL 0.2 e CSS -> FluxStyle 0.2.

Toda saída é conferida pelo próprio catálogo HTDL (load_catalog) e pelo
compilador FluxStyle (Program), além das comparações exatas.
"""
import os
import random
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SUFFIX = ".exe" if os.name == "nt" else ""
COMPILER = Path(os.environ.get("ASSIS_BIN", ROOT / "bin" / ("assis" + SUFFIX))).resolve()
DRIVER = ROOT / "tests" / "fixtures" / "webimport-driver.assis"

HEAD = '<div type=document version="0.2" lang="und"><div type=head><div type=title>T</div></div>'


class Result:
    def __init__(self, raw):
        text = raw.decode("utf-8")
        self.htdl, rest = text.split("\n--FS--\n", 1)
        self.fs, tail = rest.split("--END--\n", 1)
        self.lines = {}
        for line in tail.splitlines():
            key, _, value = line.partition(" ")
            self.lines[key] = value.split()
        self.report = [int(x) for x in self.lines["report"]]

    @property
    def body(self):
        start = self.htdl.index("<div type=body")
        return self.htdl[start:-len("</div>")]


class WebImport(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="assis-webimport-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.binary = Path(cls.temp.name) / ("driver" + SUFFIX)
        result = subprocess.run([COMPILER, "build", DRIVER, "--safe", "-o", cls.binary], cwd=ROOT,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=180)
        if result.returncode != 0:
            raise AssertionError(result.stderr.decode(errors="replace"))

    def run_page(self, html, css=None, base=None):
        args = [self.binary]
        if css is not None or base is not None:
            path = "-"
            if css is not None:
                path = Path(self.temp.name) / "style.css"
                path.write_text(css, encoding="utf-8")
            args.append(str(path))
        if base is not None:
            args.append(base)
        data = html.encode("utf-8") if isinstance(html, str) else html
        result = subprocess.run(args, input=data, capture_output=True, timeout=60)
        self.assertEqual((result.returncode, result.stderr), (0, b""), result.stdout[-400:])
        page = Result(result.stdout.replace(b"\r\n", b"\n"))
        self.assertEqual(page.lines["status"], ["0"])
        self.assertEqual(page.lines["htdl"][0], "0", page.htdl)
        if page.fs:
            self.assertEqual(page.lines["fs"][0], "0", page.fs)
        return page

    def body(self, inner, **kw):
        return self.run_page("<title>T</title>" + inner, **kw).body

    # ------------------------------------------------------------ HTML

    def test_document_head_and_language(self):
        page = self.run_page('﻿<!DOCTYPE html><HTML LANG="pt-BR"><head><title> Guia\n &amp; café </title>'
                             '<meta name="description" content="Resumo  da página"></head><body><p>Oi</body>')
        self.assertEqual(page.htdl, '<div type=document version="0.2" lang="pt-BR"><div type=head>'
                         '<div type=title>Guia &amp; café</div><div type=meta name=description content="Resumo da página">'
                         '</div></div><div type=body><div type=paragraph>Oi</div></div></div>')

    def test_title_falls_back_to_first_heading(self):
        page = self.run_page("<body><h2>x</h2><h1>Principal <b>!</b></h1>")
        self.assertIn("<div type=title>Principal !</div>", page.htdl)
        self.assertIn("<div type=title>Untitled</div>", self.run_page("<p>sem título").htdl)

    def test_implied_end_tags(self):
        self.assertEqual(self.body("<p>um<p>dois<div>bloco</div>solto<ul><li>a<li>b</ul>"),
                         '<div type=body><div type=paragraph>um</div><div type=paragraph>dois</div>'
                         '<div type=container><div type=paragraph>bloco</div></div><div type=paragraph>solto</div>'
                         '<div type=list><div type=item><div type=paragraph>a</div></div>'
                         '<div type=item><div type=paragraph>b</div></div></div></div>')

    def test_stray_and_misnested_tags(self):
        self.assertEqual(self.body("</div></p><p><b>negrito <i>dois</b> fim</i></span>"),
                         '<div type=body><div type=paragraph><div type=strong>negrito <div type=emphasis>dois</div>'
                         '</div> fim</div></div>')

    def test_tables_without_closing_tags(self):
        self.assertEqual(self.body("<table><caption>Preços<tr><th>Item<th>Valor<tr><td>Café<td colspan=2>3"
                                   "</table><table><td>solto</table>"),
                         '<div type=body><div type=table><div type=caption>Preços</div><div type=row>'
                         '<div type=header-cell>Item</div><div type=header-cell>Valor</div></div><div type=row>'
                         '<div type=cell>Café</div><div type=cell columns=2>3</div></div></div>'
                         '<div type=table><div type=row><div type=cell>solto</div></div></div></div>')

    def test_entities_and_bad_bytes(self):
        page = self.run_page(b"<p>&copy; &#x41;&#66;&nbsp;&eacute; &bogus; &#128; a&b &lt;x&gt; \xff fim")
        self.assertIn("© AB é &amp;bogus; € a&amp;b &lt;x&gt; � fim", page.body)

    def test_inline_mapping(self):
        self.assertEqual(self.body("<p><em>a</em><cite>b</cite><strong>c</strong><b>d</b><code>e</code>"
                                   "<kbd>f</kbd><small>g</small><br><abbr>h</abbr>"),
                         '<div type=body><div type=paragraph><div type=emphasis>a</div><div type=emphasis>b</div>'
                         '<div type=strong>c</div><div type=strong>d</div><div type=code>e</div><div type=code>f</div>'
                         'g<div type=break></div>h</div></div>')

    def test_blocks_inside_inline_are_lifted(self):
        self.assertEqual(self.body('<a href="#x">ir<div>bloco</div></a><span>s<ul><li>i</ul></span>'),
                         '<div type=body><div type=paragraph>ir</div><div type=container><div type=paragraph>bloco</div></div>'
                         '<div type=paragraph>s</div><div type=list><div type=item><div type=paragraph>i</div></div></div></div>')

    def test_dropped_and_hidden(self):
        page = self.run_page('<title>T</title><script>alert(1)</script><style>p{}</style><p>a<iframe src=x></iframe>'
                             '<svg><text>no</text></svg><video>no</video><div hidden>x</div>'
                             '<input type=hidden name=h><p style="display:none">y<template><p>z</template><p>fim')
        self.assertEqual(page.body, '<div type=body><div type=paragraph>a</div><div type=paragraph>fim</div></div>')
        self.assertGreaterEqual(page.report[1], 4)
        self.assertEqual(page.report[2], 3)

    def test_addresses(self):
        page = self.run_page('<title>T</title><p><a href="javascript:alert(1)">js</a> <a href="HTTP://Ex.ORG/a b">h</a> '
                             '<a href="/doc">abs</a> <a href="//cdn.org/x">proto</a> <a href="#ok">frag</a> '
                             '<a href="#1bad">bad</a> <a href="rel/x.html?q=1">rel</a> <img src="data:x" alt="dado">',
                             base="https://site.org/")
        self.assertEqual(page.body,
                         '<div type=body><div type=paragraph>js <div type=link href="https://ex.org/a%20b">h</div> '
                         '<div type=link href="https://site.org/doc">abs</div> <div type=link href="https://cdn.org/x">proto</div> '
                         '<div type=link href="#ok">frag</div> bad <div type=link href="rel/x.html?q=1">rel</div> dado</div></div>')
        self.assertNotIn("site.org", self.body('<a href="/doc">abs</a>'))

    def test_attributes_ids_classes_and_data(self):
        self.assertEqual(self.body('<div id=a class="x 1y x z_" data-k="v" data-Bad=1 onclick="no()">'
                                   '<p id=a>dup<p id="b c">esp</div>'),
                         '<div type=body><div type=container id="a" class="x x z_" data-k="v" data-bad="1">'
                         '<div type=paragraph>dup</div><div type=paragraph>esp</div></div></div>')

    def test_forms(self):
        body = self.body('<form action=/go><label for=n>Nome</label><input id=n name=n placeholder="Seu nome">'
                         '<label>Idade <input type=number name=n></label><input type=checkbox name=c checked>'
                         '<input type=radio name=r><select name=s><option>Um<option value=2 selected>Dois'
                         '<option selected>Três</select><textarea name=t>oi</textarea>'
                         '<button>Enviar</button><input type=reset></form><form><input name=n></form>')
        self.assertEqual(body,
                         '<div type=body><div type=form><div type=paragraph>Nome</div>'
                         '<div type=input id="n" kind=text a11y-label="Nome" name="n" placeholder="Seu nome"></div>'
                         '<div type=paragraph>Idade </div><div type=input kind=number a11y-label="Idade"></div>'
                         '<div type=input kind=checkbox a11y-label="c" name="c" checked=true></div>'
                         '<div type=select a11y-label="s" name="s"><div type=option>Um</div>'
                         '<div type=option value="2" selected=true>Dois</div><div type=option>Três</div></div>'
                         '<div type=textarea a11y-label="t" name="t">oi</div><div type=button action=submit>Enviar</div>'
                         '<div type=button>Reset</div></div><div type=form>'
                         '<div type=input kind=text a11y-label="n" name="n"></div></div></div>')

    def test_details_figure_pre_quote(self):
        self.assertEqual(self.body('<details open><p>corpo</p></details><figure><img src=a.png alt=A>'
                                   '<figcaption>Legenda</figcaption></figure><pre>  a\n <b>b</b></pre>'
                                   '<blockquote cite="https://x.org/q"><p>citação</blockquote><hr><figure> <figcaption>só</figcaption></figure>'),
                         '<div type=body><div type=details open=true><div type=summary>Details</div>'
                         '<div type=paragraph>corpo</div></div><div type=figure><div type=image src="a.png" alt="A"></div>'
                         '<div type=caption>Legenda</div></div><div type=preformatted>  a\n b</div>'
                         '<div type=quote cite="https://x.org/q"><div type=paragraph>citação</div></div>'
                         '<div type=separator></div><div type=figure><div type=caption>só</div>'
                         '<div type=paragraph></div></div></div>')

    def test_landmarks(self):
        self.assertEqual(self.body('<header><main>a</main></header><main>b</main><main>c</main>'
                                   '<nav aria-label="Menu"><a href=#x>x</a></nav>'),
                         '<div type=body><div type=header><div type=container><div type=paragraph>a</div></div></div>'
                         '<div type=main><div type=paragraph>b</div></div><div type=container><div type=paragraph>c</div>'
                         '</div><div type=nav a11y-label="Menu"><div type=paragraph><div type=link href="#x">x</div>'
                         '</div></div></div>')

    def test_limits(self):
        result = subprocess.run([self.binary], input=b"<p>" + b"a" * (4 * 1024 * 1024), capture_output=True, timeout=60)
        self.assertEqual(result.stdout.strip(), b"load 1")
        deep = "<div>" * 3000 + "fundo" + "</div>" * 3000
        self.assertIn("fundo", self.body(deep))

    def test_random_tag_soup_is_always_valid(self):
        tags = ("html head body title div p span h1 h3 main section header footer nav article aside a ul ol li dl dt "
                "dd em b code small label br hr blockquote pre table caption tbody tr td th figure figcaption details "
                "summary select option textarea img input button form iframe svg script style xmp custom-el").split()
        attrs = ['id="a"', 'class="c d"', 'href="#a"', 'href="/x"', 'href="http://e.org"', 'src="i.png"', 'alt="p"',
                 'name="n"', 'type=checkbox', 'type=submit', 'colspan=3', 'for=a', 'hidden', 'open', 'selected',
                 'style="color:red;display:flex"', 'data-x="1"', 'aria-label="L"']
        words = ["texto", "&amp;", "<", ">", "é", "  ", "\n", "a&b", "&#0;"]
        rng = random.Random(20261216)
        for n in range(40):
            parts = []
            for _ in range(rng.randint(1, 50)):
                r = rng.random()
                if r < 0.45:
                    parts.append("<%s %s>" % (rng.choice(tags), " ".join(rng.sample(attrs, rng.randint(0, 3)))))
                elif r < 0.7:
                    parts.append("</%s>" % rng.choice(tags))
                else:
                    parts.append(rng.choice(words))
            with self.subTest(case=n):
                self.run_page("".join(parts), css="div{display:flex} .c{color:#123} #a p{padding:2px}")

    # ------------------------------------------------------------- CSS

    def test_specificity_important_inline_and_order(self):
        css = ("p { color: red } .a { color: green } #i { color: blue } p.a { color: #111 }"
               " .b { color: #222 !important } #i.b { color: #333 } .c { color: #444 } .c { color: #555 }")
        page = self.run_page('<title>T</title><p class=a>1<p id=i class=a>2<p id=i2 class="a b" style="color:#999">3'
                             '<p class=c style="color: #666 !important">4<p class=c>5', css=css)
        self.assertEqual(page.fs, "fluxstyle 0.2;\nstyle .css_1 { color: #111111; }\nstyle .css_2 { color: #0000ff; }\n"
                         "style .css_3 { color: #222222; }\nstyle .css_4 { color: #666666; }\n"
                         "style .css_5 { color: #555555; }\n")
        self.assertIn('class="a css_2"', page.body)

    def test_selectors(self):
        css = ("ul > li:first-child { color: #010101 } li + li { color: #020202 } li ~ .z { color: #030303 }"
               " div p:not(.x) { color: #040404 } [data-k] { color: #050505 } a[href^='#'] { color: #060606 }"
               " input[type=checkbox]:checked { width: 20px } *.q { color: #070707 } section :last-child { color: #080808 }"
               " li:hover { color: red } p::before { color: red } :is(p) { color: red }")
        body = self.run_page('<title>T</title><ul><li>a<li>b<li class=z>c</ul><div><p>d<p class=x>e</div>'
                             '<p data-k=1>f<p><a href="#y">g</a></p><form><input type=checkbox name=k checked></form>'
                             '<span class=q>h</span><section><p>i<p>j</section>', css=css)
        expected = ["#010101", "#020202", "#030303", "#040404", "#050505", "#060606", "width: 20px", "#070707", "#080808"]
        for value in expected:
            self.assertIn(value, body.fs)
        self.assertNotIn("#ff0000", body.fs)
        self.assertEqual(body.report[3], 12)

    def test_media_vars_comments_and_inheritance(self):
        css = ("/* {p{color:red}} */ :root { --main: #abcdef; --pad: var(--unit, 7px) }"
               " [data-theme=dark] { --main: #000000 }"
               " body { color: var(--main); font-size: 20px; line-height: 30px }"
               " .box { padding: var(--pad) } h1 { font-size: 2em }"
               " @media print { body { color: red } } @media (max-width: 600px) { .box { width: 1px } }"
               " @media screen and (min-width: 768px) { .box { max-width: 50em } } @supports (display: grid) { .box { radius: 1px } }"
               " @font-face { font-family: x } @import url(x.css);")
        page = self.run_page('<title>T</title><body><div class=box><h1>t</h1><p>x</div>', css=css)
        self.assertEqual(page.fs,
                         "fluxstyle 0.2;\nstyle .css_1 { color: #abcdef; fontSize: 20px; lineHeight: 1.5; }\n"
                         "style .css_2 { padding: 7px; color: #abcdef; fontSize: 20px; maxWidth: 1000px; lineHeight: 1.5; }\n"
                         "style .css_3 { color: #abcdef; fontSize: 40px; lineHeight: 0.75; }\n")

    def test_values(self):
        css = (".a { background: url(x.png) no-repeat rgb(10 20 30 / 50%); color: hsl(0, 100%, 50%); opacity: 150% }"
               ".b { border: 2px solid rebeccapurple; border-radius: 8px 2px; margin: 4px 8px; padding: 1rem }"
               ".c { display: flex; flex-direction: column; gap: 6px; align-items: center; justify-content: space-around }"
               ".d { display: grid; grid-template-columns: 1fr 2fr [x] 1fr; overflow: hidden; flex: 2 }"
               ".e { font: italic bold 12pt/1.4 serif; text-align: right; min-width: 10px; max-height: 3em }"
               ".f { width: 50%; color: currentColor; float: left; border: none; font-weight: 1000 }")
        page = self.run_page('<title>T</title><div class=a>a</div><div class=b>b</div><div class=c>c</div>'
                             '<div class=d>d</div><div class=e>e</div><div class=f>f</div>', css=css)
        self.assertEqual(page.fs,
                         "fluxstyle 0.2;\n"
                         "style .css_1 { background: #0a141e80; color: #ff0000; opacity: 1; }\n"
                         "style .css_2 { padding: 16px; radius: 8px; margin: 4px; borderWidth: 2px; borderColor: #663399; }\n"
                         "style .css_3 { children: column(gap: 6px); align: center; justify: spaceAround; }\n"
                         "style .css_4 { children: grid(columns: 3, gap: 0px); overflow: clip; grow: 2; }\n"
                         "style .css_5 { fontSize: 16px; fontWeight: 700; textAlign: end; minWidth: 10px; maxHeight: 48px; lineHeight: 1.4; }\n"
                         "style .css_6 { fontWeight: 900; borderWidth: 0px; }\n")
        self.assertEqual(page.report[5], 3)

    def test_row_needs_widths_and_inline_keeps_color_only(self):
        css = (".r { display: flex } .r > * { width: 100px } .s { display: flex } p span { color: #121212; padding: 4px;"
               " font-weight: bold; background: #eeeeee }")
        page = self.run_page('<title>T</title><div class=r><div>a</div><div>b</div></div>'
                             '<div class=s><div>a</div>texto</div><p>x <span>y</span>', css=css)
        self.assertEqual(page.fs,
                         "fluxstyle 0.2;\nstyle .css_1 { children: row(gap: 0px); }\nstyle .css_2 { width: 100px; }\n"
                         "style .css_3 { children: column(gap: 0px); }\n"
                         "style .css_4 { background: #eeeeee; color: #121212; fontWeight: 700; }\n")

    def test_style_limit_keeps_most_used(self):
        css = "".join(".k%d { width: %dpx }" % (i, i + 1) for i in range(50)) + ".common { width: 999px }"
        html = "<title>T</title>" + "".join("<div class=k%d>x</div>" % i for i in range(50))
        html += "<div class=common>c</div>" * 5
        page = self.run_page(html, css=css)
        self.assertEqual(page.report[6], 40)
        self.assertEqual(page.report[7], 11)
        self.assertIn("style .css_40 { width: 999px; }", page.fs)
        self.assertEqual(page.htdl.count('css_40"'), 5)

    def test_html_style_without_css_and_display_none(self):
        page = self.run_page('<title>T</title><style>.h { display: none } .v { color: #0f0 }</style>'
                             '<p class=h>escondido<p class=v>visível<link rel=stylesheet href=a.css>')
        self.assertNotIn("escondido", page.htdl)
        self.assertIn('<div type=presentation src="page.fxs" language=fluxstyle></div>', page.htdl)
        self.assertEqual(page.fs, "fluxstyle 0.2;\nstyle .css_1 { color: #00ff00; }\n")
        self.assertEqual(page.report[8], 1)
        self.assertEqual(self.run_page("<p>sem estilo").lines["fs"], ["none"])


if __name__ == "__main__":
    unittest.main()
