CC ?= cc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic -Wno-misleading-indentation
ifeq ($(shell uname -s),Darwin)
LDFLAGS ?=
else
LDFLAGS ?= -s
endif

.PHONY: all windows test test-control-flow test-language-gaps test-pe test-dev test-evolution test-generics test-functions test-generic-classes test-collections-ast test-ownership-functions test-values test-files test-text-bytes test-cli test-alpha8 bench clean runtime
all: bin/assis

bin/assis: src/assisc.c $(wildcard src/*.h src/*.inc)
	mkdir -p bin
	$(CC) $(CFLAGS) src/assisc.c $(LDFLAGS) -o bin/assis

MINGW_CC ?= x86_64-w64-mingw32-gcc
windows: bin/assis.exe bin/assis-setup.exe

MINGW_WINDRES ?= x86_64-w64-mingw32-windres
build/compiler-icon.o: assets/compiler.rc assets/source.ico
	mkdir -p build
	$(MINGW_WINDRES) $< -O coff -o $@
build/installer-icon.o: assets/installer.rc assets/compiled.ico
	mkdir -p build
	$(MINGW_WINDRES) $< -O coff -o $@

bin/assis.exe: build/compiler-icon.o src/assisc.c $(wildcard src/*.h src/*.inc)
	mkdir -p bin
	$(MINGW_CC) $(CFLAGS) -municode -static -static-libgcc -s -Wl,--no-insert-timestamp src/assisc.c build/compiler-icon.o -o bin/assis.exe

bin/assis-setup.exe: build/installer-icon.o src/windows_setup.c src/version.h src/install_files.inc src/install_optional.inc
	mkdir -p bin
	$(MINGW_CC) $(CFLAGS) -municode -static -static-libgcc -s -Wl,--no-insert-timestamp src/windows_setup.c build/installer-icon.o -lshell32 -ladvapi32 -luser32 -o bin/assis-setup.exe

runtime:
	sh tools/embed-runtime.sh

test: bin/assis
	sh tests/test.sh
	sh tests/test-modules.sh

# Compiles every example of docs/guia, the editor hover help and the snippets.
test-guide: bin/assis
	python3 tools/check-guide-examples.py --compiler bin/assis
	node --test vscode-assisscript/test/help.test.js

build/pe_probe: tests/pe_probe.c
	mkdir -p build
	$(CC) -O2 -std=c11 -Wall -Wextra -Wno-misleading-indentation tests/pe_probe.c -o build/pe_probe

test-pe: bin/assis build/pe_probe
	sh tests/test-pe.sh

test-dev:
	node --test --test-isolation=none tests/test-development.js tests/test-v3.js tests/test-v31.js tests/test-v32.js tests/test-lsp.js tests/test-htdl-editor.js vscode-assisscript/test/language.test.js vscode-assisscript/test/extension.test.js

.PHONY: test-portable
test-portable: bin/assis
	ASSIS_FIXTURE_DIR=build/v31-fixtures ASSIS_V32_FIXTURE_DIR=build/v32-fixtures node --test --test-isolation=none tests/test-v31.js tests/test-v32.js
	ASSIS_FIXTURE_DIR=build/v31-fixtures python3 tests/test-v31-portable.py
	ASSIS_V32_FIXTURE_DIR=build/v32-fixtures python3 tests/test-v32-portable.py

.PHONY: test-htdl-recovery
test-htdl-recovery:
	python3 tests/test-htdl-recovery.py

.PHONY: test-presentation-core
test-presentation-core:
	python3 tests/test-fluxstyle.py
	python3 tests/test-sanscript.py
	python3 tests/test-install-mask.py

.PHONY: test-flowpage
test-flowpage:
	python3 tests/test-flowpage.py

.PHONY: test-pageframe
test-pageframe:
	python3 tests/test-motionpage.py
	python3 tests/test-pageframe.py
	python3 tests/test-pagepresent.py
	python3 tests/test-framereader.py
	python3 tests/test-framehost.py
	python3 tests/test-frame-worker.py
	python3 tests/test-catalog-frame.py

.PHONY: test-installer-retry
test-installer-retry:
	python3 tests/test-installer-retry.py

test-evolution: bin/assis
	python3 tests/test-evolution.py

test-generics: bin/assis
	python3 tests/test-generics.py

test-readability: bin/assis
	python3 tests/test-readability.py

.PHONY: test-stdlib-core
test-stdlib-core: bin/assis
	python3 tests/test-stdlib-core.py

.PHONY: test-strings-traits
test-strings-traits: bin/assis
	python3 tests/test-strings-traits.py

.PHONY: test-stdlib-data
test-stdlib-data: bin/assis
	python3 tests/test-stdlib-data.py

test-casing: bin/assis
	python3 tests/test-casing.py

test-control-flow: bin/assis
	python3 tests/test-control-flow.py

test-language-gaps: bin/assis
	python3 tests/test-language-gaps.py

.PHONY: test-stdlib-extra
test-stdlib-extra: bin/assis
	python3 tests/test-stdlib-extra.py

test-functions: bin/assis
	python3 tests/test-functions.py

test-generic-classes: bin/assis
	python3 tests/test-generic-classes.py

test-collections-ast: bin/assis
	python3 tests/test-collections-ast.py

test-ownership-functions: bin/assis
	python3 tests/test-ownership-functions.py

test-values: bin/assis
	python3 tests/test-values.py

test-files: bin/assis
	python3 tests/test-files.py

test-text-bytes: bin/assis
	python3 tests/test-text-bytes.py

test-cli: bin/assis
	python3 tests/test-cli.py

test-alpha8: bin/assis
	python3 tests/test-numbers.py
	python3 tests/test-packages.py
	python3 tests/test-json.py
	python3 tests/test-system.py
	python3 tests/test-tooling.py

.PHONY: test-alpha9
test-alpha9: bin/assis
	python3 tests/test-slices.py
	python3 tests/test-managed-classes.py
	python3 tests/test-backend-alpha9.py

.PHONY: test-alpha10
test-alpha10: bin/assis
	python3 tests/test-optimization.py
	python3 tests/test-english-api.py
	python3 tests/test-release-policy.py

.PHONY: test-alpha11
test-alpha11: bin/assis
	python3 tests/test-ffi.py
	python3 tests/test-http.py
	python3 tests/test-process.py
	python3 tests/test-applications-bc.py

bench:
	node tools/benchmark.js

clean:
	rm -f bin/assis bin/assis.exe bin/assis-setup.exe
	rm -rf build

.PHONY: test-alpha12
test-alpha12: bin/assis
	python3 tests/test-safe-default.py
	python3 tests/test-net.py

.PHONY: test-alpha13
test-alpha13: bin/assis
	python3 tests/test-move-enums.py
	python3 tests/test-closures.py

.PHONY: test-usability
test-usability: bin/assis
	python3 tests/test-usability.py

.PHONY: test-alpha15 test-increment test-owned-mutation test-htdl-readiness test-arena
test-arena: bin/assis
	python3 tests/test-arena.py

.PHONY: test-platform-window
test-platform-window:
	python3 tools/validate-platform.py --output build/platform-validation/host.json

.PHONY: test-htdl-viewer
test-htdl-viewer: bin/assis
	python3 tests/test-htdl-viewer.py

test-htdl-readiness: bin/assis
	python3 tests/test-htdl-readiness.py

test-owned-mutation: bin/assis
	python3 tests/test-owned-mutation.py

test-increment: bin/assis
	python3 tests/test-increment.py

test-alpha15: bin/assis
	python3 tests/test-backend-evolution.py
	python3 tests/test-complete-ir.py
	python3 tests/test-debug-large-free.py
	python3 tests/test-increment.py
	python3 tests/test-owned-mutation.py
	python3 tests/test-htdl-readiness.py
	python3 tests/test-arena.py

.PHONY: test-fallible-allocation
test-fallible-allocation: bin/assis
	python3 tests/test-fallible-allocation.py

test-alpha15: test-fallible-allocation

.PHONY: test-fallible-slots
test-fallible-slots: bin/assis
	python3 tests/test-fallible-slots.py

test-alpha15: test-fallible-slots

.PHONY: test-arena-removal
test-arena-removal: bin/assis
	python3 tests/test-arena-removal.py

test-alpha15: test-arena-removal

.PHONY: test-shared-buffer-budget
test-shared-buffer-budget: bin/assis
	python3 tests/test-shared-buffer-budget.py

test-alpha15: test-shared-buffer-budget

.PHONY: test-buffer-preallocation
test-buffer-preallocation: bin/assis
	python3 tests/test-buffer-preallocation.py

test-alpha15: test-buffer-preallocation

.PHONY: test-document-tree
test-document-tree: bin/assis
	python3 tests/test-document-tree.py

test-alpha15: test-document-tree

.PHONY: test-document-memory
test-document-memory: bin/assis
	python3 tests/test-document-memory.py

test-alpha15: test-document-memory

.PHONY: test-htdl-parser
test-htdl-parser: bin/assis
	python3 tests/test-htdl-parser.py

test-alpha15: test-htdl-parser

.PHONY: test-htdl-catalog
test-htdl-catalog: bin/assis
	python3 tests/test-htdl-catalog.py

test-alpha15: test-htdl-catalog

.PHONY: test-htdl-reader
test-htdl-reader: bin/assis
	python3 tests/test-htdl-reader.py

.PHONY: test-reader-transactions
test-reader-transactions: bin/assis
	python3 tests/test-reader-transactions.py

.PHONY: test-graphemes test-pagevm test-wasm-spike
test-graphemes: bin/assis
	python3 tests/test-graphemes.py
test-pagevm: bin/assis
	python3 tests/test-pagevm.py

.PHONY: test-page-runtime
test-page-runtime: bin/assis
	python3 tests/test-page-backend.py
	python3 tests/test-page-host.py
	python3 tests/test-assisweb.py
test-wasm-spike:
	python3 tests/test-wasm-spike.py

.PHONY: page-worker test-page-worker
page-worker: bin/assis
	python3 tools/build-page-worker.py
test-page-worker: bin/assis
	python3 tests/test-page-worker.py

.PHONY: test-page-reader test-wasm-candidate
test-page-reader: bin/assis
	python3 tests/test-page-reader.py
test-wasm-candidate: bin/assis
	python3 tests/test-wasm-candidate.py

.PHONY: test-page-compiler
test-page-compiler: bin/assis
	python3 tests/test-page-compiler.py

.PHONY: test-windows-isolation
test-windows-isolation: bin/assis
	python3 tests/test-windows-isolation.py

.PHONY: test-page-resources test-localresources test-frame-responsiveness
test-page-resources: bin/assis
	python3 tests/test-page-resources.py
test-localresources: bin/assis
	python3 tests/test-localresources.py
test-frame-responsiveness: bin/assis
	python3 tests/test-frame-responsiveness.py
test-alpha15: test-page-resources test-localresources test-frame-responsiveness
