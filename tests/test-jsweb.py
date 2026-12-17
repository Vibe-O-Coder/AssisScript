"""JavaScript of real pages to AssisWeb: htmlstatic::Page converts the scripts,
the page compiles to ASV3 and std/webpage runs it against the converted HTDL."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
SUFFIX = ".exe" if os.name == "nt" else ""
COMPILER = Path(os.environ.get("ASSIS_BIN", ROOT / "bin" / ("assis" + SUFFIX))).resolve()

DRIVER = r'''import "std/htmlstatic.assis";
safe fn main():int{
    own source:*byte=alloc<byte>(1048577);own chunk:*byte=alloc<byte>(4096);
    let total:int=0;
    while(true){
        val n:int=read_bytes(chunk,4096);
        if(n<0 || n>1048576-total){return 2;}
        if(n==0){break;}
        for(let i:int=0;i<n;i++){source[total+i]=chunk[i];}total+=n;
    }
    own page:htmlstatic::Page=try_new htmlstatic::Page(slice_of(source,0,total),utf8(""),utf8(""),utf8("pagina.fs"),htmlstatic::page_output_limit());
    if(page==null || page.status()!=0){return 2;}
    own store:documents::Store=try_new documents::Store(64000000,200000,65536);
    if(store==null){return 2;}
    val loaded:htdl::Diagnostic=htdl::load_catalog(store,1,page.content());
    if(loaded.code!=0){print("catalog",loaded.code);}
    print(page.script_name(),page.script_dropped(),page.script_warnings());
    assert(write_bytes(1,page.content(),len(page.content()))==len(page.content()));
    print("");print("--script--");
    assert(write_bytes(1,page.script(),len(page.script()))==len(page.script()));
    return 0;
}
'''

HOST = r'''import "std/webpage.assis";
safe fn show(borrow p:webpage::Page,borrow id:slice<byte>):void{
    val index:int=p.find(id);assert(index>=0);val size:int=p.text_size(index);
    if(size<0){print("(original)");return;}
    own out:*byte=try_alloc<byte>(size+1);assert(out!=null);
    for(let i:int=0;i<size;i++){out[i]=p.text_byte(index,i);}print(slice_of(out,0,size));
}
safe fn console(borrow p:webpage::Page):void{
    for(let e:int=0;e<p.console_count();e++){
        val size:int=p.console_size(e);own out:*byte=try_alloc<byte>(size+1);assert(out!=null);
        for(let i:int=0;i<size;i++){out[i]=p.console_byte(e,i);}print(p.console_level(e),slice_of(out,0,size));
    }
}
safe fn click(borrow mut p:webpage::Page,borrow id:slice<byte>):int{return p.click(p.find(id));}
fn main():int{
    own file:File=file_open(PATH,0);assert(file!=null);
    own code:*byte=try_alloc<byte>(200000);own block:*byte=try_alloc<byte>(4096);assert(code!=null && block!=null);
    let size:int=0;
    while(true){val n:int=file_read(file,block,4096);assert(n>=0 && n<=200000-size);if(n==0){break;}
        for(let i:int=0;i<n;i++){code[size+i]=block[i];}size+=n;}
    own store:documents::Store=try_new documents::Store(32000000,250000,1000);assert(store!=null);
    assert(htdl::load_catalog(store,1,utf8(DOCUMENT)).code==0);
    own p:webpage::Page=try_new webpage::Page(7,11);assert(p!=null && p.is_open());
    val loaded:int=p.load(store.active_document(),slice_of(code,0,size),16,200000,2000);
    if(loaded!=0){print("load",loaded);return 0;}
    assert(p.settle(1000));
    STEPS
    assert(p.settle(1000));print("failure",p.failure());
    return 0;
}
'''

COUNTER = '''<html lang=pt-BR><head><title>Contador</title></head><body>
<h1>Contador</h1>
<p id="count">0</p>
<p>Clique: <button id="add">Somar</button></p>
<button id="reset" onclick="reset()">Zerar</button>
<a id="five" href="#" onclick="count = 5; show(); return false">Cinco</a>
<div role="button" id="card">Cartão</div>
<input id="name" oninput="show()">
<script>
  // Contador comum, sem framework
  let count = 0;
  const label = 'Total: ';
  function show() {
    document.getElementById('count').textContent = `${label}${count} ${count === 1 ? 'clique' : 'cliques'}`;
  }
  function reset() { count = 0; show(); console.log('zerado'); }
  document.getElementById('add').addEventListener('click', () => { count++; show(); });
  document.getElementById('card').onclick = function () { count += 10; show(); };
  document.addEventListener('DOMContentLoaded', show);
</script>
<script src="https://cdn.example.com/lib.js"></script>
</body></html>'''


class JsWeb(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="assis-jsweb-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.dir = Path(cls.temp.name)
        source = cls.dir / "driver.assis"
        source.write_text(DRIVER, encoding="utf-8")
        cls.driver = cls.dir / ("driver" + SUFFIX)
        cls.build(source, cls.driver, "--safe")

    @classmethod
    def build(cls, source, out, *flags):
        result = subprocess.run([COMPILER, "build", source, "-o", out, *flags], cwd=ROOT,
                                capture_output=True, text=True, timeout=300)
        if result.returncode != 0 or result.stderr:
            raise AssertionError(result.stderr + result.stdout)

    def convert(self, html):
        result = subprocess.run([self.driver], input=html.encode(), capture_output=True, timeout=60)
        self.assertEqual((result.returncode, result.stderr), (0, b""))
        head, rest = result.stdout.decode().split("\n", 1)
        document, script = rest.split("\n--script--\n", 1)
        name, dropped, warnings = head.split()
        return document, script, name, int(dropped), int(warnings)

    def run_page(self, html, steps, flags=()):
        document, script, _, _, _ = self.convert(html)
        page = self.dir / "page.assis"
        page.write_text(script, encoding="utf-8")
        code = self.dir / "page.asv3"
        built = subprocess.run([COMPILER, "build", page, "--target", "page-asv2", "-o", code, *flags],
                               cwd=ROOT, capture_output=True, text=True, timeout=120)
        self.assertEqual((built.returncode, built.stderr), (0, ""), script)
        host = self.dir / "host.assis"
        host.write_text(HOST.replace("PATH", json.dumps(str(code))).replace("DOCUMENT", json.dumps(document))
                        .replace("STEPS", steps), encoding="utf-8")
        binary = self.dir / ("host" + SUFFIX)
        self.build(host, binary)
        ran = subprocess.run([binary], capture_output=True, text=True, timeout=60)
        self.assertEqual((ran.returncode, ran.stderr), (0, ""))
        return ran.stdout

    def test_counter_page_converts_and_runs(self):
        document, script, name, dropped, warnings = self.convert(COUNTER)
        self.assertEqual(name, "pagina.assis")
        self.assertIn('<div type=script src="./pagina.assis" format=source></div>', document)
        self.assertIn('<div type=button id="add" on:click="on_add_click">Somar</div>', document)
        self.assertIn('<div type=button id="reset" on:click="reset">Zerar</div>', document)
        self.assertIn('<div type=button id="five" on:click="on_click_1">Cinco</div>', document)
        self.assertIn('<div type=button id="card" on:click="on_card_click">Cartão</div>', document)
        self.assertNotIn("catalog", document)
        # The external script and oninput are left out.
        self.assertEqual((dropped, warnings), (2, 0))
        self.assertIn('state::set_int("count", 0);', script)
        for flags in ((), ("--no-opt",)):
            with self.subTest(flags=flags):
                out = self.run_page(COUNTER,
                    'show(p,utf8("count"));'
                    'assert(click(p,utf8("add"))==0);assert(p.settle(1000));show(p,utf8("count"));'
                    'assert(click(p,utf8("add"))==0);assert(click(p,utf8("card"))==0);assert(p.settle(1000));show(p,utf8("count"));'
                    'assert(click(p,utf8("reset"))==0);assert(p.settle(1000));show(p,utf8("count"));'
                    'assert(click(p,utf8("five"))==0);assert(p.settle(1000));show(p,utf8("count"));print(p.default_prevented());'
                    'print(p.state(utf8("count")));console(p);', flags)
                self.assertEqual(out, "Total: 0 cliques\nTotal: 1 clique\nTotal: 12 cliques\nTotal: 0 cliques\n"
                                      "Total: 5 cliques\ntrue\n5\n0 zerado\nfailure 0\n")

    def test_control_flow_functions_and_visibility(self):
        html = '''<body><p id="out">-</p><p id="msg" hidden>Pronto</p>
<button id="go">Ir</button><button id="stop" disabled>Parar</button>
<script>
var steps = 0, done = false;
const LIMIT = 3;
function triangle(n) { let total = 0; for (let i = 1; i <= n; i++) { total += i; } return total; }
function isDone(n) { return n >= LIMIT; }
function render() {
  const out = document.getElementById('out');
  out.textContent = 'passo ' + steps + ' soma ' + triangle(steps) + ' max ' + Math.max(steps, 2);
  document.getElementById('msg').hidden = !done;
  document.getElementById('stop').disabled = !done;
  document.getElementById('go').style.display = done ? 'none' : '';
}
document.querySelector('#go').addEventListener('click', function (event) {
  event.preventDefault();
  steps++;
  if (isDone(steps)) { done = true; }
  render();
});
document.getElementById('stop').addEventListener('click', () => { steps = 0; done = false; render(); });
render();
</script></body>'''
        document, script, _, dropped, warnings = self.convert(html)
        self.assertEqual((dropped, warnings), (0, 0), script)
        out = self.run_page(html,
            'show(p,utf8("out"));'
            'assert(click(p,utf8("stop"))==2);'
            'assert(click(p,utf8("go"))==0);assert(click(p,utf8("go"))==0);assert(click(p,utf8("go"))==0);assert(p.settle(1000));'
            'show(p,utf8("out"));print(p.is_hidden(p.find(utf8("msg"))),p.is_hidden(p.find(utf8("go"))),p.is_disabled(p.find(utf8("stop"))));'
            'assert(click(p,utf8("stop"))==0);assert(p.settle(1000));show(p,utf8("out"));print(p.is_hidden(p.find(utf8("go"))));')
        self.assertEqual(out, "passo 0 soma 0 max 2\npasso 3 soma 6 max 3\nfalse true false\npasso 0 soma 0 max 2\nfalse\nfailure 0\n")

    def test_unsupported_code_becomes_comments_and_the_page_still_compiles(self):
        html = '''<body><p id="out">-</p><button id="b">B</button><span onclick="go()">x</span>
<script>
let items = [1, 2, 3];
let n = 7;
fetch('/api').then(r => r.json());
setTimeout(() => { n = 1; }, 100);
document.getElementById('out').classList.add('x');
document.getElementById('out').innerHTML = '<b>negrito</b>';
let half = n / 2;
console.log('metade', half);
alert('oi');
function go() { n = 2; }
document.getElementById('b').addEventListener('mouseover', go);
</script></body>'''
        document, script, _, dropped, warnings = self.convert(html)
        for line in ("// js (linha 2): let items = [1, 2, 3];", "// js (linha 4): fetch('/api').then(r => r.json());",
                     "// js (linha 5): setTimeout(() => { n = 1; }, 100);", "// js (linha 7): document.getElementById('out').innerHTML",
                     "// js (linha 10): alert('oi');", "// linha 8: '/' virou divisão inteira",
                     "// js (linha 12): document.getElementById('b').addEventListener('mouseover', go);"):
            self.assertIn(line, script)
        # 7 statements and the span's onclick (a span cannot hold on:click).
        self.assertEqual((dropped, warnings), (8, 2))
        self.assertNotIn("on:click", document)
        self.assertEqual(self.run_page(html, 'print(p.state(utf8("n")));console(p);'),
                         "7\n0 metade\n0 3\nfailure 0\n")

    def test_page_without_scripts_has_no_script(self):
        document, script, _, dropped, _ = self.convert("<p>Oi <button>Ok</button></p><script type=application/ld+json>{}</script>")
        self.assertNotIn("type=script", document)
        self.assertEqual((script, dropped), ("", 0))
        self.assertIn("<div type=button>Ok</div>", document)


if __name__ == "__main__":
    unittest.main()
