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
safe fn click(borrow mut p:webpage::Page,borrow id:slice<byte>):int{return p.click(p.find(id));}
safe fn request(borrow p:webpage::Page,r:int):void{
    val size:int=p.request_url_size(r);own url:*byte=try_alloc<byte>(size+1);assert(url!=null);
    for(let i:int=0;i<size;i++){url[i]=p.request_url_byte(r,i);}
    val n:int=p.request_body_size(r);own body:*byte=try_alloc<byte>(n+1);assert(body!=null);
    for(let i:int=0;i<n;i++){body[i]=p.request_body_byte(r,i);}
    print(r,p.request_method(r),slice_of(url,0,size),slice_of(body,0,n));
}
safe fn classes(borrow p:webpage::Page,borrow id:slice<byte>):void{
    val n:int=p.find(id);
    for(let c:int=0;c<p.class_count(n);c++){
        val k:int=p.class_size(n,c);own name:*byte=try_alloc<byte>(k+1);assert(name!=null);
        for(let i:int=0;i<k;i++){name[i]=p.class_byte(n,c,i);}print(slice_of(name,0,k));
    }
    print(p.classes_changed(n),p.node_state(n,utf8("clicks")),p.node_state_changed(n));
}
safe fn stored(borrow p:webpage::Page):void{
    for(let s:int=0;s<p.storage_slots();s++){
        val k:int=p.storage_key_size(s);own key:*byte=try_alloc<byte>(k+1);assert(key!=null);
        for(let i:int=0;i<k;i++){key[i]=p.storage_key_byte(s,i);}
        val n:int=p.storage_value_size(s);own value:*byte=try_alloc<byte>(n+1);assert(value!=null);
        for(let i:int=0;i<n;i++){value[i]=p.storage_value_byte(s,i);}
        print(p.storage_flags(s),slice_of(key,0,k),slice_of(value,0,n));
    }
}
safe fn apply(borrow mut p:webpage::Page,borrow mut store:documents::Store,first:int):int{
    let next:int=first;
    while(p.change_count()>0){
        own patch:htdl::Patch=p.change_patch(store.active_document());assert(patch!=null);
        if(!patch.is_open()){p.change_rejected();continue;}
        if(htdl::load_catalog(store,next,patch.source()).code!=0){p.change_rejected();}
        else{assert(p.change_applied(store.active_document())==0);}
        next++;
    }
    return next;
}
safe fn kinds(borrow p:webpage::Page):void{
    for(let n:int=0;n<p.node_count();n++){print(n,p.kind(n),p.class_count(n),p.node_state(n,utf8("n")),p.classes_changed(n));}
}
fn main():int{
    own file:File=file_open(PATH,0);assert(file!=null);
    own code:*byte=try_alloc<byte>(200000);own block:*byte=try_alloc<byte>(4096);assert(code!=null && block!=null);
    let size:int=0;
    while(true){val n:int=file_read(file,block,4096);assert(n>=0 && n<=200000-size);if(n==0){break;}
        for(let i:int=0;i<n;i++){code[size+i]=block[i];}size+=n;}
    own store:documents::Store=try_new documents::Store(32000000,250000,1000);assert(store!=null);
    assert(htdl::load_catalog(store,1,utf8(DOCUMENT)).code==0);let next:int=2;
    own p:webpage::Page=try_new webpage::Page(7,11);assert(p!=null && p.is_open());
    val loaded:int=p.load(store.active_document(),slice_of(code,0,size),16,200000,2000);
    if(loaded!=0){print("load",loaded);return 0;}
    BODY
    return 0;
}
'''

SIX='timers.every(100, tick);\nconst once = timers.after(250, later);\nconsole.logNumber(document.queryAll(".item").length());\n\nfunction select(event) {\n    const items = document.queryAll(".item");\n    for (let i = 0; i < items.length(); i++) { items.at(i).removeClass("selected"); }\n    const node = event.target();\n    node.addClass("selected");\n    node.setState("clicks", node.getState("clicks") + 1);\n    console.logNumber(node.getState("clicks"));\n    if (node.toggleClass("extra")) { console.log("extra on"); } else { console.log("extra off"); }\n}\n\nfunction tick(event) {\n    state.setInt("ticks", state.getInt("ticks") + 1);\n    if (state.getInt("ticks") === 3) { timers.cancel(event.request()); }\n}\n\nfunction later(event) { console.log("later"); console.logNumber(document.queryAll("#b").length()); }\n'

SEVEN=('function add(event) {\n    const item = document.requireById("list").append("x-item");\n    item.addClass("fresh");\n    item.setState("n", 7);\n}\n'
       'function count(event) { console.logNumber(document.queryAll(".label").length()); }\n'
       'function broken(event) { document.requireById("list").append("x-missing"); }\n'
       'function drop(event) {\n    const rows = document.queryAll(".fresh");\n    rows.at(0).remove();\n    document.requireById("p0").remove();\n    console.logNumber(document.queryAll(".row").length());\n}\n')
COMPONENT=('<div type="component" name="x-item" base="article"><div type="paragraph" class="label">New</div>'
           '<div type="button" on:click="count">Count</div></div>')
LIST=('<div type="section" id="list"><div type="paragraph" id="p0" class="row">Zero</div></div>'
      '<div type="button" id="add" on:click="add">Add</div><div type="button" id="broken" on:click="broken">Broken</div>'
      '<div type="button" id="drop" on:click="drop">Drop</div>')

class AssisWeb(backend.PageBackend):
    def compile_web(self,code,flags=(),name='page.assis'):
        source=self.source(code,name);out=self.temp/'page.asv3'
        target=() if name.endswith('.aw') else ('--target','page-asv2')
        result=self.invoke('build',source,*target,'-o',out,*flags)
        self.assertEqual((result.returncode,result.stderr),(0,''),code)
        return out

    def run_host(self,code,body,steps,expected,flags=(),name='page.assis',head='',version='0.1'):
        out=self.compile_web(code,flags,name)
        full=document(body,head).replace('version="0.1"',f'version="{version}"',1)
        program=(HOST.replace('PATH',json.dumps(str(out))).replace('DOCUMENT',json.dumps(full))
                 .replace('BODY',steps))
        file=self.source(program,'host.assis');binary=self.temp/'host'
        built=self.invoke('build',file,'-o',binary);self.assertEqual(built.returncode,0,built.stderr)
        ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=60)
        self.assertEqual((ran.returncode,ran.stdout,ran.stderr),(0,expected,""),ran.stdout+ran.stderr)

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
        for name in ('web-counter.assis','web-counter.aw'):
            with self.subTest(name=name):
                self.run_host((example/name).read_text(encoding='utf-8'),' '.join(body.split()),
                    'assert(p.settle(1000));assert(click(p,utf8("add"))==0);assert(click(p,utf8("add"))==0);'
                    'assert(click(p,utf8("reset"))==0);assert(click(p,utf8("add"))==0);assert(p.settle(1000));'
                    'show(p,utf8("count"));show(p,utf8("summary"));show(p,utf8("status"));console(p);',
                    '1\nClicked 1 times\nCounter was reset.\n0 counter reset\n',name='page'+name[11:])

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

    def test_text_built_at_run_time_lives_for_one_event(self):
        code='''import "std/web.assis";
