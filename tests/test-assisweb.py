"""AssisWeb API v1: std/web.assis pages compiled to ASV3 and run by std/webpage."""
import importlib.util
import json
import struct
import subprocess
import unittest
from pathlib import Path

spec=importlib.util.spec_from_file_location('page_backend',Path(__file__).with_name('test-page-backend.py'))
backend=importlib.util.module_from_spec(spec);spec.loader.exec_module(backend)
base=backend.base

COUNTER='''import "std/web.assis";
fn main() {
    state::set_int("count", 0);
    show_count();
}
fn increment(event: Event) {
    state::set_int("count", state::get_int("count") + 1);
    show_count();
}
fn reset(event: Event) {
    state::set_int("count", 0);
    show_count();
}
fn show_count() {
    document::require_by_id("count").set_number(state::get_int("count"));
}
'''
BODY=('<div type="paragraph" id="count">0</div>'
      '<div type="button" id="add" on:click="increment">Add one</div>'
      '<div type="button" id="reset" on:click="reset">Reset</div>')

def document(body,head=''):
    return ('<div type="document" version="0.1" lang="en"><div type="head"><div type="title">Test</div>'+head+
            '<div type="script" src="./app.assis" format="source"></div></div><div type="body">'+body+'</div></div>')

HOST='''import "std/webpage.assis";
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
safe fn value(borrow p:webpage::Page,borrow id:slice<byte>):void{
    val index:int=p.find(id);assert(index>=0);val size:int=p.value_size(index);
    if(size<0){print("(original)");return;}
    own out:*byte=try_alloc<byte>(size+1);assert(out!=null);
    for(let i:int=0;i<size;i++){out[i]=p.value_byte(index,i);}print(slice_of(out,0,size));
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
    BODY
    return 0;
}
'''

