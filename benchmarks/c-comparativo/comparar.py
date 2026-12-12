"""Compara executáveis AssisScript com programas C equivalentes.

Uso: python3 benchmarks/c-comparativo/comparar.py [--amostras 5] [--cc cc] [nomes...]
Cada carga tem NOME.assis e NOME.c com a mesma saída. O tempo é o melhor de N
execuções (inclui início do processo). A razão é AssisScript / C -O2.
"""
import argparse, os, shutil, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
ASSIS = Path(os.environ.get('ASSIS_BIN', ROOT / 'bin' / ('assis.exe' if os.name == 'nt' else 'assis')))

def best(cmd, samples):
    times = []
    for _ in range(samples):
        start = time.perf_counter(); out = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout
        times.append(time.perf_counter() - start)
    return min(times), out

def main():
    p = argparse.ArgumentParser(); p.add_argument('--amostras', type=int, default=5); p.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    p.add_argument('nomes', nargs='*'); a = p.parse_args()
    names = a.nomes or sorted(f.stem for f in HERE.glob('*.assis'))
    work = Path(tempfile.mkdtemp(prefix='assis-cmp-')); failed = False
    print(f"{'carga':<9}{'assis s':>9}{'C -O2 s':>9}{'C -O0 s':>9}{'razão':>8}  saída")
    try:
        for name in names:
            exe = work / f'{name}-assis'; c2 = work / f'{name}-o2'; c0 = work / f'{name}-o0'
            subprocess.run([str(ASSIS), 'build', str(HERE / f'{name}.assis'), '-o', str(exe)], check=True, capture_output=True)
            subprocess.run([a.cc, '-O2', str(HERE / f'{name}.c'), '-o', str(c2)], check=True)
            subprocess.run([a.cc, '-O0', str(HERE / f'{name}.c'), '-o', str(c0)], check=True)
            ta, oa = best([str(exe)], a.amostras); t2, o2 = best([str(c2)], a.amostras); t0, _ = best([str(c0)], a.amostras)
            same = oa == o2; failed |= not same
            print(f"{name:<9}{ta:9.3f}{t2:9.3f}{t0:9.3f}{ta / t2:7.1f}x  {'igual' if same else 'DIFERENTE'}")
    finally:
        shutil.rmtree(work, ignore_errors=True)
    sys.exit(1 if failed else 0)

if __name__ == '__main__':
    main()