fn main() {
    state::set_int("count", 0);
    show();
}
fn show() {
    let line = make_text().add("Clicked ").add_number(state::get_int("count")).add(" times");
    let note = make_text().add(" (").add_number(-7).add(")");
    line.add_text(note);
    document::require_by_id("count").set_text_from(line);
    console::log_number(line.length());
    if (line.equals("Clicked 0 times (-7)")) { console::log("same"); }
}
fn press(event: Event) {
    state::set_int("count", state::get_int("count") + 1);
    show();
}
'''
        body='<div type="paragraph" id="count">-</div><div type="button" id="go" on:click="press">Go</div>'
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,body,'assert(p.settle(1000));assert(click(p,utf8("go"))==0);assert(click(p,utf8("go"))==0);'
                    'assert(p.settle(1000));assert(p.failure()==0);show(p,utf8("count"));console(p);',
                    'Clicked 2 times (-7)\n0 20\n0 same\n0 20\n0 20\n',flags)

    def test_text_limits_and_stale_handles_stop_the_page(self):
        for steps,code in [
                (2,'''import "std/web.assis";
fn main() { state::set_int("t", make_text().add("x").handle); }
fn press(event: Event) { new Text(state::get_int("t")).add("y"); }
'''),
                (5,'''import "std/web.assis";
fn main() { let i = 0; while (i < 17) { make_text(); i = i + 1; } }
fn press(event: Event) {}
'''),
                (5,'''import "std/web.assis";