class AssisWeb(backend.PageBackend):
    def compile_web(self,code,flags=()):
        source=self.source(code,'page.assis');out=self.temp/'page.asv3'
        result=self.invoke('build',source,'--target','page-asv2','-o',out,*flags)
        self.assertEqual((result.returncode,result.stderr),(0,''),code)
        return out

    def run_host(self,code,body,steps,expected,flags=()):
        out=self.compile_web(code,flags)
        program=(HOST.replace('PATH',json.dumps(str(out))).replace('DOCUMENT',json.dumps(document(body)))
                 .replace('BODY',steps))
        file=self.source(program,'host.assis');binary=self.temp/'host'
        built=self.invoke('build',file,'-o',binary);self.assertEqual(built.returncode,0,built.stderr)
        ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=60)
        self.assertEqual((ran.returncode,ran.stdout,ran.stderr),(0,expected,''))

    def test_counter_runs_handlers_by_name_and_keeps_state(self):
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(COUNTER,BODY,
                    'assert(p.settle(1000));show(p,utf8("count"));'
                    'assert(click(p,utf8("add"))==0);assert(click(p,utf8("add"))==0);assert(click(p,utf8("add"))==0);'
                    'assert(p.settle(1000));show(p,utf8("count"));print(p.state(utf8("count")));'
                    'assert(click(p,utf8("reset"))==0);assert(p.settle(1000));show(p,utf8("count"));'
                    'assert(click(p,utf8("count"))==2);',
                    '0\n3\n3\n0\n',flags)

    def test_shipped_example_runs_with_its_document(self):
        example=base.ROOT/'exemplos/pages'
        page=(example/'web-counter.htdl').read_text(encoding='utf-8')
        body=page[page.index('<div type="body">')+len('<div type="body">'):page.rindex('</div>',0,page.rindex('</div>'))]
        self.run_host((example/'web-counter.assis').read_text(encoding='utf-8'),' '.join(body.split()),
            'assert(p.settle(1000));assert(click(p,utf8("add"))==0);assert(click(p,utf8("add"))==0);'
            'assert(click(p,utf8("reset"))==0);assert(click(p,utf8("add"))==0);assert(p.settle(1000));'
            'show(p,utf8("count"));show(p,utf8("status"));console(p);',
            '1\nCounter was reset.\n0 counter reset\n')

    def test_option_result_and_question_mark_use_two_registers(self):
        code='''import "std/web.assis";
fn label(id: slice<byte>): Option<Node> {
    val node = document::find_by_id(id)?;
    node.set_text("found");
    return new Option<Node>.Some(node);
}
fn check(n: int): Result<int, WebError> {
    if (n < 0) { return new Result<int, WebError>.Err(new WebError.InvalidValue()); }
    return new Result<int, WebError>.Ok(n * 2);
}
fn twice(n: int): Result<int, WebError> {
    val a = check(n)?;
    return check(a);
}
fn main() {
    match (label("title")) { Some(node) { console::log("has title"); } None { console::log("no title"); } }
    match (label("missing")) { Some(node) { console::log("bad"); } None { console::log("no missing"); } }
    match (twice(5)) { Ok(v) { console::log_number(v); } Err(e) { console::log("err"); } }
    match (twice(-1)) { Ok(v) { console::log_number(v); } Err(e) { match (e) { InvalidValue { console::log("invalid"); } _ { console::log("other"); } } } }
}
'''
        body='<div type="paragraph" id="title">Hi</div>'
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,body,'assert(p.settle(1000));assert(p.failure()==0);show(p,utf8("title"));console(p);',
                    'found\n0 has title\n0 no missing\n0 20\n0 invalid\n',flags)

    def test_pairs_pass_through_calls_locals_and_tail_calls(self):
        code='''import "std/web.assis";
fn wrap(n: int, flag: bool): Option<int> { if (flag) { return new Option<int>.Some(n); } return new Option<int>.None(); }
fn unwrap_or(value: Option<int>, fallback: int): int { match (value) { Some(v) { return v; } None { return fallback; } } }
fn count_down(n: int, acc: Option<int>): Option<int> {
    if (n == 0) { return acc; }
    return count_down(n - 1, new Option<int>.Some(unwrap_or(acc, 0) + n));
}
fn main() {
    let a = wrap(7, true);
    let b = wrap(8, false);
    let c = a;
    console::log_number(unwrap_or(c, -1) + unwrap_or(b, 100));
    console::log_number(unwrap_or(count_down(4, new Option<int>.None()), -1));
}
'''
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,'<div type="paragraph" id="x">x</div>','assert(p.settle(1000));console(p);','0 107\n0 10\n',flags)

    def test_asv3_layout_has_text_segment_and_named_exports(self):
        data=self.compile_web(COUNTER).read_bytes()
        self.assertEqual(data[:4],b'ASV3')
        count,entry,memory,text,exports=struct.unpack_from('<IIIII',data,4)
        self.assertLess(entry,count);self.assertEqual(memory,text)
        at=24+8*count;segment=data[at:at+text];self.assertEqual(segment,b'count')
        at+=text;names={}
        for _ in range(exports):
            pc,size=struct.unpack_from('<IB',data,at);names[data[at+5:at+5+size].decode()]=pc;at+=5+size
        self.assertEqual(at,len(data));self.assertEqual(sorted(names),['increment','reset'])
        self.assertTrue(all(pc<count for pc in names.values()))
        # Programs without the AssisWeb SDK keep the ASV2 layout byte for byte.
        legacy=self.compile_page('import "std/page.assis";safe fn main():int{return htdl_v1::state_get(0);}')
        self.assertEqual(legacy[:4],b'ASV2')

    def test_events_nodes_kinds_text_and_console(self):
        code='''import "std/web.assis";
fn main() {
    console::log("ready");
    document::require_by_id("panel").set_hidden(true);
}
fn press(event: Event) {
    match (event.kind()) {
        Click { console::log("click"); }
        _ { console::error("other"); }
    }
    let target = event.target();
    match (target.kind()) {
        Button { target.set_text("Pressed <b>"); }
        _ { console::error("not a button"); }
    }
    let panel = document::require_by_id("panel");
    panel.set_hidden(!panel.is_hidden());
    target.focus();
    target.set_disabled(true);
    event.prevent_default();
    console::log_number(-42);
    console::warn("Olá, página");
}
'''
        body='<div type="paragraph" id="panel">Panel</div><div type="button" id="go" on:click="press">Go</div>'
        self.run_host(code,body,
            'assert(p.settle(1000));print(p.is_hidden(p.find(utf8("panel"))));show(p,utf8("go"));'
            'assert(click(p,utf8("go"))==0);assert(p.settle(1000));'
            'print(p.is_hidden(p.find(utf8("panel"))),p.is_disabled(p.find(utf8("go"))),p.focused()==p.find(utf8("go")),p.default_prevented());'
            'show(p,utf8("go"));assert(click(p,utf8("go"))==2);console(p);',
            'true\n(original)\nfalse true true true\nPressed <b>\n0 ready\n0 click\n0 -42\n1 Olá, página\n')

    def test_contract_failures_stop_the_page_with_a_reason(self):
        cases=[('document::require_by_id("missing").set_text("x");',1),
               ('new Node(12345).set_text("x");',2),
               ('document::require_by_id("count").set_disabled(true);',3),
               ('state::set_int("Bad Key", 1);',4),
               ('document::require_by_id("add").focus();',6)]
        for statement,failure in cases:
            with self.subTest(statement=statement):
                self.run_host('import "std/web.assis";\nfn main() { '+statement+' }\nfn increment(event: Event) {}\nfn reset(event: Event) {}\n',BODY,
                    'assert(!p.settle(1000));print(p.status(),p.failure());assert(click(p,utf8("add"))== -9);',
                    f'-14 {failure}\n')

    def test_state_keys_remove_and_bool(self):
        code='''import "std/web.assis";
fn main() {
    state::set_bool("card.expanded", true);
    state::set_int("a-b_c.d9", 7);
    state::set_int("gone", 5);
    state::remove("gone");
    if (state::get_bool("card.expanded") && state::get_int("gone") == 0) { console::log_number(state::get_int("a-b_c.d9")); }
}
'''
        self.run_host(code,'<div type="paragraph">x</div>',
            'assert(p.settle(1000));print(p.state(utf8("card.expanded")),p.state(utf8("gone")));console(p);','1 0\n0 7\n')

    def test_load_rejects_unknown_handler_and_legacy_programs(self):
        self.run_host(COUNTER,BODY.replace('on:click="reset"','on:click="missing"'),'','load -16\n')

    def test_profile_rejects_text_and_type_features_outside_the_profile(self):
        for source,message in [
                ('import "std/web.assis";\nclass Box{let v:int;}\nfn main(){}','value struct com um campo'),
                ('import "std/web.assis";\nvalue struct Pair{let a:int;let b:int;}\nfn main(){}','value struct com um campo'),
                ('import "std/web.assis";\nfn main(){ let x = 1.5; }','perfil'),
                ('import "std/web.assis";\nenum Two{ A(int,int); B; }\nfn main(){}','enum com um campo'),
                ('import "std/web.assis";\nfn pick(): Option<slice<byte>> { return new Option<slice<byte>>.None(); }\nfn main(){}','Copy'),
                ('import "std/web.assis";\nfn main(): Option<int> { return new Option<int>.None(); }','assinatura'),
                ('import "std/web.assis";\nfn f(a: Option<int>, b: Option<int>, c: Option<int>, d: Option<int>, e: int): int { return e; }\nfn main(){}','8 registradores')]:
            with self.subTest(source=source):
                file=self.source(source,'page.assis')
                r=self.invoke('build',file,'--target','page-asv2','-o',self.temp/'x.asv3')
                self.assertNotEqual(r.returncode,0);self.assertIn(message,r.stderr)

    def test_vm_refuses_a_pair_return_without_a_caller(self):
        program=b'ASV3'+struct.pack('<IIIII',1,0,0,0,0)+bytes([11,0,0,1])+struct.pack('<I',0)
        path=self.temp/'pair.asv3';path.write_bytes(program)
        host=(HOST.replace('PATH',json.dumps(str(path))).replace('DOCUMENT',json.dumps(document('<div type="paragraph" id="x">x</div>')))
              .replace('BODY','assert(!p.settle(1000));print(p.status());'))
        file=self.source(host,'host.assis');binary=self.temp/'host'
        built=self.invoke('build',file,'-o',binary);self.assertEqual(built.returncode,0,built.stderr)
        ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=60)
        self.assertEqual((ran.returncode,ran.stdout),(0,'-13\n'))

    def test_phase3_strings_interpolation_and_node_text(self):
        code='''import "std/web.assis";
fn main() {
    state::set_int("count", 2);
    val n = state::get_int("count");
    val greet = document::require_by_id("greet").get_text();
    document::require_by_id("out").set_text("${greet}: ${n} items, many=${n > 1}");
    console::log("count is " + "${n}");
}
fn go(event: Event) {
    val name = document::require_by_id("name").value();
    let s: String = "Hi, ";
    s += name;
    s += "!";
    if (s.equals("Hi, Ana!") && s.starts_with("Hi") && s.ends_with("!") && s.find("Ana") == 4 && s.size() == 8 && s.compare("Hi, B") < 0) {
        document::require_by_id("out").set_text(s);
    }
    document::require_by_id("name").set_value("Bia");
    console::log(document::require_by_id("name").value());
    state::set_text("tab", "home-2");
    console::log(state::get_text("tab"));
    console::log(document::require_by_id("out").get_text());
}
'''
        body=('<div type="paragraph" id="greet">Hello <div type="text">big</div> world</div><div type="paragraph" id="out">0</div>'
              '<div type="input" id="name" value="Ana" a11y-label="Name"></div><div type="button" id="go" on:click="go">Go</div>')
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,body,
                    'assert(p.settle(1000));assert(p.failure()==0);show(p,utf8("out"));value(p,utf8("name"));'
                    'assert(click(p,utf8("go"))==0);assert(p.settle(1000));print(p.failure());show(p,utf8("out"));value(p,utf8("name"));'
                    'print(p.state_text_size(utf8("tab")));console(p);',
                    'Hello big world: 2 items, many=true\n(original)\n0\nHi, Ana!\nBia\n6\n'
                    '0 count is 2\n0 Bia\n0 home-2\n0 Hi, Ana!\n',flags)

    def test_phase3_user_typed_value_and_state_text_rules(self):
        code='''import "std/web.assis";
fn main() {}
fn go(event: Event) {
    console::log("typed: " + document::require_by_id("name").value());
    state::set_text("theme", "dark");
    state::set_int("theme", 3);
    console::log("[" + state::get_text("theme") + "]");
    console::log_number(state::get_int("theme"));
    let d: String = "ab";
    d += d;
    d += d;
    console::log(d);
}
'''
        body='<div type="input" id="name" a11y-label="Name"></div><div type="button" id="go" on:click="go">Go</div>'
        self.run_host(code,body,
            'assert(p.settle(1000));print(p.set_value(p.find(utf8("name")),utf8("Zé")),p.set_value(p.find(utf8("go")),utf8("x")));'
            'assert(click(p,utf8("go"))==0);assert(p.settle(1000));console(p);',
            '0 3\n0 typed: Zé\n0 []\n0 3\n0 abababab\n')

    def test_phase3_quota_stale_handles_and_wrong_kinds_stop_the_page(self):
        cases=[('for (let i = 0; i < 65; i++) { val s = "x" + "${i}"; }',5),
               ('let s: String = "abcdefgh"; for (let i = 0; i < 12; i++) { s += s; }',5),
               ('state::set_int("h", ("a" + "b").handle);',0),
               ('document::require_by_id("count").value();',3),
               ('state::set_text("tab", "Home Page");',4)]
        for statement,failure in cases:
            with self.subTest(statement=statement):
                self.run_host('import "std/web.assis";\nfn main() { '+statement+' }\nfn increment(event: Event) {}\nfn reset(event: Event) {}\n',BODY,
                    'print(p.settle(1000),p.failure());',f'{"false" if failure else "true"} {failure}\n')
        stale=('import "std/web.assis";\nfn main() { state::set_int("h", ("a" + "b").handle); }\n'
               'fn increment(event: Event) { console::log(new unicode::String(state::get_int("h"))); }\nfn reset(event: Event) {}\n')
        self.run_host(stale,BODY,'assert(p.settle(1000));assert(click(p,utf8("add"))==0);print(p.settle(1000),p.failure());','false 4\n')

    def test_stream_worker_embeds_the_web_sdk(self):
        out=self.compile_web(COUNTER).read_bytes()
        request=b'ASC1'+struct.pack('<I',len(COUNTER.encode()))+b'\0\0\0\0'+COUNTER.encode()
        r=subprocess.run([str(base.COMPILER),'page-compile-worker'],input=request,capture_output=True,timeout=30)
        self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(r.stdout,struct.pack('<I',len(out))+out)

    def test_value_struct_methods_in_native_programs(self):
        self.accepted('value struct Meters{let value:int;\n fn double(self):Meters{return new Meters(self.value*2);}\n'
            ' fn plus(borrow self,extra:int):int{return self.value+extra;}}\n'
            'safe fn main():int{val m=new Meters(21);print(m.double().value,m.plus(1));return 0;}','42 22\n')
        self.rejected('value struct Meters{let value:int;\n fn grow(borrow mut self):void{}}\nfn main():int{return 0;}',
            'método de value struct exige self imutável')

for name in [n for n in dir(backend.PageBackend) if n.startswith('test_')]:
    if name not in AssisWeb.__dict__:
        setattr(AssisWeb,name,None)

if __name__=='__main__':
    unittest.main()
