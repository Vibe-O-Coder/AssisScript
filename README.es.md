# AssisScript

Perfil experimental de desarrollo: `--target page-asv2` compila páginas escalares int/bool para el [SDK/host HTDL local](docs/BIBLIOTECA-page.md). Consulte el [progreso del ecosistema](docs/ecossistema/PROGRESSO.md); esta continuación no es una release ni sandbox del OS.

[English](README.md) · [Português (Brasil)](README.pt-BR.md)

**Aprende el lenguaje:** empieza por la [guía de AssisScript](docs/guia/README.md) (en portugués), con capítulos cortos y ejemplos verificados por el compilador, la [referencia rápida](docs/guia/REFERENCIA-RAPIDA.md) y los [errores comunes](docs/guia/ERROS-COMUNS.md).

AssisScript es un lenguaje nativo experimental y la base de un proyecto de **nuevo ecosistema Web**. Genera ejecutables para Linux x86_64, Windows x64 y macOS x86_64 experimental. El navegador, HTDL, los estilos y el motor de búsqueda son proyectos futuros.

La implementación usa asistencia de IA (**GPT-6.1 Sol, razonamiento Extra Alto**). La idea, dirección y estructura fueron concebidas por humanos, con ayuda de IA para sugerencias. La revisión y las decisiones permanecen bajo dirección humana.

Versión de desarrollo **3.3.0-alpha.17**. Consulte el [informe de validación](docs/relatorios/2026-11-28-ime-migracao-alpha17.md) y el [progreso del ecosistema](docs/ecossistema/PROGRESSO.md).

Versión para pruebas: consulte la [guía Windows/Linux](docs/TESTES-GITHUB.md) para descargar la rama `testing/alpha15` y registrar resultados. La publicación conserva el estado experimental y las limitaciones documentadas.

[Closures, variantes Move y resultados propios](docs/CAPTURAS-E-VARIANTES-MOVE.md).

## Lenguaje y biblioteca estándar en inglés

Las palabras canónicas y los nombres públicos de módulos, tipos, funciones y miembros de la stdlib deben estar **en inglés**. La documentación puede traducirse; las APIs conservan sus nombres ingleses. Use `fn`, `class`, `main`, `init`, `import`, `File`, `file_open`, `slice_of` y `monotonic_ms`.

Historical spellings and word comments were removed in alpha.14. The joke edition is isolated in [historical](docs/HISTORICAL.md). Use [the current language guide](docs/LINGUAGEM.md) and regenerate package lockfiles with `assis lock`.

```assis
pure fn double(value: int): int { return value * 2; }
safe fn main(): int {
    own values: Array<int> = [1, 2, 3];
    for (let i: int = 0; i < len(values); i += 1) {
        print(double(values[i]));
    }
    return 0;
}
```

En Windows ejecute `instalar-windows.cmd`; en Linux, `sh instalar.sh`. Abra una terminal nueva. Véase la [instalación](docs/INSTALACAO.md).

```sh
assis check hello.assis --safe
assis run hello.assis --safe --debug
assis build hello.assis --safe -o hello
```

Los ejecutables no necesitan Python, Node, GCC ni un ensamblador externo. Reconstruir el compilador requiere C11 y GNU binutils; las pruebas y los paquetes usan Python y Node.

Incluye funciones puras, genéricos, valores de función, registros Copy, enums/matching, Option/Result, ownership, préstamos y vidas explícitas, clases administradas, slices, UTF-8, números nativos, colecciones, archivos, argumentos, JSON limitado, eventos cooperativos, paquetes offline, editor/LSP y depuración Linux.

Módulos: `math`, `strings`, `memory`, `errors`, `convert`, `algorithms`, `csv`, `encoding`, `cli`, `json`, `time`, `log`, `iterators`, `events`, `unicode`, `owned`, `http`, `process`, `net`, `random`. Véase el [catálogo](stdlib/catalogo.json).

Alpha.14 focuses on language usability: text output/building, global constants, byte characters, constructor chaining, two-phase receiver borrows, checked downcasts, indexed owned collections and random numbers. Closures already existed in alpha.13. Linux and Windows are tested natively; [macOS x86_64 is experimental](docs/MACOS.md). This review does not advance the internal roadmap percentage or claim browser readiness.

Alpha.11: ABI C escalar, callbacks, HTTP(S), procesos/pipes y servicio persistente B/C delimitados. [Contratos y límites](docs/HANDOFF-3.3-ALPHA.11.md). Progreso estimado: 85%; 24 horas reales, capturas/variantes Move y cancelación asíncrona siguen pendientes.

La continuación de desarrollo de alpha.15 completa la emisión mediante IR tipada, incluyendo memoria, recursos, control y ámbitos de depuración. El responsable confirmó la aceptación independiente. Progreso: **97% estimado (97/100)**; consulte la [implementación y validación](docs/BACKEND-IR-COMPLETA.md) y el [trabajo restante](docs/RESTANTE-PARA-100.md). La generación nativa ARM64 y la política de distribución siguen abiertas.

## Uso, bibliotecas y forks

El responsable eligió **CC BY-NC-SA 4.0** para los materiales originales. Consulte [LICENSE](LICENSE), la [licencia oficial](https://creativecommons.org/licenses/by-nc-sa/4.0/), [procedencia](docs/PROCEDENCIA.md) y [avisos de terceros](THIRD_PARTY_NOTICES.md).

1. No se concede uso comercial de los materiales licenciados. Solicite permiso separado cuando la licencia o la ley no permitan el uso previsto.
2. Se permite crear bibliotecas. Las independientes pueden declarar su licencia; las que incorporan material del proyecto deben respetar los términos aplicables de atribución, uso no comercial y ShareAlike. Las contribuciones usan APIs en inglés.
3. Los forks/adaptaciones redistribuidos deben acreditar a **Vibe-O-Coder / AssisScript**, enlazar al [original](https://github.com/Vibe-O-Coder/AssisScript), conservar avisos, identificar cambios y cumplir ShareAlike. Distinga versiones no oficiales y no sugiera aprobación.
4. Estas notas no añaden restricciones ni cambian licencias de terceros. Compilar código independiente no lo relicencia automáticamente; el material copiado o incorporado, incluido el runtime, conserva sus términos.
5. No hay garantía. Informe defectos en [issues](https://github.com/Vibe-O-Coder/AssisScript/issues). Consulte la [política de soporte](docs/SUPPORT.md).


## Native ARM64 / v1

This revision adds `linux-arm64` and `macos-arm64`, a native ARM64 runtime,
Mach-O DWARF symbols, ad hoc ARM64 signatures and `--app` macOS bundles with
the selected v1 icons. See [the target contract](docs/ARM64-NATIVO.md) and
[the applied identity/provenance review](docs/PROCEDENCIA-V1.md).
Native Linux ARM64, macOS Intel and Apple Silicon execution, debugging, installers and packages passed [Actions 40847421481](https://github.com/Vibe-O-Coder/AssisScript/actions/runs/40847421481) at revision `bb1605d`. The 35-criterion roadmap is complete at 100/100; this remains an experimental alpha.
The Linux compiler now uses compatible system glibc; generated programs
without extern dependencies retain the freestanding project runtime.
