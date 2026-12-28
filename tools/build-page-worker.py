"""Build the optional trusted worker and scalar process provider on this host."""
import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess

ROOT=Path(__file__).resolve().parent.parent

def supports_host():
    """Full provider: page/frame worker programs and compile provider."""
    return platform.machine().lower() in ('x86_64','amd64') and platform.system() in ('Windows','Linux')

def supports_compile_host():
    """macOS (Intel and Apple Silicon) gets only the compile provider."""
    return supports_host() or (platform.system()=='Darwin' and platform.machine().lower() in ('x86_64','arm64'))

def build(output,compiler=None,cc=None,testing=False):
    if not supports_compile_host():
        raise RuntimeError('Worker provider supports Windows/Linux x64 and macOS only')
    output=Path(output).resolve();output.mkdir(parents=True,exist_ok=True)
    windows=os.name=='nt';macos=platform.system()=='Darwin'
    cc=cc or os.environ.get('CC') or shutil.which('clang' if macos else 'gcc') or 'C:/msys64/ucrt64/bin/gcc.exe'
    compiler=Path(compiler or os.environ.get('ASSIS_BIN',ROOT/'bin'/('assis.exe' if windows else 'assis'))).resolve()
    env=dict(os.environ,PATH=str(Path(cc).parent)+os.pathsep+os.environ.get('PATH',''))
    provider=output/('assis_worker_v1.dll' if windows else 'libassis_worker_v1.so')
    # macOS keeps the same file name: extern("libassis_worker_v1.so",...) is the
    # install name dyld looks up in DYLD_LIBRARY_PATH.
    command=[cc,'-O2','-std=c11','-Wall','-Wextra','-Werror','-Wno-misleading-indentation']
    command+=['-dynamiclib','-install_name','libassis_worker_v1.so'] if macos else ['-shared']
    if windows and testing:command+=['-DASSIS_WORKER_TESTING']
    command+=['-static-libgcc','-Wl,--no-insert-timestamp'] if windows else ['-fPIC','-pthread']
    command += [str(ROOT/'providers/worker/worker.c'),'-o',str(provider)]
    if windows:command += ['-ladvapi32','-luserenv','-lbcrypt']
    subprocess.run(command,env=env,check=True)
    if macos:
        # The frame/page worker program is Windows/Linux only; macOS ships the
        # compile provider (assw_compile_open) used by the browser.
        return dict(provider=str(provider),worker=None,cc=cc,commands=[command])
    worker=output/('page-worker.exe' if windows else 'page-worker')
    flags=['--no-opt'] if os.environ.get('ASSIS_WORKER_NO_OPT')=='1' else []
    subprocess.run([str(compiler),'build',str(ROOT/'tools/page-worker.assis'),'-o',str(worker),*flags],cwd=ROOT,env=env,check=True)
    return dict(provider=str(provider),worker=str(worker),cc=cc,commands=[command])

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--output',type=Path,default=ROOT/'build/worker');parser.add_argument('--compiler');parser.add_argument('--cc');args=parser.parse_args()
    print(json.dumps(build(args.output,args.compiler,args.cc),indent=2))
