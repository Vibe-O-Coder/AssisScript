"""Run all semantic/native Python suites and preserve exact results."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
suites=['evolution','generics','functions','generic-classes','collections-ast','ownership-functions','values','files','text-bytes','cli','typed-input','numbers','packages','json','system','tooling','slices','managed-classes','backend-alpha9','optimization','english-api','release-policy','ffi','http','process','applications-bc','safe-default','net','move-enums','closures','usability','backend-evolution','complete-ir','increment','owned-mutation','htdl-readiness','arena','fallible-allocation','fallible-slots','arena-removal','shared-buffer-budget','buffer-preallocation','document-tree','document-memory','htdl-parser','htdl-viewer','htdl-reader','reader-transactions','graphemes','pagevm','page-backend','page-host','page-worker','wasm-spike','wasm-candidate','page-reader','page-compiler','windows-isolation','frame-worker','page-resources','frame-responsiveness']
suites += ['frame-editing', 'searchsegments', 'control-flow', 'language-gaps']
records=[];args.output.parent.mkdir(parents=True,exist_ok=True)
environment=os.environ.copy();environment['PYTHONIOENCODING']='utf-8'
for suite in suites:
    started=time.monotonic();result=subprocess.run([sys.executable,ROOT/f'tests/test-{suite}.py'],env=environment,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=240)
    log=args.output.parent/(args.output.stem+'-'+suite+'.log');log.write_text(result.stdout+result.stderr,encoding='utf-8')
    match=re.search(r'Ran (\d+) tests?',result.stderr)
    skipped_match=re.search(r'^\s*(?:OK|FAILED) \((?:[^\r\n]*, )?skipped=(\d+)',result.stderr,re.MULTILINE)
    tests=int(match[1]) if match else None
    skipped=int(skipped_match[1]) if skipped_match else 0
    records.append(dict(suite=suite,returnCode=result.returncode,tests=tests,skipped=skipped,seconds=time.monotonic()-started,log=log.name))
    status='FAIL' if result.returncode else 'PASS'
    if status=='PASS' and tests==skipped:
        status='SKIP'
    skip_note=f' ({skipped} skipped)' if skipped else ''
    print(f'{suite} {status}{skip_note}',flush=True)
    if result.returncode:
        print('\n'.join(result.stderr.splitlines()[-32:]), flush=True)
compiler=Path(os.environ.get('ASSIS_BIN',ROOT/'bin'/('assis.exe' if os.name=='nt' else 'assis')))
report=dict(platform=sys.platform,compilerSha256=hashlib.sha256(compiler.read_bytes()).hexdigest(),testEnvironment=dict(tlsTimeoutMilliseconds=os.environ.get('ASSIS_TLS_TEST_TIMEOUT_MS','native defaults')),passed=all(r['returnCode']==0 for r in records),suites=records)
args.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
raise SystemExit(0 if report['passed'] else 1)
