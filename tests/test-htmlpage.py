"""Convert real-world HTML and CSS into HTDL 0.3 and FluxStyle 0.3, then load both."""
import os
from pathlib import Path
import random
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
SUFFIX = ".exe" if os.name == "nt" else ""
COMPILER = Path(os.environ.get("ASSIS_BIN", ROOT / "bin" / ("assis" + SUFFIX))).resolve()
DRIVER = (ROOT / "tests" / "fixtures" / "htmlpage-driver.assis").read_text(encoding="utf-8")

SAMPLE_CSS = (b"p{color:red;padding:1em;margin:-3px;font:bold 12pt/1.5 serif;text-align:justify}"
              b" .row{display:flex;gap:4px} .g{display:grid;grid-template-columns:repeat(3,1fr)}"
              b" #x{transform:rotate(370deg)} a:hover{color:blue} @media print{p{color:green}}"
              b" .h{display:none}")
SAMPLE_HTML = ('<html lang=pt-BR><title>T &amp; U</title><body><h1 id=x>Oi</h1>'
               '<p>Um <b>dois</b> <a href="/a b">três</a> <a href="javascript:go()">x</a></p>'
               '<div class=row><span>a</span><span>b</span></div><div class=g><p>1<p>2<p>3</div>'
               '<p class=h>oculto</p><p hidden>oculto2</p><script>alert(1)</script>'
               '<img src="http://e.com/i.png" alt="foto"><ul><li>x<li>y</ul>'
               '<table><caption>C</caption><tr><th>h<td colspan=2>d</table>'
               '<p>a&nbsp;b &copy; &#x1F600;</p><pre>\n  code</pre>'
               '<time datetime="2026-12-15">hoje</time><abbr title="HyperText">HTML</abbr>').encode()

TAGS = ("html head title body div p span main section header footer nav a ul li ol h1 h2 h3 h4 h5 h6 "
        "article aside em i strong b code kbd mark small sub sup abbr time br hr img pre blockquote q cite "
        "table caption thead tbody tfoot tr td th dl dt dd details summary form label button input select "
        "option textarea script style noscript template iframe svg video audio picture meta link xmp wbr "
        "font center custom-el").split()
ATTRS = ('id="a"', 'id="b1"', 'class="c d"', 'class=e', 'href="/x"', 'href="http://h.com/q?a=1&b=2"',
         'href="#a"', 'href="javascript:x"', 'href="//cdn.com/z"', 'href="rel/p.html"', 'src="i.png"',
         'src="data:x"', 'data-src="//l.com/x.jpg"', 'alt="Alt <x> &amp;"', 'title="T"',
         'datetime="2024-02-30"', 'datetime="2024-01-05T10:20Z"', 'colspan=3', 'rowspan=0',
         'colspan=5000', 'style="color:red;display:flex;gap:2px"', 'style="display:none"', 'hidden',
         'aria-label="L"', 'lang=fr', 'name=description', 'content="desc"', 'media=print',
         'style="margin:-4px;padding:1em;transform:rotate(370deg) scale(40)"')
TEXTS = ('hello', '  ', '\n', '&amp;', '&lt;', '&#0;', '&#x110000;', '&#55296;', '&nbsp;', '&copy',
         '&bogus;', '<', '>', '"', '\x00', '\x01', 'é', '€', 'text with   spaces', '<!-- c -->',
         '<!doctype x>', '<?php x ?>', '</>', '<a', '</ p>', '<br/>', '</br>')
CSS = ('p{color:blue}', '.c{background:#fff;border:1px solid red}', 'div > span:first-child{font-weight:bold}',
       '#a{width:10px !important}', 'a:hover{color:red}', '@media screen{p{color:red}}', '*{margin:0}',
       'ul li:not(.x){padding:2px 3px}', '[id]{opacity:.5}', 'x{font:12px/1.2 a}', 'td{text-align:justify}',
       '.d{display:grid;grid-template-columns:repeat(3,1fr)}', '}}}{{{', 'p{color:rgb(1,2,3,0.5)}')


