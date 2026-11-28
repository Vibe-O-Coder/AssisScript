"""Build a matched Windows development bundle; never promote historical bin/.

Default: prepare and verify an isolated install. --prepare-only makes no claim
of installation verification. No user PATH, associations or live prefix change.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

ROOT=Path(__file__).resolve().parent.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prepare-only',action='store_true')
    parser.add_argument('--profile',choices=['frame','catalog','worker','resources'],default='frame')
    args=parser.parse_args()
    resources=args.profile=='resources'
    worker_reading=args.profile in ('worker','resources')
    catalog_reading=args.profile in ('catalog','worker','resources')
    evidence=ROOT/('docs/ecossistema/evidencias/m3-catalog-frame-2026-11-03' if catalog_reading else 'docs/ecossistema/evidencias/m5-page-frame-2026-11-02')
    stage=ROOT/('build/catalog-development-windows-20261103' if catalog_reading else 'build/development-windows-20261102')
    headless_example='62_catalog_reader.assis' if catalog_reading else '56_page_frame.assis'
    window_example='63_catalog_reader_window.assis' if catalog_reading else '57_page_frame_window.assis'
    headless_output=b'CATALOG FRAME 1 10\n' if catalog_reading else b'FRAME 8 4 1 1\nLEFT 8 28 104 16\n'
    window_output=b'CATALOG WINDOW 1 10\n' if catalog_reading else b'FRAME 1 10\n'
    if worker_reading:
        evidence=ROOT/'docs/ecossistema/evidencias/m3-frame-worker-2026-11-03'
        stage=ROOT/'build/frameworker-development-windows-20261103'
        headless_example='64_frame_worker.assis';window_example='65_frame_worker_window.assis'
        headless_output=b'FRAME WORKER 42 1 1\n';window_output=b'FRAME WORKER WINDOW 1 11\n'
    if resources:
        evidence=ROOT/'docs/ecossistema/evidencias/m3-local-resources-2026-11-04'
        stage=ROOT/'build/resources-development-windows-20261104'
        headless_example='66_resource_frame.assis';window_example='67_resource_frame_window.assis'
        headless_output=b'RESOURCE FRAME 4 0 1\n';window_output=b'FRAME WORKER WINDOW 1 11\n'
    date='20261104' if resources else '20261103' if catalog_reading else '20261102'
    shown_date='04/11/2026' if resources else '03/11/2026' if catalog_reading else '02/11/2026'

    if os.name!='nt':raise SystemExit('This development bundle targets Windows x64')
    candidate=ROOT/'build/assis.exe'
    native=json.loads((evidence/'windows.json').read_text(encoding='utf-8'))
    if not native['passed'] or native['compiler_sha256']!=sha(candidate):
        raise SystemExit('Fresh candidate does not match the recorded passing native matrix')
    # Refuse a damaged/mixed library closure before copying. The catalog controls
    # names and dependencies, not filenames inferred from a previous release.
    catalog=json.loads((ROOT/'stdlib/catalogo.json').read_text(encoding='utf-8'))
    names={json.loads(line[1:-1]).replace('\\','/') for line in (ROOT/'src/install_files.inc').read_text(encoding='utf-8').splitlines() if line.startswith('L')}
    names.update('stdlib/'+lib['name']+'.assis' for lib in catalog['libraries'])
    names.update(['bin/assis_platform_v1.dll','BUILD-INFO.json'])
    if catalog_reading:
        # These two records contain the archive hash: avoid embedding their own
        # dependency cycle. Their canonical copies are published in the repo.
        names.difference_update({'docs/ecossistema/evidencias/m3-catalog-frame-2026-11-03/summary.json','docs/ecossistema/evidencias/m3-catalog-frame-2026-11-03/development-bundle.json'})
    if worker_reading:
        names.difference_update({'docs/ecossistema/evidencias/m3-frame-worker-2026-11-03/summary.json','docs/ecossistema/evidencias/m3-frame-worker-2026-11-03/development-bundle.json'})
    if resources:
        names.difference_update({'docs/ecossistema/evidencias/m3-local-resources-2026-11-04/summary.json','docs/ecossistema/evidencias/m3-local-resources-2026-11-04/development-bundle.json','docs/ecossistema/evidencias/m3-local-resources-2026-11-04/publication.json'})
    for name in sorted(names-{'bin/assis_platform_v1.dll','BUILD-INFO.json'}):
        source=candidate if name=='bin/assis.exe' else ROOT/name
        target=stage/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(source,target)
    cc=Path(os.environ.get('ASSIS_TOOLCHAIN_BIN','C:/msys64/ucrt64/bin'))/'gcc.exe'
    environment=dict(os.environ,PATH=str(cc.parent)+os.pathsep+os.environ.get('PATH',''),PYTHONUTF8='1')
    subprocess.run([str(cc),'-O2','-std=c11','-municode','-static','-static-libgcc','-Wl,--no-insert-timestamp',
        'src/assisc.c','-o',str(stage/'bin/assis.exe')],cwd=ROOT,env=environment,check=True)
    if sha(stage/'bin/assis.exe')!=native['compiler_sha256']:
        raise SystemExit('Rebuilt sources differ from the tested compiler; run the native matrix before packaging')
    provider=[str(cc),'-O2','-std=c11','-Wall','-Wextra','-Wpedantic','-Werror','-shared','-static-libgcc',
        '-Wl,--no-insert-timestamp',str(ROOT/'providers/platform/windows.c'),'-o',str(stage/'bin/assis_platform_v1.dll'),
        '-luser32','-lgdi32','-loleacc','-loleaut32','-lole32','-luuid','-limm32']
    subprocess.run(provider,cwd=ROOT,env=environment,check=True)
    if worker_reading:
        import importlib.util
        spec=importlib.util.spec_from_file_location('matched_worker',ROOT/'tools/build-page-worker.py')
        worker_builder=importlib.util.module_from_spec(spec);spec.loader.exec_module(worker_builder)
        worker_builder.build(stage/'bin',stage/'bin/assis.exe')
        names.update({'bin/assis_worker_v1.dll','bin/page-worker.exe'})
    # Private manifest adds the matching provider and build identity only to this
    # Windows development distribution, preserving the cross-platform release.
    source_dir=ROOT/('build/resources-development-installer-source' if resources else 'build/frameworker-development-installer-source' if worker_reading else 'build/catalog-development-installer-source' if catalog_reading else 'build/development-installer-source');source_dir.mkdir(parents=True,exist_ok=True)
    for name in ['windows_setup.c','install_optional.inc','version.h']:
        shutil.copyfile(ROOT/'src'/name,source_dir/name)
    manifest='/* Matched development bundle; not a release manifest. */\n'
    manifest+=''.join('L'+json.dumps(name.replace('/','\\'))+',\n' for name in sorted(names) if not name.startswith('stdlib/') or name in {'stdlib/catalogo.json','stdlib/catalogo.sh'} or any(lib['required'] and name=='stdlib/'+lib['name']+'.assis' for lib in catalog['libraries']))
    (source_dir/'install_files.inc').write_text(manifest,encoding='utf-8',newline='\n')
    setup=[str(cc),'-O2','-std=c11','-Wall','-Wextra','-Wpedantic','-Wno-misleading-indentation',
        '-municode','-static','-static-libgcc','-s','-Wl,--no-insert-timestamp',str(source_dir/'windows_setup.c'),
        '-lshell32','-ladvapi32','-luser32','-o',str(stage/'bin/assis-setup.exe')]
    subprocess.run(setup,cwd=ROOT,env=environment,check=True)
    files=names|{'bin/assis-setup.exe','instalar-windows.cmd','desinstalar-windows.cmd','LEIA-PRIMEIRO.txt'}
    (stage/'instalar-windows.cmd').write_text('@echo off\n"%~dp0bin\\assis-setup.exe" install %*\nexit /b %errorlevel%\n',encoding='ascii')
    (stage/'desinstalar-windows.cmd').write_text('@echo off\n"%~dp0bin\\assis-setup.exe" uninstall %*\nexit /b %errorlevel%\n',encoding='ascii')
    (stage/'LEIA-PRIMEIRO.txt').write_text(
        f'AssisScript - pacote de desenvolvimento Windows x64, {shown_date}.\n'
        'Nao e release estavel nem promessa de suporte a outros sistemas.\n'
        'Compilador, bibliotecas e DLL sao preparados juntos; bin/ historico nao e atualizado.\n'
        'Veja BUILD-INFO.json para hashes e estado dos testes de instalacao.\n'
        'Para instalar: instalar-windows.cmd --no-associations\n'
        f'Para teste sem instalar: bin\\assis.exe build exemplos\\{window_example} --safe -o bin\\paineis.exe\n'
        'Depois: bin\\paineis.exe --once (ou sem argumento para interagir).\n'
        'Preserve import "std/..."; -I nao atualiza um compilador antigo.\n',encoding='utf-8')
    if resources:
        launchers=[('Abrir-Leitura.cmd','65_frame_worker_window.assis','leitura.exe',False,True),
            ('Abrir-Paineis.cmd','59_page_motion_window.assis','paineis.exe',False,False),
            ('Abrir-Recursos.cmd','67_resource_frame_window.assis','recursos.exe',True,True)]
        for name,example,output,external,worker_args in launchers:
            command='@echo off\nsetlocal\n"%~dp0bin\\assis.exe" build "%~dp0exemplos\\'+example+'" --safe -o "%~dp0bin\\'+output+'"\nif errorlevel 1 exit /b %errorlevel%\n"%~dp0bin\\'+output+'"'
            if worker_args:command+=' "%~dp0bin\\assis.exe" "%~dp0bin\\page-worker.exe"'
            if external:
                command+=''.join(' "%~dp0exemplos\\resource-demo\\'+asset+'"' for asset in ('index.htdl','main.fxs','main.sscr','main.assis'))
            (stage/name).write_text(command+'\n',encoding='ascii');files.add(name)
    info=dict(schema='assisscript-development-bundle-v1',release=False,base=native['base'],
        compiler_sha256=sha(stage/'bin/assis.exe'),provider_sha256=sha(stage/'bin/assis_platform_v1.dll'),
        setup_sha256=sha(stage/'bin/assis-setup.exe'),native_validation=dict(executed=sum(c['executed'] for c in native['checks']),not_run=sum(c['not_run'] for c in native['checks'])),
        installation_validation='not-run',
        source_sha256={p.relative_to(ROOT).as_posix():sha(p) for folder in ['src','stdlib','providers/platform','providers/worker'] for p in sorted((ROOT/folder).iterdir()) if p.is_file()},
        files_sha256={name:sha(stage/name) for name in sorted(files-{'BUILD-INFO.json'})})
    def write_info():
        (stage/'BUILD-INFO.json').write_text(json.dumps(info,ensure_ascii=False,indent=2)+'\n',encoding='utf-8',newline='\n')
    write_info()
    if not args.prepare_only:
        with tempfile.TemporaryDirectory(prefix='assis-matched-install-') as temp:
            prefix=Path(temp)/'prefix with spaces';installed=prefix/'bin/assis.exe'
            environment['PATH']=str(prefix/'bin')+os.pathsep+environment['PATH']
            def run(command):
                result=subprocess.run(list(map(str,command)),env=environment,cwd=ROOT,capture_output=True,timeout=120)
                if result.returncode:raise RuntimeError(result.stderr.decode(errors='replace'))
                return result
            run([stage/'bin/assis-setup.exe','install','--prefix',prefix,'--no-path','--no-associations','--with','frameworker' if worker_reading else 'framehost' if catalog_reading else 'pagepresent'])
            assert sha(installed)==info['compiler_sha256'] and sha(prefix/'bin/assis_platform_v1.dll')==info['provider_sha256']
            for lib in ['pagepresent','pageframe','flowpage','fluxstyle','htdl','reader','viewer','window','owned']:
                assert sha(prefix/'stdlib'/f'{lib}.assis')==sha(ROOT/'stdlib'/f'{lib}.assis')
            if worker_reading:
                assert sha(prefix/'bin/assis_worker_v1.dll')==sha(stage/'bin/assis_worker_v1.dll') and sha(prefix/'bin/page-worker.exe')==sha(stage/'bin/page-worker.exe')
                run([installed,'build',prefix/'exemplos'/headless_example,'--safe','--debug','-o',prefix/'bin/headless.exe'])
                resource_paths=[prefix/'exemplos/resource-demo'/name for name in ('index.htdl','main.fxs','main.sscr','main.assis')] if resources else []
                headless=run([prefix/'bin/headless.exe',installed,prefix/'bin/page-worker.exe',*resource_paths])
            else:headless=run([installed,'run',prefix/'exemplos'/headless_example,'--safe','--debug'])
            assert headless.stdout==headless_output
            run([installed,'build',prefix/'exemplos'/window_example,'--safe','--debug','-o',prefix/'bin/panels.exe'])
            gui=run([prefix/'bin/panels.exe',installed,prefix/'bin/page-worker.exe',*resource_paths,'--once'] if worker_reading else [prefix/'bin/panels.exe','--once']);assert gui.stdout==window_output
            personal=prefix/'personal.txt';personal.write_text('preserve')
            run([stage/'bin/assis-setup.exe','uninstall','--prefix',prefix,'--no-path','--no-associations'])
            assert personal.read_text()=='preserve' and not installed.exists() and not (prefix/'bin/assis_platform_v1.dll').exists()
        info['installation_validation']='pass';write_info()
    if worker_reading:
        (stage/'LEIA-PRIMEIRO.txt').write_text('AssisScript - desenvolvimento Windows x64. Nao e release.\nCompilador, provider grafico e worker isolado preparados juntos.\nInstalar: instalar-windows.cmd --no-path --no-associations --with frameworker\nTeste sem instalar: bin\\assis.exe build exemplos\\65_frame_worker_window.assis --safe -o bin\\demo.exe\nAbrir: bin\\demo.exe <caminho absoluto bin\\assis.exe> <caminho absoluto bin\\page-worker.exe> --once\nRemova --once para interagir. Leia BUILD-INFO.json e o relatorio.\n',encoding='utf-8')
        info['files_sha256']['LEIA-PRIMEIRO.txt']=sha(stage/'LEIA-PRIMEIRO.txt');write_info()
    if resources:
        (stage/'LEIA-PRIMEIRO.txt').write_text('AssisScript - desenvolvimento Windows x64, 04/11/2026. Nao e release.\nInstalar: instalar-windows.cmd --no-path --no-associations --with frameworker\nCompilar: bin\\assis.exe build exemplos\\67_resource_frame_window.assis --safe -o bin\\recursos.exe\nExecutar: bin\\recursos.exe <compilador absoluto> <worker absoluto> <index.htdl absoluto> <main.fxs absoluto> <main.sscr absoluto> <main.assis absoluto>\nOs quatro arquivos de exemplo estao em exemplos\\resource-demo. Acrescente --once para smoke.\nSem instalar, use Abrir-Leitura.cmd, Abrir-Paineis.cmd ou Abrir-Recursos.cmd na pasta extraida.\n',encoding='utf-8')
        info['files_sha256']['LEIA-PRIMEIRO.txt']=sha(stage/'LEIA-PRIMEIRO.txt');write_info()
    archive=ROOT/(f'build/AssisScript-resources-development-{date}-windows-x64.zip' if resources else f'build/AssisScript-frameworker-development-{date}-windows-x64.zip' if worker_reading else f'build/AssisScript-catalog-development-{date}-windows-x64.zip' if catalog_reading else 'build/AssisScript-development-20261102-windows-x64.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as output:
        for name in sorted(files):output.write(stage/name,'AssisScript-development/'+name)
    print(archive);print('Installation validation:',info['installation_validation'])
    (evidence/'development-bundle.json').write_text(json.dumps(dict(compiler_sha256=info['compiler_sha256'],provider_sha256=info['provider_sha256'],setup_sha256=info['setup_sha256'],zip_sha256=sha(archive),installation_validation=info['installation_validation'],release=False),indent=2)+'\n',encoding='utf-8',newline='\n')

if __name__=='__main__':main()