fn main() { let t = make_text(); let i = 0; while (i < 50) { t.add("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"); i = i + 1; } }
fn press(event: Event) {}
''')]:
            with self.subTest(code=code):
                self.run_host(code,'<div type="button" id="go" on:click="press">Go</div>',
                    'p.settle(1000);if(p.failure()==0){assert(click(p,utf8("go"))==0);p.settle(1000);}print(p.failure());',f'{steps}\n')

    def test_handlers_are_values_bound_at_run_time(self):
        code='''import "std/web.assis";
fn main() {
    let start: fn(Event): void = first;
    document::require_by_id("go").on_click(start);
}
fn first(event: Event) {
    console::log("first");
    event.target().on_click(second);
}
fn second(event: Event) {
    console::log("second");
    event.target().clear_click();
}
'''
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,'<div type="button" id="go">Go</div>',
                    'assert(p.settle(1000));assert(click(p,utf8("go"))==0);assert(p.settle(1000));'
                    'assert(click(p,utf8("go"))==0);assert(p.settle(1000));print(click(p,utf8("go")));console(p);',
                    '2\n0 first\n0 second\n',flags)

    def test_handler_values_are_only_exported_handlers(self):
        for source,message in [
                ('import "std/web.assis";\nfn press(event: Event) {}\nfn main(){ let h: fn(Event): void = press; unsafe { h(new Event(0)); } }','somente chamada direta'),
                ('import "std/web.assis";\nfn main(){ document::require_by_id("x").on_click(closure[](event: Event):void{}); }','closure')]:
            with self.subTest(source=source):
                file=self.source(source,'page.assis')
                r=self.invoke('build',file,'--target','page-asv2','-o',self.temp/'x.asv3')
                self.assertNotEqual(r.returncode,0);self.assertIn(message,r.stderr)

    def test_network_requests_go_through_the_browser_and_answer_as_events(self):
        code='''import "std/web.assis";
fn main() {
    net::get("/data.txt", loaded);
    let body = make_text().add("name=assis");
    net::post("https://other.example/api", body, posted);
    let dropped = net::get("/never", loaded);
    net::cancel(dropped);
    net::get("/quiet", loaded);
}
fn loaded(event: Event) {
    match (event.kind()) { NetDone { console::log("done"); } _ { console::error("bad"); } }
    console::log_number(event.request());
    console::log_number(event.status());
    let t = make_text();
    console::log_number(event.body_to(t));
    document::require_by_id("out").set_text_from(t);
}
fn posted(event: Event) { console::log_number(event.status()); }
fn press(event: Event) { console::log_number(event.request()); }
'''
        body='<div type="paragraph" id="out">-</div><div type="button" id="go" on:click="press">Go</div>'
        steps=('assert(p.settle(1000));'
            'let r:int=p.pending_request();while(r>=0){request(p,r);r=p.pending_request();}'
            'print(p.deliver_response(1,200,utf8("hello web")));print(p.deliver_response(2,-1,utf8("")));'
            'print(p.deliver_response(3,200,utf8("x")));print(p.deliver_response(1,200,utf8("again")));'
            'print(p.deliver_response(9,200,utf8("x")));'
            'assert(p.settle(1000));print(p.failure());show(p,utf8("out"));console(p);'
            'print(p.deliver_response(4,500,utf8("late")));assert(p.settle(1000));'
            'assert(click(p,utf8("go"))==0);assert(p.settle(1000));print(p.failure());show(p,utf8("out"));print(p.console_level(p.console_count()-1));')
        expected=('1 0 /data.txt \n2 1 https://other.example/api name=assis\n4 0 /quiet \n'
            '0\n0\n2\n2\n2\n0\nhello web\n0 done\n0 1\n0 200\n0 9\n0 -1\n0\n0\nlate\n0\n')
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,body,steps,expected,flags)

    def test_network_limits_stop_the_page(self):
        for failure,code in [
                (4,'''import "std/web.assis";
fn main() { net::get("bad url", done); }
fn done(event: Event) {}
fn press(event: Event) {}
'''),
                (4,'''import "std/web.assis";
fn main() { net::get("", done); }
fn done(event: Event) {}
fn press(event: Event) {}
'''),
                (5,'''import "std/web.assis";
fn main() { let i = 0; while (i < 9) { net::get("/a", done); i = i + 1; } }
fn done(event: Event) {}
fn press(event: Event) {}
'''),
                (3,'''import "std/web.assis";
