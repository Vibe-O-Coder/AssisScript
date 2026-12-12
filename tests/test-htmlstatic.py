"""Exercise the importer and committed HTDL store with byte-level fixtures."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
SUFFIX = ".exe" if os.name == "nt" else ""
COMPILER = Path(os.environ.get("ASSIS_BIN", ROOT / "bin" / ("assis" + SUFFIX))).resolve()
DRIVER = """
import "std/htmlstatic.assis";
safe fn main():int{
    own source:*byte=alloc<byte>(65537);own chunk:*byte=alloc<byte>(4096);
    let total:int=0;
    while(true){
        val n:int=read_bytes(chunk,4096);
        if(n<0 || n>65537-total){return 2;}
        if(n==0){break;}
        for(let i:int=0;i<n;i++){source[total+i]=chunk[i];}total+=n;
    }
    val cap:int=CAPACITY;
    own imported:htmlstatic::Candidate=try_new htmlstatic::Candidate(slice_of(source,0,total),cap);
    if(imported==null){return 2;}
    if(imported.status()!=0){print("conversion",imported.status());return 0;}
    own store:documents::Store=try_new documents::Store(8000000,4000,65536);
    if(store==null){return 2;}
    assert(htdl::load_catalog(store,1,utf8("<div type=document version=0.1 lang=en><div type=head><div type=title>Old</div></div><div type=body></div></div>")).code==0);
    val loaded:htdl::Diagnostic=htdl::load_catalog(store,2,imported.content());
    assert(!store.has_candidate());
    if(loaded.code!=0){
        assert(store.active_document().instance()==1);
        print("catalog",loaded.code);return 0;
    }
    assert(store.active_document().instance()==2);
    assert(write_bytes(1,imported.content(),len(imported.content()))==len(imported.content()));
    return 0;
}
"""
PREFIX = b"<html><head><title>Title</title></head><body>"
SUFFIX_HTML = b"</body></html>"


class StaticHTML(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="assis-htmlstatic-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.binaries = {}
        for mode, flags in (("optimized", []), ("reference", ["--no-opt"])):
            for cap in (262144, 16):
                base = Path(cls.temp.name) / f"{mode}-{cap}"
                source = base.with_suffix(".assis")
                source.write_text(DRIVER.replace("CAPACITY", str(cap)), encoding="utf-8")
                binary = base.with_name(base.name + SUFFIX)
                result = subprocess.run([COMPILER, "build", source, "--safe", "-o", binary, *flags],
                                        cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
                if result.returncode != 0:
                    raise AssertionError(result.stderr.decode(errors="replace"))
                cls.binaries[mode, cap] = binary

    def check(self, html, expected, cap=262144, prefix=False):
        for mode in ("optimized", "reference"):
            with self.subTest(mode=mode):
                result = subprocess.run([self.binaries[mode, cap]], input=html, capture_output=True, timeout=15)
                self.assertEqual((result.returncode, result.stderr), (0, b""))
                output = result.stdout.replace(b"\r\n", b"\n")
                if prefix:
                    self.assertTrue(output.startswith(expected), output)
                else:
                    self.assertEqual(output, expected)

    def test_preserves_catalog_types_attributes_and_utf8(self):
        html = ('\ufeff<!DOCTYPE HTML><HTML lang=\'pt-BR\'><HEAD><TITLE>Guia</TITLE></HEAD><BODY>'
                '<H2 id="inicio">Café &amp; leitura</H2><!-- note -->'
                '<A HREF="#inicio">Voltar</A><OL><LI><P>Um <SPAN>item</SPAN></P></LI></OL>'
                '</BODY></HTML>')
        expected = ('<div type=document version=0.1 lang="pt-BR"><div type=head><div type=title>Guia</div></div>'
                    '<div type=body><div type=heading level=2 id="inicio">Café &amp; leitura</div>'
                    '<div type=link href="#inicio">Voltar</div><div type=list ordered=true>'
                    '<div type=item><div type=paragraph>Um <div type=text>item</div></div></div>'
                    '</div></div></div>')
        self.check(html.encode(), expected.encode())

    def test_refuses_active_markup_external_navigation_and_malformed_source(self):
        for body in (b'<script>example</script>', b'<p onclick="test">Text</p>',
                     b'<a href="https://example.invalid/">External</a>',
                     b'<p id="a" id="b">Duplicate</p>', b'<ul></ol>',
                     b'<p>\xff</p>', b'<!-- truncated'):
            with self.subTest(body=body):
                self.check(PREFIX + body + SUFFIX_HTML, b"conversion 1\n")
        self.check(PREFIX + b"<p>Missing close", b"conversion 1\n")

    def test_catalog_failure_preserves_active_document(self):
        for body in (b'<p id="a">First</p><p id="a">Second</p>',
                     b'<p>&unknown;</p>', b'<ol><p>Wrong parent</p></ol>'):
            with self.subTest(body=body):
                self.check(PREFIX + body + SUFFIX_HTML, b"catalog ", prefix=True)

    def test_source_output_and_depth_limits(self):
        self.check(b" " * 65537, b"conversion 2\n")
        self.check(PREFIX + b"<p>Text</p>" + SUFFIX_HTML, b"conversion 2\n", cap=16)
        self.check(PREFIX + b"<div>" * 48 + b"</div>" * 48 + SUFFIX_HTML, b"conversion 2\n")


if __name__ == "__main__":
    unittest.main(verbosity=2)
