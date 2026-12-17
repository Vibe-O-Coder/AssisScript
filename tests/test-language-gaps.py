"""Extra coverage for the language gaps found while writing the AssisBrowser (AssisBrowser
docs/LACUNAS-ASSISSCRIPT.md, December 2026): disjoint borrows per field,
borrow(static) results, joined text literals, b"..." byte literals, val
slices and pure fn over slices, binary::Buffer.append_int, moving a field in a
method of a class with drop, address_of and reassigning own locals. The
per-gap cases live in tests/cases and tests/rejections; this file adds the
combinations: assigning a field while the right side borrows a sibling,
swapping own fields, borrow(static) deduced from literal returns.
Runs in the default safe profile, without --legacy."""
import importlib
import json
import subprocess
import unittest

base = importlib.import_module('test-evolution')

A = ('class A { private let x:int; fn init(borrow mut self,v:int):void{self.x=v;}\n'
     '  fn get(borrow self):int{return self.x;} fn inc(borrow mut self):void{self.x++;} }\n')
B = ('class B { private let y:int; fn init(borrow mut self,v:int):void{self.y=v;}\n'
     '  fn usa(borrow mut self,borrow a:A):int{self.y=self.y+a.get();return self.y;}\n'
     '  fn mexe(borrow mut self,borrow mut a:A):void{a.inc();} }\n')


def holder(body, extra=''):
    return (A + B + 'fn le(borrow c:C):int{return 1;}\n'
            'class C { private own a:A; private own b:B; private let n:int;\n'
            '  fn init(borrow mut self):void{self.a=new A(2);self.b=new B(3);}\n'
            '  fn tudo(borrow mut self):int{return 0;}\n' + extra +
            '  fn run(borrow mut self):int{ ' + body + ' } }\n'
            'fn main():void{ own c:C=new C(); print(c.run()); }\n')