fn main() {}
fn press(event: Event) { event.body_to(make_text()); }
''')]:
            with self.subTest(code=code):
                self.run_host(code,'<div type="button" id="go" on:click="press">Go</div>',
                    'p.settle(1000);if(p.failure()==0){assert(click(p,utf8("go"))==0);p.settle(1000);}print(p.failure());',f'{failure}\n')

    def test_storage_keeps_values_per_origin_and_marks_changes(self):
        code='''import "std/web.assis";
fn main() {
    storage::set_int("visits", storage::get_int("visits") + 1);
    storage::set_text("last", make_text().add("hello"));
    let saved = make_text();
    if (storage::get_text("last", saved)) { console::log_number(saved.length()); }
    if (!storage::get_text("missing", saved)) { console::log("missing"); }
    console::log_number(storage::get_int("missing"));
    console::log_number(storage::get_int("name"));
    storage::remove("old");
    storage::set_int("neg", -42);
    console::log_number(storage::get_int("neg"));
}
'''
        steps=('assert(p.storage_put(utf8("visits"),utf8("4")));assert(p.storage_put(utf8("old"),utf8("x")));'
            'assert(p.storage_put(utf8("name"),utf8("ana")));assert(!p.storage_put(utf8("1bad"),utf8("x")));'
            'assert(p.settle(1000));print(p.failure());console(p);stored(p);p.storage_clean();stored(p);')
        expected=('0\n0 5\n0 missing\n0 0\n0 0\n0 -42\n'
            '1 visits 5\n3 old x\n0 name ana\n1 last hello\n1 neg -42\n'
            '0 visits 5\n2 old x\n0 name ana\n0 last hello\n0 neg -42\n')
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,'<div type="paragraph" id="x">x</div>',steps,expected,flags)

    def test_assisweb_files_are_scripts_with_camel_case_api(self):
        code='''const START = 0;
const STEP = 1;
state.setInt("count", START);
net.get("/hello.txt", loaded);
console.logNumber(-START - 7);

function increment(event) {
    state.setInt("count", state.getInt("count") + STEP);
    document.requireById("count").setNumber(state.getInt("count"));
    if (state.getInt("count") === 2) { console.log("two"); }
    if (state.getInt("count") !== 2) { console.log("not two"); }
}

function double(n: int): int { return n * 2; }

function loaded(e) {
    const body = makeText();
    e.bodyTo(body);
    document.requireById("out").setTextFrom(body);
    console.logNumber(double(e.status()));
    match (document.findById("missing")) { Some(node) { node.setHidden(true); } None { console.log("none"); } }
}
'''
        body=('<div type="paragraph" id="count">-</div><div type="paragraph" id="out">-</div>'
              '<div type="button" id="add" on:click="increment">Add</div>')
        steps=('assert(p.settle(1000));val r:int=p.pending_request();request(p,r);'
            'assert(p.deliver_response(r,200,utf8("hi"))==0);assert(p.settle(1000));'
            'assert(click(p,utf8("add"))==0);assert(click(p,utf8("add"))==0);assert(p.settle(1000));'
            'print(p.failure());show(p,utf8("count"));show(p,utf8("out"));console(p);')
        expected='1 0 /hello.txt \n0\n2\nhi\n0 -7\n0 400\n0 none\n0 not two\n0 two\n'
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,body,steps,expected,flags,name='app.aw')

    def test_assisweb_files_keep_an_explicit_main_and_page_assis_names(self):
        code='''import "std/web.assis";
