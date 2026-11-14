"""Validate durable queue format, restart and host scheduling."""

import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SUFFIX = ".exe" if os.name == "nt" else ""
COMPILER = Path(os.environ.get("ASSIS_BIN", ROOT / "bin" / f"assis{SUFFIX}")).resolve()
PROGRAM = r'''
import "std/crawlfrontier.assis";
safe fn main():int {
    own q:crawlfrontier::Frontier=try_new crawlfrontier::Frontier(6,10);
    assert(q!=null && q.is_open());
    if(arg_count()==1){
        assert(q.enqueue(utf8("HTTPS://EXAMPLE.test.:0443/x/../a%2f?q=1#ignored"),0)==1);
        assert(q.enqueue(utf8("https://example.test/a%2F?q=1"),0)==1);
        assert(q.enqueue(utf8("http://example.test:0081/b"),0)==2);
        assert(q.enqueue(utf8("https://another.test"),0)==3);
        val job:crawlfrontier::Job=q.claim(0);
        assert(job.id==1 && q.allowed(job,utf8("User-agent: *\nDisallow: /a"),utf8("AssisBot"))==0);
        val other:crawlfrontier::Job=q.claim(0);
        assert(other.id==3 && q.finish(other,0,false));
        assert(q.claim(0).id==0);
        own file:File=file_open("frontier.dat",1);
        assert(file!=null);
        assert(q.write(file)==0);
        assert(file_sync(file)==0);
        assert(file_close(file)==0);
        return 0;
    }
    own file:File=file_open("frontier.dat",0);
    assert(file!=null);
    val loaded:int=q.read(file);
    assert(file_close(file)==0);
    if(loaded<0){assert(q.size()==0 && q.enqueue(utf8("https://fresh.test"),0)==1);return 3;}
    assert(q.size()==3 && q.claim(9).id==0);
    val next:crawlfrontier::Job=q.claim(10);
    assert(next.id==1 && next.attempt==2);
    assert(!q.finish(new crawlfrontier::Job(1,1),10,false));
    assert(q.finish(next,12,true));
    assert(q.claim(19).id==0);
    val same:crawlfrontier::Job=q.claim(20);
    assert(same.id==2 && same.attempt==1 && q.finish(same,20,false));
    assert(q.claim(31).id==0);
    val retry:crawlfrontier::Job=q.claim(32);
    assert(retry.id==1 && retry.attempt==3 && q.finish(retry,32,true));
    assert(q.claim(71).id==0);
    val fourth:crawlfrontier::Job=q.claim(72);
    assert(fourth.id==1 && fourth.attempt==4 && q.finish(fourth,72,true));
    assert(q.claim(151).id==0);
    val last:crawlfrontier::Job=q.claim(152);
    assert(last.id==1 && last.attempt==5 && q.finish(last,152,true));
    assert(q.claim(1000).id==0);
    return 0;
}
'''


class Frontier(unittest.TestCase):
    def test_checkpoint_restart_and_corruption(self):
        with tempfile.TemporaryDirectory(dir=ROOT / "build", prefix="frontier-") as temp:
            folder = Path(temp)
            source = folder / "fixture.assis"
            source.write_text(PROGRAM, encoding="utf-8")
            checkpoint = folder / "frontier.dat"
            for flags in ([], ["--no-opt"]):
                binary = folder / f"frontier{SUFFIX}"
                self.run_checked([COMPILER, "build", source, "--safe", "--debug", *flags, "-o", binary], folder)
                self.run_checked([binary], folder)
                data = checkpoint.read_bytes()
                self.assertEqual(data[:8], b"ASSIB\x01\0\0")
                self.assertEqual(struct.unpack_from("<3q", data, 8), (10, 0, 3))
                cursor = 32
                expected = [(b"https://example.test/a%2F?q=1", (0, 1, 1, 10)),
                            (b"http://example.test:81/b", (0, 0, 0, 10)),
                            (b"https://another.test/", (0, 1, 2, 10))]
                for url, fields in expected:
                    size, *record = struct.unpack_from("<5q", data, cursor)
                    self.assertEqual((size, tuple(record), data[cursor+40:cursor+40+size]),
                                     (len(url), fields, url))
                    cursor += 40 + size
                self.assertEqual(cursor, len(data) - 8)
                checksum = 2166136261
                for octet in data[:cursor]:
                    checksum = ((checksum ^ octet) * 16777619) & 0xffffffff
                self.assertEqual(struct.unpack_from("<q", data, cursor)[0], checksum)
                self.run_checked([binary, "read"], folder)
                for damaged in (data[:-1], data + b"\0", data[:-8] + b"\0"*8):
                    checkpoint.write_bytes(damaged)
                    self.run_checked([binary, "read"], folder, code=3)

    def run_checked(self, args, directory, code=0):
        result = subprocess.run(args, cwd=directory, capture_output=True, timeout=60)
        self.assertEqual((result.returncode, result.stderr), (code, b""), result.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