class LanguageGaps(unittest.TestCase):
    setUp = base.Evolution.setUp
    source = base.Evolution.source

    def invoke(self, *args, input=None):
        base.INVOCATIONS += 1
        return subprocess.run([str(base.COMPILER), *map(str, args)], input=input,
                              capture_output=True, text=True, encoding='utf-8', timeout=30)

    def accepted(self, text, stdout, targets=('windows-x64', 'linux-x64', 'linux-arm64', 'macos-arm64')):
        file = self.source(text)
        for flags in [[], ['--no-opt'], ['--no-ssa']]:
            ran = self.invoke('run', file, '--debug', *flags)
            self.assertEqual((ran.returncode, ran.stdout, ran.stderr), (0, stdout, ''), (flags, text))
        for target in targets:
            binary = self.temp / ('saida-' + target)
            built = self.invoke('build', file, '--target', target, '-o', binary)
            self.assertEqual(built.returncode, 0, built.stderr)

    def rejected(self, text, message):
        file = self.source(text)
        for flags in [[], ['--no-opt']]:
            result = self.invoke('check', file, *flags, '--diagnostics=json')
            self.assertEqual(result.returncode, 1, (text, result.stdout))
            diagnostic = json.loads(result.stderr)
            self.assertIn(message, diagnostic['message'], text)

    # 1. Disjoint borrows per field
    def test_fields_borrow_independently(self):
        self.accepted(holder('return self.b.usa(self.a);'), '5\n')
        self.accepted(holder('self.b.mexe(self.a); return self.a.get();'), '3\n')
        self.accepted(holder('borrow x:A=self.a; borrow mut y:B=self.b; return x.get()+y.usa(x);'), '7\n')
        self.accepted(holder('self.n=self.b.usa(self.a); return self.n;'), '5\n')
        self.accepted(holder('borrow x:A=self.a; return le(self);'), '1\n')

    def test_field_borrows_still_conflict(self):
        self.rejected(holder('borrow mut x:A=self.a; return self.b.usa(self.a);'), 'borrow')
        self.rejected(holder('borrow mut x:A=self.a; self.a.inc(); return 0;'), 'borrow')
        self.rejected(holder('borrow x:A=self.a; return self.tudo();'), 'acesso exclusivo')
        self.rejected(holder('borrow mut x:B=self.b; return le(self);'), 'borrow mut ativo')
        self.rejected(holder('borrow x:A=self.a; self.b.mexe(self.a); return 0;'), 'borrow incompatível')
        self.rejected(holder('borrow x:A=self.a; own z:A=move(self.a); self.a=move(z); return 0;'), 'borrow ativo')
        self.rejected(holder('borrow x:A=self.a; self.a=new A(1); return x.get();'), 'borrow ativo')

    # 2. borrow(static)
    def test_static_text_results(self):
        self.accepted(
            'fn nome(codigo:int):slice<byte>{ if(codigo==1){return utf8("um");} return "outro"; }\n'
            'fn explicito():borrow(static) slice<byte>{ return b"\\x00\\x01"; }\n'
            'fn repassa():borrow(static) slice<byte>{ return explicito(); }\n'
            'fn main():void{ print(nome(1)); print(nome(2)); print(len(repassa()));\n'
            '  borrow x:slice<byte>=nome(1); print(x); }\n',
            'um\noutro\n2\num\n')
        self.rejected('fn ruim(borrow a:slice<byte>):borrow(static) slice<byte>{ return a; }\n'
                      'fn main():void{ print(ruim("x")); }\n', 'borrow(static)')
        self.rejected('fn ruim():borrow mut(static) slice<byte>{ return "a"; }\nfn main():void{}\n',
                      'só existe para leitura')

    # 3 and 4. Joined literals and byte literals
    def test_joined_and_byte_literals(self):
        self.accepted(
            'const TITULO: text = "linha um, "\n    "linha dois";\n'
            'fn assinatura():slice<byte>{ return b"\\x89PNG\\r\\n\\x1a\\n"; }\n'
            'fn main():void{\n'
            '  borrow s:slice<byte>=assinatura();\n'
            '  print(len(s)); print(s[0]); print(s[1]); print(s[7]);\n'
            '  borrow t:slice<byte>=b"ab" b"\\xff";\n'
            '  print(len(t)); print(t[2]);\n'
            '  print(TITULO);\n'
            '  borrow u:slice<byte>=utf8("x" "y");\n'
            '  print(len(u)); print(len(utf8("\\x89")));\n}\n',
            '8\n137\n80\n10\n3\n255\nlinha um, linha dois\n2\n2\n')
        self.rejected('fn main():void{ borrow s:slice<byte>=b"\\u00e9"; }\n', '\\xHH')
        self.rejected('fn main():void{ borrow s:slice<byte>=b"\\x8"; }\n', 'dois dígitos')

    # 5. val slices and pure fn over slices
    def test_val_slice_and_pure_slices(self):
        self.accepted(
            'pure fn soma(s:slice<byte>):int{ let t:int=0; let i:int=0; while(i<len(s)){t+=int(s[i]);i++;} return t; }\n'
            'pure fn conta(s:slice<byte>,c:byte,i:int,acc:int):int{ if(i>=len(s)){return acc;}\n'
            '  if(s[i]==c){return conta(s,c,i+1,acc+1);} return conta(s,c,i+1,acc); }\n'
            'fn main():void{ val s:slice<byte>="abc"; print(len(s)); print(soma(s)); print(soma(b"\\x01\\x02"));\n'
            '  print(conta("banana",\'a\',0,0)); }\n',
            '3\n294\n3\n3\n')
        self.rejected('pure fn f(s:slice<byte>):int{ print(1); return len(s); }\nfn main():void{}\n', 'pure')
        self.rejected('pure fn f(borrow mut s:slice<byte>):int{ return 0; }\nfn main():void{}\n', 'pure')

    # 6. Integers straight into a binary::Buffer
    def test_buffer_append_int(self):
        self.accepted(
            'import "std/binary.assis";\n'
            'fn main():void{ own b=new binary::Buffer();\n'
            '  b.append_int(0); b.push(\' \'); b.append_int(42); b.push(\' \'); b.append_int(-7); b.push(\' \');\n'
            '  b.append_int(9223372036854775807); b.push(\' \'); b.append_int(-9223372036854775807-1); b.push(\' \');\n'
            '  b.append_hex(u64(255),4); b.push(\' \'); b.append_hex(u64(0),1);\n'
            '  print(b.as_slice()); }\n',
            '0 42 -7 9223372036854775807 -9223372036854775808 00ff 0\n', targets=('linux-x64',))

    # 7. Methods of a class with drop may move a field and put it back
    def test_drop_class_moves_and_restores_field(self):
        program = (A + 'fn devolve(own a:A):own A{return a;}\n'
                   'final class C { private own a:A; private own b:A;\n'
                   '  fn init(borrow mut self):void{self.a=new A(2);self.b=new A(5);}\n'
                   '  fn troca(borrow mut self):int{ own x:A=move(self.a); self.a=move(self.b); self.b=move(x); return self.a.get(); }\n'
                   '  fn gira(borrow mut self):void{ self.a=devolve(move(self.a)); }\n'
                   '  fn drop(borrow mut self):void{ print(self.b.get()); } }\n'
                   'fn main():void{ own c:C=new C(); print(c.troca()); c.gira(); }\n')
        self.accepted(program, '5\n2\n')
        self.rejected(A + 'fn engole(own a:A):int{return a.get();}\n'
                      'final class C { private own a:A; fn init(borrow mut self):void{self.a=new A(2);}\n'
                      '  fn quebra(borrow mut self):int{ return engole(move(self.a)); }\n'
                      '  fn drop(borrow mut self):void{} }\nfn main():void{}\n', 'antes de sair')

    # 8. address_of
    def test_address_of_needs_unsafe(self):
        self.accepted(
            'fn main():void{ own b:*byte=alloc<byte>(16); let x:u64=u64(0); let y:u64=u64(1);\n'
            '  unsafe{ x=address_of(b); y=address_of(b); } print(x!=u64(0)); print(x==y); }\n',
            'true\ntrue\n')
        self.rejected('fn main():void{ own b:*byte=alloc<byte>(16); print(address_of(b)); }\n', 'unsafe')
        self.rejected('fn main():void{ unsafe{ print(address_of(3)); } }\n', 'buffer')

    # 9. Reassigning own locals
    def test_own_local_reassignment(self):
        self.accepted(
            A + 'fn engole(own t:A):int{return t.get();}\n'
            'fn main():void{ own t:A=new A(1); print(engole(move(t))); t=new A(2); print(t.get());\n'
            '  t=new A(3); let i:int=0; while(i<3){ t=new A(10+i); i++; } print(t.get());\n'
            '  own a:Array<int>=[1,2]; a=[3,4,5]; print(len(a)); }\n',
            '1\n2\n12\n3\n')
        self.rejected(A + 'fn main():void{ own t:A=new A(1); borrow b:A=t; t=new A(2); print(b.get()); }\n', 'borrow ativo')
        self.rejected(A + 'fn engole(own t:A):int{return t.get();}\n'
                      'fn main():void{ own t:A=new A(1); print(engole(move(t))); let i:int=0;\n'
                      '  while(i<3){ t=new A(i); i++; } print(t.get()); }\n', 'fora do laço')


if __name__ == '__main__':
    unittest.main(verbosity=2)