fn main() { state::set_int("count", 0); show_count(); }
function increment(event: Event) { state.setInt("count", state.getInt("count") + 1); show_count(); }
function reset(ev) { state::set_int("count", 0); show_count(); }
fn show_count() { document.requireById("count").set_number(state.getInt("count")); }
'''
        self.run_host(code,BODY,
            'assert(p.settle(1000));assert(click(p,utf8("add"))==0);assert(click(p,utf8("add"))==0);'
            'assert(p.settle(1000));show(p,utf8("count"));assert(click(p,utf8("reset"))==0);assert(p.settle(1000));show(p,utf8("count"));',
            '2\n0\n',name='app.aw')

    def test_assisweb_files_explain_what_is_not_javascript(self):
        for code,message in [
                ('function add(a, b) { }\n','dê um tipo ao parâmetro a'),
                ('var x = 1;\n','use let'),
                ('state.setInt("x", 1);\nfn main() {}\n','já roda no carregamento')]:
            with self.subTest(code=code):
                source=self.source(code,'bad.aw')
                result=self.invoke('build',source,'-o',self.temp/'bad.asv3')
                self.assertNotEqual(result.returncode,0)
                self.assertIn(message,result.stdout+result.stderr)

    def test_classes_node_state_query_all_and_timers(self):
        code=SIX
        body=('<div type="button" id="a" class="item first" on:click="select">A</div>'
              '<div type="button" id="b" class="item" on:click="select">B</div>'
              '<div type="paragraph" id="c" class="note">C</div>')
        steps=('assert(p.settle(1000));classes(p,utf8("a"));p.clean_changes();'
            'assert(click(p,utf8("a"))==0);assert(click(p,utf8("b"))==0);assert(click(p,utf8("b"))==0);assert(p.settle(1000));'
            'classes(p,utf8("a"));classes(p,utf8("b"));print(p.timer_count());'
            'for(let t:int=50;t<=600;t+=50){print(t,p.advance(t));assert(p.settle(1000));}'
            'print(p.state(utf8("ticks")),p.timer_count(),p.failure());console(p);')
        expected=('item\nfirst\nfalse 0 false\n'
            'item\nfirst\nextra\ntrue 1 true\nitem\nselected\ntrue 2 true\n2\n'
            '50 0\n100 1\n150 0\n200 1\n250 1\n300 1\n350 0\n400 0\n450 0\n500 0\n550 0\n600 0\n'
            '3 0 0\n0 2\n0 1\n0 extra on\n0 1\n0 extra on\n0 2\n0 extra off\n0 later\n0 1\n')
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,body,steps,expected,flags,name='six.aw')

    def test_structure_limits_stop_the_page(self):
        for failure,code in [
                (4,'function press(event) { event.target().addClass("Bad"); }\n'),
                (4,'function press(event) { document.queryAll("button"); }\n'),
                (4,'function press(event) { document.queryAll("*").at(50); }\n'),
                (5,'function press(event) { let i = 0; while (i < 5) { document.queryAll("*"); i = i + 1; } }\n'),
                (5,'function press(event) { let i = 0; while (i < 17) { timers.after(10, press); i = i + 1; } }\n'),
                (4,'function press(event) { timers.every(5, press); }\n'),
                (5,'function press(event) { const n = event.target(); n.setState("a", 1); n.setState("b", 1); n.setState("c", 1); n.setState("d", 1); n.setState("e", 1); n.setState("f", 1); n.setState("g", 1); n.setState("h", 1); n.setState("i", 1); }\n')]:
            with self.subTest(code=code):
                self.run_host(code,'<div type="button" id="go" on:click="press">Go</div>',
                    'p.settle(1000);if(p.failure()==0){assert(click(p,utf8("go"))==0);p.settle(1000);}print(p.failure());',f'{failure}\n',name='bad.aw')

    def test_append_and_remove_nodes_through_document_patches(self):
        steps=('assert(p.settle(1000));assert(click(p,utf8("add"))==0);assert(p.settle(1000));'
            'print(p.node_count(),p.change_count(),p.change_kind());next=apply(p,store,next);print(p.node_count(),p.change_count());kinds(p);'
            'assert(p.click(9)==0);assert(p.settle(1000));'
            'assert(click(p,utf8("broken"))==0);assert(p.settle(1000));next=apply(p,store,next);print(p.node_count(),p.failure());'
            'assert(click(p,utf8("drop"))==0);assert(p.settle(1000));print(p.change_count());next=apply(p,store,next);kinds(p);'
            'print(p.find(utf8("p0")),p.find(utf8("add")),p.failure());console(p);')
        expected=('10 1 1\n13 0\n'
            '0 1 0 0 false\n1 2 0 0 false\n2 3 0 0 false\n3 11 0 0 false\n4 4 0 0 false\n5 13 0 0 false\n6 6 1 0 false\n'
            '7 39 1 7 true\n8 6 1 0 true\n9 9 0 0 true\n10 9 0 0 false\n11 9 0 0 false\n12 9 0 0 false\n'
            '13 0\n2\n'
            '0 1 0 0 false\n1 2 0 0 false\n2 3 0 0 false\n3 11 0 0 false\n4 4 0 0 false\n5 13 0 0 false\n6 9 0 0 false\n7 9 0 0 false\n8 9 0 0 false\n'
            '-1 6 0\n0 1\n2 append failed: x-missing\n0 0\n')
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(SEVEN,LIST,steps,expected,flags,name='seven.aw',head=COMPONENT,version='0.4')

    def test_structure_changes_check_names_places_and_limits(self):
        for failure,code in [
                (4,'function press(event) { document.requireById("list").append("card"); }\n'),
                (4,'function press(event) { document.requireById("list").append("x-Card"); }\n'),
                (3,'function press(event) { document.requireById("list").append("x-item").append("x-item"); }\n'),
                (3,'function press(event) { document.queryAll("*").at(4).remove(); }\n'),
                (2,'function press(event) { const n = document.requireById("p0"); n.remove(); n.addClass("x"); }\n'),
                (2,'function press(event) { const p = document.requireById("p0"); document.requireById("list").remove(); p.setHidden(true); }\n'),
                (1,'function press(event) { document.requireById("list").remove(); document.requireById("p0"); }\n'),
                (5,'function press(event) { let i = 0; while (i < 17) { document.requireById("list").append("x-item"); i = i + 1; } }\n')]:
            with self.subTest(code=code):
                self.run_host(code,LIST.replace('on:click="add"','on:click="press"').replace(' on:click="broken"','').replace(' on:click="drop"',''),
                    'p.settle(1000);if(p.failure()==0){assert(click(p,utf8("add"))==0);p.settle(1000);}print(p.failure());',
                    f'{failure}\n',name='bad.aw',head=COMPONENT.replace(' on:click="count"',''),version='0.4')

    def test_scene_on_rest_and_click_on_a_model(self):
        code='''document.requireById("mesa").onRest(parou);