def soup(seed):
    rng = random.Random(seed)
    budget = [0]

    def gen(depth):
        out = []
        for _ in range(rng.randint(0, 9)):
            if budget[0] > 1500:
                break
            budget[0] += 1
            k = rng.random()
            if k < 0.35 or depth > 20:
                out.append(rng.choice(TEXTS))
            elif k < 0.4:
                out.append("<style>" + rng.choice(CSS) + "</style>")
            else:
                tag = rng.choice(TAGS)
                out.append(f"<{tag} {' '.join(rng.sample(ATTRS, rng.randint(0, 3)))}>")
                out.extend(gen(depth + 1))
                if rng.random() < 0.7:
                    out.append(f"</{rng.choice((tag, tag, tag, rng.choice(TAGS)))}>")
        return out

    data = rng.choice(CSS).encode() + b"\0" + "".join(gen(0)).encode()
    if rng.random() < 0.2:
        data += bytes(rng.randrange(256) for _ in range(rng.randint(0, 200)))
    return data


class HTMLPage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="assis-htmlpage-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.binaries = {}
        for mode, flags in (("optimized", []), ("reference", ["--no-opt"])):
            for cap in (8388608, 64):
                base = Path(cls.temp.name) / f"{mode}-{cap}"
                source = base.with_suffix(".assis")
                source.write_text(DRIVER.replace("CAPACITY", str(cap)), encoding="utf-8")
                binary = base.with_name(base.name + SUFFIX)
                result = subprocess.run([COMPILER, "build", source, "--safe", "-o", binary, *flags],
                                        cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
                if result.returncode != 0:
                    raise AssertionError(result.stderr.decode(errors="replace"))
                cls.binaries[mode, cap] = binary

    def run_page(self, css, html, cap=8388608):
        outputs = []
        for mode in ("optimized", "reference"):
            result = subprocess.run([self.binaries[mode, cap]], input=css + b"\0" + html,
                                    capture_output=True, timeout=60)
            self.assertEqual((result.returncode, result.stderr), (0, b""))
            outputs.append(result.stdout.replace(b"\r\n", b"\n"))
        self.assertEqual(outputs[0], outputs[1])
        return outputs[0]

    def valid(self, css, html):
        """Both files load: the HTDL in the catalog, the FS as a program on every element."""
        output = self.run_page(css, html)
        self.assertTrue(output.startswith(b"ok "), output[:400])
        head, rest = output.split(b"\n", 1)
        document, _, style = rest.partition(b"\n--fluxstyle--\n")
        return [int(x) for x in head.split()[1:]], document.decode(), style.decode()

    def test_sample_page_and_style(self):
        counts, document, style = self.valid(SAMPLE_CSS, SAMPLE_HTML)
        self.assertEqual(counts[2], 3)  # two hidden paragraphs and the script
        self.assertTrue(document.startswith('<div type=document version=0.3 lang="pt-BR"><div type=head>'
                                            '<div type=title>T &amp; U</div><div type=presentation '
                                            'src="page.fs" language=fluxstyle></div></div>'))
        for part in ('<div type=heading id="x" class="fs0" level=1>Oi</div>',
                     'href="https://example.com/a%20b">três</div>',
                     '<div type=image src="https://e.com/i.png" alt="foto"></div>',
                     '<div type=list ordered=false><div type=item><div type=paragraph>x</div></div>',
                     '<div type=caption>C</div><div type=row><div type=header-cell>h</div>'
                     '<div type=cell columns=2>d</div>',
                     'a b © 😀', '<div type=preformatted>  code</div>',
                     '<div type=time datetime="2026-12-15">hoje</div>',
                     '<div type=abbreviation expansion="HyperText">HTML</div>'):
            self.assertIn(part, document)
        for gone in ("oculto", "alert", "javascript"):
            self.assertNotIn(gone, document)
        self.assertTrue(style.startswith("fluxstyle 0.3;\n"))
        for part in ("rotate: 10;", "padding: 16px;", "color: #ff0000ff;", "fontSize: 16px;",
                     "fontWeight: 700;", "textAlign: start;", "lineHeight: 1.5;",
                     "children: row(gap: 4px);", "children: grid(columns: 3);"):
            self.assertIn(part, style)
        self.assertNotIn("#0000ff", style)  # :hover is not a static state
        self.assertNotIn("#008000", style)  # print media does not apply on screen

    def test_cascade_order_specificity_and_inline_style(self):
        css = b"p{color:#010101} .a{color:#020202} #i{color:#030303} p{color:#040404} .b{color:#050505!important}"
        html = (b'<p>one</p><p class=a>two</p><p class=a id=i>three</p>'
                b'<p class="a b" id=i style="color:#060606">four</p><p style="color:#070707">five</p>')
        _, document, style = self.valid(css, html)
        classes = {}
        for line in style.splitlines()[1:]:
            name, _, body = line.partition(" { ")
            classes[name.split(".")[1]] = body
        def colour(word):
            start = document.index(">" + word + "<")
            tag = document.rindex("<div type=paragraph", 0, start)
            names = document[tag:start].split('class="')[1].split('"')[0].split()
            return [classes[n] for n in names if "color:" in classes[n]][0]
        self.assertIn("#040404ff", colour("one"))
        self.assertIn("#020202ff", colour("two"))
        self.assertIn("#030303ff", colour("three"))
        self.assertIn("#050505ff", colour("four"))
        self.assertIn("#070707ff", colour("five"))

    def test_broken_markup_is_repaired_like_a_browser(self):
        html = (b"<title>x</title><p>one<p>two<ul><li>a<li>b</ul><table>stray<tr><td>c<td>d"
                b"</tr><form><tr><td>e</td></tr></form></table><b><i>mixed</b> end</i>"
                b"<p>caf\xc3\xa9 \xff &amp &unknown; &#0; &lt;tag&gt;</p><div><h2>head</h2><p>after</div>")
        _, document, _ = self.valid(b"", html)
        for part in ('<div type=paragraph>one</div><div type=paragraph>two</div>',
                     '<div type=paragraph>stray</div><div type=table>',
                     '<div type=cell>c</div><div type=cell>d</div></div><div type=row><div type=cell>e</div>',
                     'café � &amp; &amp;unknown; � &lt;tag&gt;',
                     '<div type=heading level=2>head</div>'):
            self.assertIn(part, document)

    def test_many_styles_and_deep_nesting_stay_within_limits(self):
        css = b"".join(b".c%d{padding:%dpx;color:#%06x}" % (i, i, i * 997) for i in range(400))
        html = b"".join(b'<p class=c%d>t%d</p>' % (i, i) for i in range(400))
        counts, _, style = self.valid(css, html)
        self.assertEqual(counts[3], 60)  # every one of FluxStyle's 60 style blocks is used
        self.assertGreater(counts[6], 0)
        self.assertEqual(style.count("style ."), 60)
        for html in (b"<div>" * 400 + b"deep", b"<table><tr><td>" * 130 + b"x",
                     b"<ul><div>" * 130 + b"x", b"<span><b>" * 3000 + b"x"):
            counts, document, _ = self.valid(b"", html)
            self.assertEqual(counts[0], counts[1])
            self.assertIn(">x<" if b"x" in html[-1:] else ">deep<", document)

    def test_addresses(self):
        html = (b'<a href="page.html">r</a><a href="/root?q=a b">s</a><a href="//cdn.net/x">p</a>'
                b'<a href="HTTP://UP.com/">u</a><a href="mailto:a@b">m</a><a href="#nowhere">f</a>'
                b'<img src="data:image/png;base64,AA" data-src="/lazy.png" alt="l"><img src="x.png">')
        _, document, _ = self.valid(b"", html)
        for part in ('href="page.html">r', 'href="https://example.com/root?q=a%20b">s',
                     'href="https://cdn.net/x">p', 'href="https://UP.com/">u',
                     'src="https://example.com/lazy.png" alt="l"', 'src="x.png" alt=""'):
            self.assertIn(part, document)
        self.assertNotIn("mailto", document)
        self.assertIn("href=\"#nowhere\">f", document)

    def test_capacity(self):
        self.assertEqual(self.run_page(b"", b"<p>" + b"text " * 100, cap=64), b"conversion 2\n")

    def test_random_tag_soup(self):
        for seed in range(80):
            with self.subTest(seed=seed):
                data = soup(seed)
                css, _, html = data.partition(b"\0")
                self.valid(css, html)


if __name__ == "__main__":
    unittest.main(verbosity=2)
