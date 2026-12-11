CFLAGS ?= -O2 -std=c17 -Wall -Wextra -Wpedantic
LDLIBS += -lm

.PHONY: all test web serve bench-browser smoke-browser
all: glyphscape

glyphscape: glyphscape.o demo.o bench.o mesh.o
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

glyphscape.o demo.o bench.o test_renderer.o: glyphscape.h

test_renderer: glyphscape.o test_renderer.o
	$(CC) $(LDFLAGS) $^ -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc $(LDLIBS) -o $@

mesh.o demo.o test_mesh.o: mesh.h

test_mesh: mesh.o test_mesh.o
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: test_renderer test_mesh
	./test_renderer
	./test_mesh

WASM_CC ?= clang
web: web/glyphscape.wasm

PORT ?= 8046
serve: web
	python -m http.server $(PORT) --bind 127.0.0.1 --directory web

bench-browser smoke-browser: web
	@python -m http.server 8052 --bind 127.0.0.1 --directory web >/dev/null 2>&1 & \
	pid=$$!; trap 'kill $$pid 2>/dev/null || :' EXIT; \
	BENCH_URL=http://127.0.0.1:8052/ node tools/bench/browser.mjs $(if $(filter smoke-browser,$@),--smoke)

web/glyphscape.wasm: web/viewer.c glyphscape.c glyphscape.h mesh.c mesh.h web/freestanding/math.h web/freestanding/string.h
	$(WASM_CC) --target=wasm32 -O2 -std=c17 -ffreestanding -fno-math-errno -ffp-contract=off \
		-Iweb/freestanding -nostdlib -Wl,--no-entry,--allow-undefined,--strip-all \
		web/viewer.c glyphscape.c mesh.c -o $@