document.requireById("caixa").onClick(tocar);
function tocar(event) { console.log("click"); }
function parou(event) {
    match (event.kind()) { Rest { console.log("rest"); } _ { console.log("other"); } }
    event.target().addClass("parada");
}
'''
        body=('<div type="scene" id="mesa" a11y-label="Mesa"><div type="model" shape="box" id="caixa" alt="Caixa"></div></div>')
        steps=('assert(p.settle(1000));print(p.has_rest(p.find(utf8("mesa"))),p.has_rest(p.find(utf8("caixa"))));'
            'assert(p.rest(p.find(utf8("mesa")))==0);assert(p.settle(1000));print(p.rest(p.find(utf8("caixa"))));'
            'assert(click(p,utf8("caixa"))==0);assert(p.settle(1000));print(p.failure());classes(p,utf8("mesa"));console(p);')
        expected='true false\n2\n0\nparada\ntrue 0 false\n0 rest\n0 click\n'
        for flags in ((),('--no-opt',)):
            with self.subTest(flags=flags):
                self.run_host(code,body,steps,expected,flags,name='mesa.aw',version='0.7')
        # onRest só numa scene: num model a página para com WrongKind.
        self.run_host('document.requireById("caixa").onRest(parou);\nfunction parou(event) { }\n',body,
            'p.settle(1000);print(p.failure());','3\n',name='bad.aw',version='0.7')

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
                ('import "std/web.assis";\nfn main(){ let s = "a" + "b"; console::log(s); }','page-asv2'),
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

    def test_stream_worker_embeds_the_web_sdk(self):
        out=self.compile_web(COUNTER).read_bytes()
        request=b'ASC1'+struct.pack('<I',len(COUNTER.encode()))+b'\0\0\0\0'+COUNTER.encode()
        r=subprocess.run([str(base.COMPILER),'page-compile-worker'],input=request,capture_output=True,timeout=30)
        self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(r.stdout,struct.pack('<I',len(out))+out)
        page='state.setInt("count", 0);\nfunction increment(event) { state.setInt("count", state.getInt("count") + 1); }\n'
        out=self.compile_web(page,name='page.aw').read_bytes()
        for flag,ok in ((1,True),(0,False),(2,False)):
            with self.subTest(flag=flag):
                request=b'ASC1'+struct.pack('<I',len(page.encode()))+bytes([0,flag,0,0])+page.encode()
                r=subprocess.run([str(base.COMPILER),'page-compile-worker'],input=request,capture_output=True,timeout=30)
                if ok:self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(r.stdout,struct.pack('<I',len(out))+out)
                else:self.assertNotEqual(r.returncode,0);self.assertEqual(r.stdout,b'')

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
