"""Render the example smoke paths with the native Windows test provider."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = '''
extern("assis_platform_v1.dll","assis_platform_v1.dll","assisp_test_control") fn visual_control(op:int,value:int):int;
extern("assis_platform_v1.dll","assis_platform_v1.dll","assisp_test_snapshot") fn visual_pixels(token:int,borrow mut pixels:*byte,size:int):int;
safe fn visual_capture(borrow mut output:File,width:int,height:int):void{
    val size:int=width*height*4;
    own pixels:*byte=try_alloc<byte>(size);
    assert(pixels!=null);
    unsafe{
        assert(visual_pixels(visual_control(8,0),pixels,size)==size);
        assert(file_write(output,pixels,size)==size);
    }
}
'''


def module(filename):
    spec = importlib.util.spec_from_file_location(filename, ROOT/'tools'/filename)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


def replace_once(source, before, after):
    assert source.count(before) == 1, before
    return source.replace(before, after, 1)


def build_sources(output):
    reading = (ROOT/'exemplos/65_frame_worker_window.assis').read_text(encoding='utf-8')
    panels = (ROOT/'exemplos/59_page_motion_window.assis').read_text(encoding='utf-8')
    forms = (ROOT/'exemplos/72_local_forms_window.assis').read_text(encoding='utf-8')
    editing = (ROOT/'exemplos/74_editable_forms_window.assis').read_text(encoding='utf-8')
    ime = editing
    catalog = (ROOT/'exemplos/63_catalog_reader_window.assis').read_text(encoding='utf-8')
    standalone = (ROOT/'exemplos/61_frame_reader_window.assis').read_text(encoding='utf-8')
    reading = replace_once(reading, '\nsafe fn main():int{', CAPTURE+'\nsafe fn main():int{')
    reading = replace_once(reading, 'if(option(utf8("--smoke"))){', '''if(option(utf8("--smoke"))){
        assert(status_line(w,0,640,420,policy)==0 && w.present()==0);
        {own picture:File=file_open("reading-100.raw",1);assert(picture!=null);
         visual_capture(picture,640,420);assert(file_close(picture)==0);}
        s.dispatch(1,1,new window::Event(0,3,7,1,9,1,10));
        for(let press:int=0;press<10;press++){
            val seq:int=11+press*2;
            assert(s.dispatch(1,1,new window::Event(0,3,7,1,13,1,seq)).status==0);
            s.dispatch(1,1,new window::Event(0,3,7,1,13,0,seq+1));
        }
        let counter:int=0;
        for(let turn:int=0;turn<5000;turn++){
            assert(s.advance(monotonic_ms())>=0);
            if(s.result().code==2){counter=s.result().result;if(counter==10){break;}}
            sleep_ms(1);
        }
        assert(counter==10 && s.queued()==0);
        assert(status_line(w,counter,640,420,policy)==0 && w.present()==0);
        {own picture:File=file_open("reading-counter.raw",1);assert(picture!=null);
         visual_capture(picture,640,420);assert(file_close(picture)==0);}''')
    reading = replace_once(reading,
        's.dispatch(1,1,new window::Event(0,3,7,1,17,1,1));s.dispatch(1,1,new window::Event(0,3,7,1,65,1,2));',
        's.dispatch(1,1,new window::Event(0,3,7,1,17,1,40));s.dispatch(1,1,new window::Event(0,3,7,1,65,1,41));')
    reading = replace_once(reading, 'assert(len(s.snapshot().reading.selected_text())==selected);',
        'assert(selected>0 && len(s.snapshot().reading.selected_text())==selected);'
        'assert(status_line(w,counter,640,420,policy)==0 && w.present()==0);'
        '{own picture:File=file_open("reading-200.raw",1);assert(picture!=null);'
        'visual_capture(picture,640,420);assert(file_close(picture)==0);}')
    panels = replace_once(panels, '\nsafe fn main():int{', CAPTURE+'\nsafe fn main():int{')
    panels = replace_once(panels, 'if(option(utf8("--smoke"))){',
        'if(option(utf8("--smoke"))){'
        '{own picture:File=file_open("panels-initial.raw",1);assert(picture!=null);'
        'visual_capture(picture,600,360);assert(file_close(picture)==0);}')
    panels = replace_once(panels, 'assert(drawing.frame.box(2).bounds.y>before_left',
        '{own picture:File=file_open("panels-moved.raw",1);assert(picture!=null);'
        'visual_capture(picture,600,360);assert(file_close(picture)==0);}'
        'assert(drawing.frame.box(2).bounds.y>before_left')
    forms = replace_once(forms, '\nsafe fn smoke(', CAPTURE+'\nsafe fn smoke(')
    for state, marker in [('unchecked', '    assert(session.snapshot().frame.checked(check)==0);\n    assert(session.dispatch(1'),
                          ('checked', '    assert(session.publish_reflow(window)==0 && window.present()==0);'),
                          ('200', '    print("FORMS WINDOW"')]:
        capture = (f'    {{own picture:File=file_open("forms-{state}.raw",1);assert(picture!=null);'
                   'visual_capture(picture,620,360);assert(file_close(picture)==0);}\n')
        if state == 'checked':
            forms = replace_once(forms, marker, marker+'\n'+capture)
        else:
            forms = replace_once(forms, marker, capture+marker)
    editing = replace_once(editing, '\nsafe fn smoke(', CAPTURE+'\nsafe fn smoke(')
    for state, marker in [('initial', '    if(option()){'), ('200', '    print("EDITABLE FORM"')]:
        editing = replace_once(editing, marker,
            f'    {{own picture:File=file_open("editing-{state}.raw",1);assert(picture!=null);\n'
            '     visual_capture(picture,640,400);assert(file_close(picture)==0);}\n'+marker)
    editing = replace_once(editing, '    print("EDITABLE FORM",session.snapshot().frame.version());',
        '''    print("EDITABLE FORM",session.snapshot().frame.version());
    val bounds:pageframe::Rect=session.snapshot().frame.edit_bounds(4);
    assert(session.dispatch(4,new window::Event(0,7,7,1,bounds.x,bounds.y,20)).kind==0);
    assert(session.dispatch(4,new window::Event(0,4,7,1,bounds.x+200,bounds.y,21)).kind==14);
    assert(session.preview_drag(window,4,20,name,policy)==204);
    assert(session.preview_drag(window,4,21,name,policy)==0 && window.present()==0);
    assert(session.snapshot().fields.selection(name).anchor==6 && session.snapshot().fields.selection(name).caret==6);
    {own picture:File=file_open("editing-preview.raw",1);assert(picture!=null);
     visual_capture(picture,640,400);assert(file_close(picture)==0);}
    assert(session.dispatch(4,new window::Event(0,10,7,1,0,0,22)).kind==0);
    assert(session.preview_drag(window,4,21,name,policy)==204);
    assert(pagepresent::clear_edit_preview(window)==0 && window.present()==0);
    {own picture:File=file_open("editing-cancelled.raw",1);assert(picture!=null);
     visual_capture(picture,640,400);assert(file_close(picture)==0);}
    assert(session.dispatch(4,new window::Event(0,7,7,1,bounds.x,bounds.y,23)).kind==0);
    assert(session.dispatch(4,new window::Event(0,4,7,1,bounds.x+200,bounds.y,24)).kind==14);
    assert(session.preview_drag(window,4,24,name,policy)==0);
    assert(session.dispatch(4,new window::Event(0,8,7,1,bounds.x+200,bounds.y,25)).kind==12);
    assert(session.edit_field(4,25,name,640,400,0,131072,policy,pagepresent::measure)==0);
    assert(session.publish_reflow(window)==0 && window.present()==0);
    assert(session.snapshot().fields.selection(name).anchor==0 && session.snapshot().fields.selection(name).caret==6);
    {own picture:File=file_open("editing-drag.raw",1);assert(picture!=null);
     visual_capture(picture,640,400);assert(file_close(picture)==0);}''')
    standalone = replace_once(standalone, '\nsafe fn main():int{', CAPTURE+'\nsafe fn main():int{')
    standalone = replace_once(standalone, '    if(option(utf8("--smoke"))){',
        '''    if(option(utf8("--smoke"))){
        {own picture:File=file_open("standalone-100.raw",1);assert(picture!=null);
         visual_capture(picture,640,420);assert(file_close(picture)==0);}''')
    standalone = replace_once(standalone, '        assert(len(s.snapshot().reading.selected_text())==selected);',
        '''        {own picture:File=file_open("standalone-200.raw",1);assert(picture!=null);
         visual_capture(picture,640,420);assert(file_close(picture)==0);}
        assert(selected>0 && len(s.snapshot().reading.selected_text())==selected);''')
    catalog = replace_once(catalog, '\nsafe fn main():int{', CAPTURE+'\nsafe fn main():int{')
    catalog = replace_once(catalog, '        val end:doctree::NodeId=', '''        {
            own picture:File=file_open("html-imported.raw",1);assert(picture!=null);
            visual_capture(picture,640,420);assert(file_close(picture)==0);
        }
        val end:doctree::NodeId=''')
    catalog = replace_once(catalog, '        print("HTML WINDOW",', '''        {
            own picture:File=file_open("html-fragment.raw",1);assert(picture!=null);
            visual_capture(picture,640,420);assert(file_close(picture)==0);
        }
        print("HTML WINDOW",''')
    ime = replace_once(ime, '\nsafe fn smoke(', CAPTURE+'''
platform("windows-x64"){
extern("assis_platform_v1.dll","assis_platform_v1.dll","assisp_test_control")
fn test_control(operation:int,value:int):int;
extern("assis_platform_v1.dll","assis_platform_v1.dll","assisp_test_ime_start")
fn test_ime_start(window:int):i32;
extern("assis_platform_v1.dll","assis_platform_v1.dll","assisp_test_ime_submit")
fn test_ime_submit(window:int,borrow units:*u16,count:int):i32;
extern("user32.dll","user32.dll","SendMessageW")
fn test_send(hwnd:int,message:u32,key:u64,flags:int):int;
}
safe fn wait_kind(borrow mut window:window::Window,kind:int):window::Event{
    for(let i:int=0;i<64;i++){
        val event:window::Event=window.poll(0);
        if(event.status!=0 || event.kind==kind){return event;}
    }
    return new window::Event(-6,0,0,0,0,0,0);
}
safe fn verify_ime(borrow mut session:framehost::Session,borrow mut window:window::Window,
        policy:reader::Preferences):int{
    val token:int=window.platform_token();
    unsafe{val hwnd:int=test_control(4,token);assert(hwnd!=0);test_send(hwnd,u32(256),u64(9),1);}
    val key:window::Event=wait_kind(window,3);
    assert(key.status==0 && key.arg0==9 && session.dispatch(1,key).kind==1);
    assert(session.reflow(640,400,0,131072,0,true,policy,pagepresent::measure)==0);
    assert(session.publish_reflow(window)==0 && window.present()==0);
    {own picture:File=file_open("ime-before.raw",1);assert(picture!=null);
     visual_capture(picture,640,400);assert(file_close(picture)==0);}
    own units:*u16=alloc<u16>(4);
    units[0]=u16(26481);units[1]=u16(20140);units[2]=u16(55357);units[3]=u16(56898);
    unsafe{assert(test_ime_start(token)==i32(0) && test_ime_submit(token,units,4)==i32(0));}
    val event:window::Event=wait_kind(window,15);
    assert(event.status==0 && event.arg1==1);
    val commit:viewer::Change=session.dispatch(2,event);
    assert(commit.kind==15 && len(session.snapshot().fields.value(commit.node))==0);
    own result:pageime::Result=try_new pageime::Result(window,event);
    assert(result!=null && result.status()==10);
    assert(session.paste_field(2,event.request_id,commit.node,640,400,0,131072,policy,pagepresent::measure,result.data())==0);
    assert(len(session.snapshot().fields.value(commit.node))==0);
    assert(session.publish_reflow(window)==0 && window.present()==0);
    borrow displayed:slice<byte>=session.snapshot().fields.value(commit.node);
    borrow expected:slice<byte>=utf8("東京🙂");
    assert(len(displayed)==len(expected));
    for(let i:int=0;i<len(expected);i++){assert(displayed[i]==expected[i]);}
    {own picture:File=file_open("ime-confirmed.raw",1);assert(picture!=null);
     visual_capture(picture,640,400);assert(file_close(picture)==0);}
    print("IME WINDOW",session.snapshot().frame.version(),len(displayed));
    return 0;
}
safe fn smoke(''')
    ime = replace_once(ime, 'val code:int=smoke(session,window,policy);',
                       'val code:int=verify_ime(session,window,policy);')
    paths = []
    for name, source in [('reading', reading), ('panels', panels), ('forms', forms), ('editing', editing),
                         ('standalone', standalone), ('catalog', catalog), ('ime', ime)]:
        path = output/f'{name}.assis'
        path.write_text(source, encoding='utf-8', newline='\n')
        paths.append(path)
    return paths


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--without-worker', action='store_true',
                        help='run standalone reading and graphics when worker isolation is unavailable')
    args = parser.parse_args()
    if os.name != 'nt':
        parser.error('Windows native provider required')
    compiler = Path(os.environ['ASSIS_BIN']).resolve()
    out = args.output.resolve()
    work = ROOT/'build/visual-oracle'
    work.mkdir(parents=True, exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)
    provider = work/'assis_platform_v1.dll'
    module('build-platform.py').build(provider, testing=True)
    worker = None if args.without_worker else module('build-page-worker.py').build(work, compiler)
    paths = build_sources(work)
    sizes = {'reading-100': (640,420), 'reading-counter': (640,420), 'reading-200': (640,420),
             'panels-initial': (600,360), 'panels-moved': (600,360),
             'forms-unchecked': (620,360), 'forms-checked': (620,360), 'forms-200': (620,360),
             'editing-initial': (640,400), 'editing-200': (640,400),
             'editing-drag': (640,400), 'editing-preview': (640,400), 'editing-cancelled': (640,400),
             'standalone-100': (640,420), 'standalone-200': (640,420),
             'ime-before': (640,400), 'ime-confirmed': (640,400),
             'html-imported': (640,420), 'html-fragment': (640,420)}
    if not worker:
        paths = [path for path in paths if path.stem != 'reading']
        sizes = {name: size for name, size in sizes.items() if not name.startswith('reading-')}
    modes = {}
    runs = {}
    for mode in ('optimized', 'reference'):
        run_dir = work/mode
        run_dir.mkdir(exist_ok=True)
        for name in sizes:
            (run_dir/f'{name}.raw').unlink(missing_ok=True)
        environment = dict(os.environ, PATH=str(work)+os.pathsep+os.environ['PATH'])
        modes[mode] = {}
        runs[mode] = {}
        for path in paths:
            binary = run_dir/(path.stem+'.exe')
            flags = ['--no-opt'] if mode == 'reference' else []
            subprocess.run([compiler,'build',path,'--safe','--debug','-o',binary,*flags], cwd=ROOT, check=True)
            extra = [compiler, worker['worker']] if path.stem == 'reading' else []
            smoke = '--html-smoke' if path.stem == 'catalog' else '--smoke'
            run = subprocess.run([binary,*extra,smoke], cwd=run_dir, env=environment,
                                 capture_output=True, text=True, timeout=30)
            expected = {'reading': 'FRAME WORKER WINDOW 2 11', 'panels': 'MOTION FRAME 2 10',
                        'forms': 'FORMS WINDOW 3 1', 'editing': 'EDITABLE FORM 4',
                        'standalone': 'READING FRAME 2 6', 'catalog': 'HTML WINDOW 2 9',
                        'ime': 'IME WINDOW 3 10'}[path.stem]
            assert (run.returncode, run.stdout.strip(), run.stderr) == (0, expected, ''), (
                path.stem, run.returncode, run.stdout, run.stderr)
            runs[mode][path.stem] = dict(stdout=run.stdout.strip(), stderr=run.stderr, sha256=sha(binary))
        for name, size in sizes.items():
            raw = (run_dir/f'{name}.raw').read_bytes()
            assert len(raw) == size[0]*size[1]*4
            modes[mode][name] = raw
    assert modes['optimized'] == modes['reference']
    images = {name: Image.frombytes('RGB', size, modes['optimized'][name], 'raw', 'BGRX')
              for name,size in sizes.items()}
    panels = ImageChops.difference(images['panels-initial'], images['panels-moved']).getbbox()
    checkbox = ImageChops.difference(images['forms-unchecked'], images['forms-checked']).getbbox()
    form_zoom = ImageChops.difference(images['forms-checked'], images['forms-200']).getbbox()
    edit_zoom = ImageChops.difference(images['editing-initial'], images['editing-200']).getbbox()
    reading_zoom = ImageChops.difference(images['standalone-100'], images['standalone-200']).getbbox()
    edit_drag = ImageChops.difference(images['editing-200'], images['editing-drag']).getbbox()
    edit_preview = ImageChops.difference(images['editing-200'], images['editing-preview']).getbbox()
    html_fragment = ImageChops.difference(images['html-imported'], images['html-fragment']).getbbox()
    ime_input = ImageChops.difference(images['ime-before'], images['ime-confirmed']).getbbox()
    assert panels and panels[2] <= 240
    assert checkbox and checkbox[0] >= 24 and checkbox[2] <= 64 and checkbox[3] < 180
    assert form_zoom and form_zoom[1] < 100 and form_zoom[3] >= 339
    assert edit_zoom and edit_zoom[1] < 100 and edit_zoom[3] >= 385
    assert reading_zoom and reading_zoom[1] < 100
    assert edit_drag and edit_drag[1] > 50
    assert edit_preview and 100 < edit_preview[1] < edit_preview[3] < 200
    assert html_fragment and html_fragment[1] < 100
    assert ime_input and 100 < ime_input[1] < ime_input[3] < 200
    assert modes['optimized']['editing-200'] == modes['optimized']['editing-cancelled']
    difference_boxes = dict(panels=panels, checkbox=checkbox, form_zoom=form_zoom, edit_zoom=edit_zoom,
                            reading_zoom=reading_zoom, edit_drag=edit_drag,
                            edit_preview=edit_preview, html_fragment=html_fragment, ime_input=ime_input)
    if worker:
        counter = ImageChops.difference(images['reading-100'], images['reading-counter']).getbbox()
        zoom = ImageChops.difference(images['reading-100'], images['reading-200']).getbbox()
        assert counter and counter[1] >= 392 and counter[3] <= 420
        assert zoom and zoom[1] < 100
        difference_boxes.update(counter=counter, zoom=zoom)
    artifacts = {}
    for name, image in images.items():
        target = out/f'{name}.png'
        image.save(target)
        artifacts[target.name] = dict(width=image.width,height=image.height,sha256=sha(target))
    summary = dict(source='native GDI client raster from test-only provider', desktop_capture=False,
                   compiler_sha256=sha(compiler), provider_sha256=sha(provider),
                   worker_sha256=sha(Path(worker['worker'])) if worker else None,
                   skipped=['reading-worker'] if not worker else [], native_runs=runs, artifacts=artifacts,
                   difference_boxes=difference_boxes,
                   byte_identical_modes=True)
    (out/'visual.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8',newline='\n')
    print(json.dumps(summary['difference_boxes']))


if __name__ == '__main__':
    main()
