"""Validate native compiler hosts and ELF/PE/Mach-O x64/ARM64 outputs."""
import argparse
import hashlib
import json
import re
import os
from pathlib import Path
import platform
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--execution', choices=['native', 'qemu', 'rosetta'], default='native')
    parser.add_argument('--expect-host', choices=['x86_64', 'arm64'])
    args = parser.parse_args()
    compiler = Path(os.environ.get('ASSIS_BIN', ROOT / 'bin' / ('assis.exe' if os.name == 'nt' else 'assis'))).resolve()
    machine = platform.machine().lower()
    arch = 'arm64' if machine in ('aarch64', 'arm64') else 'x86_64' if machine in ('amd64', 'x86_64') else machine
    target = 'windows-x64' if os.name == 'nt' else 'macos-x64' if sys.platform == 'darwin' else 'linux-x64'
    if arch=='arm64' and args.execution=='native': target=target.replace('-x64','-arm64')
    runner = {'native': [], 'qemu': ['qemu-x86_64'], 'rosetta': ['/usr/bin/arch', '-x86_64']}[args.execution]
    report = dict(platform=sys.platform, hostArchitecture=arch, execution=args.execution,
                  outputArchitecture='arm64' if target.endswith('arm64') else 'x86_64', nativeArm64Execution=arch=='arm64' and args.execution=='native', passed=False, cases=[])
    args.output.parent.mkdir(parents=True, exist_ok=True)

    def invoke(*command):
        result = subprocess.run(list(map(str, command)), capture_output=True, text=True, encoding='utf-8', timeout=40)
        return result

    def checked(*command):
        result = invoke(*command)
        if result.returncode:
            raise AssertionError(f'{command}: exit {result.returncode}\n{result.stdout}{result.stderr}')
        return result

    def assert_format(path, destination):
        data = path.read_bytes()
        if destination in ('linux-x64','linux-arm64'):
            assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == (183 if destination.endswith('arm64') else 62), 'Expected x86_64 ELF64'
        elif destination == 'windows-x64':
            offset = struct.unpack_from('<I', data, 0x3c)[0]
            assert data[:2] == b'MZ' and data[offset:offset+4] == b'PE\0\0', 'Expected PE signature'
            assert struct.unpack_from('<H', data, offset+4)[0] == 0x8664, 'Expected x86_64 PE'
        else:
            assert struct.unpack_from('<II', data) == (0xfeedfacf, 0x0100000c if destination.endswith('arm64') else 0x01000007), 'Expected x86_64 Mach-O'

    # The same sources and independent expected results run on every host.
    cases = [
        ('branches', 'pure fn double(n:int):int{return n*2;}',
         'let sum:int=0;for(let i:int=0;i<10;i+=1){if(i%2==0){sum+=double(i);}}print(sum);', 0, '40\n'),
        ('widths', '', 'let a:i8=i8(127);a+=i8(1);let b:u64=u64(0xffffffffffffffff);'
         'if(b>u64(0)){b>>=63;}print(a,b);', 0, '-128 1\n'),
        ('increment', '', 'let a:i8=i8(127);a++;let b:u64=u64(0);--b;'
         'let f:f32=f32(1.5);++f;f--;assert(f==f32(1.5));'
         'let n:int=0;for(let i:int=0;i<4;++i){if(i==1){continue;}n++;}print(a,b,n);',
         0, '-128 18446744073709551615 3\n'),
        ('ieee', '', 'let z:f64=0.0;let n:f64=z/z;if(n!=n&&!(n<z)){print(42);}let f:f32=f32(1.5);f*=f32(2.0);print(f);',
         0, '42\n0x1.8000000000000p+1\n'),
        ('ownership', '', 'own a:Array<int>=[1,2,3];a.push(4);let sum:int=0;'
         'for(let i:int=0;i<len(a);i+=1){own p:*int=alloc<int>(1);p[0]=a[i];sum+=p[0];}print(sum);', 0, '10\n'),
        ('lazy', '', 'let z:int=0;let no:bool=false;let yes:bool=true;'
         'if((no&&bool(1/z))||(!no&&yes)){print(42);}if(!(yes||bool(1/z))){print(99);}', 0, '42\n'),
        ('utf8', '', 'print(utf8("a\\0b"));', 0, 'a\0b\n'),
        ('owned-mutation', 'import "std/owned.assis";struct Item{let n:int;own data:*byte;}',
         'own items:owned::OwnedArray<Item>=new owned::OwnedArray<Item>();'
         'for(let i:int=0;i<17;i++){items.push(new Item(i,alloc<byte>(1)));}'
         '{borrow mut entry:Item=items.get_mut(0);entry.n=42;}'
         'own old:Item=items.replace(0,new Item(9,alloc<byte>(1)));'
         'own removed:Item=items.swap_remove(1);'
         '{borrow entry:Item=items.get(1);print(old.n,removed.n,entry.n,items.size());}'
         'items.clear();items.clear();items.push(new Item(7,alloc<byte>(1)));'
         '{borrow entry:Item=items.get(0);print(entry.n);}', 0, '42 1 16 16\n7\n'),
        ('arena', 'import "std/arena.assis";',
         'own a:arena::Arena<*int>=new arena::Arena<*int>(1,7,1,2);'
         'let h:arena::Handle=new arena::Handle();'
         '{own r:arena::Insertion<*int>=a.insert(alloc<int>(1));'
         'match(move(r)){Inserted(x){h=x;}Rejected(c,v){assert(false);}}}'
         '{borrow mut p:*int=a.get_mut(h);p[0]=42;}'
         '{own r:arena::Removal<*int>=a.remove(h);'
         'match(move(r)){Missing{assert(false);}Removed(v){print(v[0]);}}}'
         'assert(!a.contains(h) && a.reset(2));a.close();a.close();', 0, '42\n'),
        ('fallible-allocation', 'import "std/memory.assis";',
         'own b:ByteBuffer=new ByteBuffer(12);assert(b.try_resize(4));b.set(3,byte(42));'
         'assert(!b.try_reserve(9) && b.try_reserve(8));'
         'own p:*int=try_alloc<int>(9223372036854775807);assert(p==null);'
         'own zero:*u16=try_alloc<u16>(0);assert(zero!=null && len(zero)==0);'
         'print(b.size(),b.capacity(),int(b.get(3)));b.release();assert(b.try_resize(12));',
         0, '4 8 42\n'),
        ('shared-buffer-budget', 'import "std/buffers.assis";',
         'own p:buffers::BufferPool=try_new buffers::BufferPool(1,12,2,8);assert(p!=null && p.is_open());'
         'val r:buffers::Creation=p.try_create(4);'
         'match(r){Created(h){p.set(h,3,byte(42));assert(!p.try_reserve(h,9));'
         'assert(p.try_reserve(h,8));print(p.used_bytes(),int(p.get(h,3)));'
         'assert(p.erase(h) && !p.contains(h) && p.used_bytes()==0);}Rejected(code){assert(false);}}', 0, '8 42\n'),
        ('buffer-preallocation', 'import "std/buffers.assis";',
         'own p:buffers::BufferPool=try_new buffers::BufferPool(1,0,4,2);'
         'val r:buffers::Preparation=p.prepare_slots(4);'
         'match(r){Ready(n){assert(n==4);}Incomplete(c,n){assert(false);}}'
         'val s:buffers::Creation=p.try_create(0);'
         'match(s){Created(id){print(p.ready_slots(),p.slots_used());assert(p.erase(id));}'
         'Rejected(c){assert(false);}}print(p.ready_slots(),p.used_bytes());', 0, '3 4\n4 0\n'),
        ('document-tree', 'import "std/doctree.assis";',
         'own tree:doctree::Tree=try_new doctree::Tree(1,1024,8,100);assert(tree!=null && tree.is_open());'
         'val first:doctree::Append=tree.try_append(new doctree::NodeId(),1,utf8(""));'
         'match(first){Appended(root){val second:doctree::Append=tree.try_append(root,2,utf8("ok"));'
         'match(second){Appended(child){print(tree.size(),tree.used_bytes());'
         'assert(!tree.try_reparent(root,child) && tree.erase_subtree(child));'
         'print(tree.size(),tree.used_bytes());}Rejected(code){assert(false);}}'
         '}Rejected(code){assert(false);}}tree.close();', 0, '2 258\n1 128\n'),
        ('document-memory', 'import "std/documents.assis";',
         'own s:documents::Store=try_new documents::Store(800,8,100);assert(s.begin(1,utf8(""))==0);'
         '{borrow mut d:documents::Document=s.candidate();val r:doctree::Append=d.try_append(new doctree::NodeId(),1,utf8(""));'
         'match(r){Appended(id){}Rejected(c){assert(false);}}}'
         'assert(s.commit(1) && s.storage_bytes()==544);'
         'assert(s.begin(2,utf8("x"))==4 && s.begin(2,utf8(""))==0);'
         'assert(!s.commit(2) && s.abort(2));print(s.storage_bytes());s.close();print(s.storage_bytes());',
         0, '544\n72\n'),
        ('htdl-parser', 'import "std/htdl.assis";',
         'own s:documents::Store=try_new documents::Store(100000,1000,100);'
         'val r:htdl::Diagnostic=htdl::load(s,1,utf8("<div type=document version=\'0.1\' lang=en><div type=head><div type=title>T</div></div><div type=body><div type=paragraph id=p>ok &amp; x</div></div></div>"));'
         'assert(r.code==0);borrow t:doctree::Tree=s.active_document().nodes();'
         'print(htdl::kind(t,htdl::find_id(t,utf8("p"))));', 0, '6\n'),
        ('trap', '', 'let z:int=0;print(1/z);', 70, ''),
        ('fallible-slots', 'import "std/arena.assis";struct Item{let n:int;own data:*byte;}',
         'own a:arena::Arena<Item>=try_new arena::Arena<Item>(1,2,4,8);assert(a!=null);'
         'val r:arena::InsertStatus=a.try_insert(try_new Item(42,try_alloc<byte>(1)));'
         'match(r){Inserted(h){assert(a.contains(h));print(a.get(h).n);}Rejected(code){assert(false);}}', 0, '42\n'),
        ('arena-removal', 'import "std/arena.assis";struct Item{let n:int;own data:*byte;}',
         'own a:arena::Arena<Item>=new arena::Arena<Item>(1,2,4,8);'
         'val r:arena::InsertStatus=a.try_insert(new Item(42,alloc<byte>(1)));'
         'match(r){Inserted(h){own value:Item=a.take(h);assert(!a.erase(h));print(value.n,a.size());}'
         'Rejected(code){assert(false);}}'
         'val s:arena::InsertStatus=a.try_insert(new Item(7,alloc<byte>(1)));'
         'match(s){Inserted(h){assert(a.erase(h) && !a.erase(h));}Rejected(code){assert(false);}}'
         'own b:owned::OwnedArray<Item>=new owned::OwnedArray<Item>();'
         'for(let i:int=0;i<9;i++){b.push(new Item(i,alloc<byte>(1)));}'
         'own removed:Item=b.swap_remove(0);assert(removed.n==0 && b.get(0).n==8 && b.size()==8);', 0, '42 0\n'),
    ]
    try:
        assert args.expect_host is None or arch == args.expect_host, f'Expected {args.expect_host} host, got {machine}'
        assert arch in ('arm64','x86_64'), 'Unsupported host architecture'
        assert args.execution != 'qemu' or (arch == 'arm64' and sys.platform == 'linux'), 'QEMU job requires Linux ARM64'
        assert args.execution != 'rosetta' or (arch == 'arm64' and sys.platform == 'darwin'), 'Rosetta job requires macOS ARM64'
        report['compilerSha256'] = hashlib.sha256(compiler.read_bytes()).hexdigest()
        report['version'] = checked(compiler, 'version').stdout.strip()
        report['doctor'] = checked(compiler, 'doctor').stdout
        if arch == 'arm64':
            assert 'ARM64' in report['version'], 'Compiler must be built for the native ARM64 host'
        with tempfile.TemporaryDirectory(prefix='assis-ports-') as directory:
            folder = Path(directory)
            for name, helper, body, code, stdout in cases:
                source = folder / (name+'.assis')
                source.write_text(helper+'safe fn main():int{'+body+'return 0;}', encoding='utf-8')
                checked(compiler, 'check', source)
                ir = json.loads(checked(compiler, 'ir', source).stdout)
                assert ir['valueFormat'] == 'AssisScript-ScalarIR-v1'
                assert ir['backendFormat'] == 'AssisScript-TypedIR-v1' and ir['astFallbacks'] == 0
                report['backendFormat'] = ir['backendFormat']
                for optimized in [True, False]:
                    flags = [] if optimized else ['--no-opt']
                    outputs = {}
                    for destination in ['linux-x64', 'windows-x64', 'macos-x64', 'linux-arm64', 'macos-arm64']:
                        binary = folder / (name+'-'+destination+('' if optimized else '-no-opt')+('.exe' if destination == 'windows-x64' else ''))
                        checked(compiler, 'build', source, '--target', destination, '--debug', '-o', binary, *flags)
                        assert_format(binary, destination)
                        outputs[destination] = binary
                    binary = outputs[target]
                    result = invoke(*runner, binary)
                    assert (result.returncode, result.stdout) == (code, stdout), f'{name}, optimize={optimized}: {result.returncode}, {result.stdout!r}, {result.stderr}'
                    if code:
                        assert 'assis: erro' in result.stderr
                    else:
                        assert result.stderr == '', result.stderr
                    report['cases'].append(dict(name=name, optimized=optimized, passed=True,
                        target=target, returnCode=result.returncode,
                        binaries={key: hashlib.sha256(value.read_bytes()).hexdigest() for key,value in outputs.items()}))
                    print(f'{name} ({"optimized" if optimized else "no-opt"}): PASS', flush=True)
            invalid = folder / 'invalid.assis'
            invalid.write_text('safe fn main():int{let x:int="invalid";return 0;}', encoding='utf-8')
            result = invoke(compiler, 'check', invalid, '--diagnostics=json')
            assert result.returncode == 1 and re.fullmatch(r'A(001|[1-5]00)', json.loads(result.stderr)['code'])
            report['rejectedInvalidSource'] = True
        report['passed'] = True
    except Exception as error:
        report['error'] = str(error)
        print(str(error), file=sys.stderr)
    finally:
        args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False)+'\n', encoding='utf-8', newline='\n')
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
