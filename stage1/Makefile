CC = cc
TEST_OPT ?= -O0
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror -Wno-parentheses-equality -Wno-unused-function -pthread -g
TEST_CFLAGS = -std=c11 $(TEST_OPT) -Wall -Wextra -Werror -Wno-parentheses-equality -Wno-unused-function -pthread -g
SAN_CFLAGS = -std=c11 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -Wall -Wextra -Werror -Wno-parentheses-equality -Wno-unused-function -pthread
TSAN_CFLAGS = -std=c11 -O1 -g -fno-omit-frame-pointer -fsanitize=thread -Wall -Wextra -Werror -Wno-parentheses-equality -Wno-unused-function -pthread
STAGE0 = ../stage0/build/mokac
MOKAC_TEST = ./build/mokac $(TEST_OPT)
RUNTIME_DIR = runtime
STD_FILES = std/Comparable.moka std/Comparator.moka std/Exceptions.moka std/String.moka std/StringBuilder.moka std/Console.moka std/ByteBuffer.moka std/Io.moka std/Exception.moka std/Runnable.moka std/Thread.moka std/Mutex.moka
BOOT_STD_FILES = std_boot/String.moka std_boot/Console.moka std_boot/ByteBuffer.moka std_boot/Io.moka std_boot/Exception.moka
SRC_FILES = src/Token.moka src/Lexer.moka src/Ast.moka src/Parser.moka src/Sema.moka src/Codegen.moka src/Main.moka

.PHONY: all test test-opt test-san test-tsan test-all stage0 mokac test-std test-lexer test-e2e test-gc test-features test-inheritance test-interfaces test-console-input test-import test-static-fields test-phase-a test-phase-b test-phase-c test-final test-phase-d test-phase-e test-phase-f test-phase0 test-ds-interfaces test-arraylist test-arraydeque test-hashmap test-priorityqueue test-linkedlist test-treemap test-foreach test-toplevel test-sorting test-json test-socket test-hardening test-bootstrap install uninstall windows release-linux release-macos release-windows release clean

all: mokac test-std test-lexer test-e2e test-gc test-features test-inheritance test-interfaces test-console-input test-import test-static-fields test-phase-a test-phase-b test-phase-c test-final test-phase-d test-phase-e test-phase-f test-phase0 test-ds-interfaces test-arraylist test-arraydeque test-hashmap test-priorityqueue test-linkedlist test-treemap test-foreach test-toplevel test-sorting test-json test-socket test-hardening test-bootstrap

test: all

test-opt:
	$(MAKE) TEST_OPT=-O2 all

test-san: build/mokac $(STD_FILES)
	@for t in test_gc test_phase_c test_phase_e test_hashmap test_treemap test_json test_hardening; do \
		echo "=== [ASan+UBSan] $$t ==="; \
		./build/mokac --emit-c tests/$$t.moka -o build/$${t}_san.c || exit 1; \
		$(CC) $(SAN_CFLAGS) -I$(RUNTIME_DIR) build/$${t}_san.c -o build/$${t}_san -lm || exit 1; \
		./build/$${t}_san || exit 1; \
	done

test-tsan: build/mokac $(STD_FILES)
	@for t in test_phase_e; do \
		echo "=== [TSan] $$t ==="; \
		./build/mokac --emit-c tests/$$t.moka -o build/$${t}_tsan.c || exit 1; \
		$(CC) $(TSAN_CFLAGS) -I$(RUNTIME_DIR) build/$${t}_tsan.c -o build/$${t}_tsan -lm || exit 1; \
		./build/$${t}_tsan || exit 1; \
	done

test-all: all test-opt test-san test-tsan

stage0:
	$(MAKE) -C ../stage0 mokac

mokac: build/mokac

build/mokac: stage0 $(BOOT_STD_FILES) $(SRC_FILES)
	@mkdir -p build
	$(STAGE0) $(BOOT_STD_FILES) $(SRC_FILES) -o build/stage1.c
	$(CC) $(CFLAGS) -I$(RUNTIME_DIR) build/stage1.c -o build/mokac -lm

test-std: stage0 $(BOOT_STD_FILES) tests/test_std.moka
	@mkdir -p build
	$(STAGE0) $(BOOT_STD_FILES) tests/test_std.moka -o build/test_std.c
	$(CC) $(TEST_CFLAGS) -I$(RUNTIME_DIR) build/test_std.c -o build/test_std -lm
	./build/test_std

test-lexer: stage0 $(BOOT_STD_FILES) src/Token.moka src/Lexer.moka tests/test_lexer.moka
	@mkdir -p build
	$(STAGE0) $(BOOT_STD_FILES) src/Token.moka src/Lexer.moka tests/test_lexer.moka -o build/test_lexer.c
	$(CC) $(TEST_CFLAGS) -I$(RUNTIME_DIR) build/test_lexer.c -o build/test_lexer -lm
	./build/test_lexer

test-e2e: build/mokac $(STD_FILES) tests/hello_console.moka
	$(MOKAC_TEST) tests/hello_console.moka -o build/hello_console
	./build/hello_console

test-gc: build/mokac $(STD_FILES) tests/test_gc.moka
	$(MOKAC_TEST) tests/test_gc.moka -o build/test_gc
	./build/test_gc

test-features: build/mokac $(STD_FILES) tests/test_stage1_features.moka
	$(MOKAC_TEST) tests/test_stage1_features.moka -o build/test_stage1_features
	./build/test_stage1_features

test-inheritance: build/mokac $(STD_FILES) tests/test_inheritance.moka
	$(MOKAC_TEST) tests/test_inheritance.moka -o build/test_inheritance
	./build/test_inheritance

test-interfaces: build/mokac $(STD_FILES) tests/test_interfaces.moka
	$(MOKAC_TEST) tests/test_interfaces.moka -o build/test_interfaces
	./build/test_interfaces

test-console-input: build/mokac $(STD_FILES) tests/test_console_input.moka
	$(MOKAC_TEST) tests/test_console_input.moka -o build/test_console_input
	printf "Moka\n -42 \n9223372036854775807\n3.5\n-12.25\nZ\n200\ntrue\nFALSE\nabc\nxyz\nnotfloat\n\n\n300\nmaybe\n" | ./build/test_console_input

test-import: build/mokac $(STD_FILES) tests/test_import.moka tests/import_helper.moka
	$(MOKAC_TEST) tests/test_import.moka -o build/test_import
	./build/test_import

test-static-fields: build/mokac $(STD_FILES) tests/test_static_fields.moka
	$(MOKAC_TEST) tests/test_static_fields.moka -o build/test_static_fields
	./build/test_static_fields

test-phase-a: build/mokac $(STD_FILES) tests/test_phase_a.moka
	$(MOKAC_TEST) tests/test_phase_a.moka -o build/test_phase_a
	./build/test_phase_a

test-phase-b: build/mokac $(STD_FILES) tests/test_phase_b.moka
	$(MOKAC_TEST) tests/test_phase_b.moka -o build/test_phase_b
	./build/test_phase_b

test-phase-c: build/mokac $(STD_FILES) tests/test_phase_c.moka
	$(MOKAC_TEST) tests/test_phase_c.moka -o build/test_phase_c
	./build/test_phase_c

test-final: build/mokac $(STD_FILES) tests/test_final.moka
	$(MOKAC_TEST) tests/test_final.moka -o build/test_final
	./build/test_final

test-phase-d: build/mokac $(STD_FILES) tests/test_phase_d.moka
	$(MOKAC_TEST) tests/test_phase_d.moka -o build/test_phase_d
	./build/test_phase_d

test-phase-e: build/mokac $(STD_FILES) tests/test_phase_e.moka
	$(MOKAC_TEST) tests/test_phase_e.moka -o build/test_phase_e
	./build/test_phase_e

test-phase-f: build/mokac $(STD_FILES) tests/test_phase_f.moka
	$(MOKAC_TEST) tests/test_phase_f.moka -o build/test_phase_f
	./build/test_phase_f

test-phase0: build/mokac $(STD_FILES) tests/test_phase0.moka
	$(MOKAC_TEST) tests/test_phase0.moka -o build/test_phase0
	./build/test_phase0

test-ds-interfaces: build/mokac $(STD_FILES) tests/test_ds_interfaces.moka
	$(MOKAC_TEST) tests/test_ds_interfaces.moka -o build/test_ds_interfaces
	./build/test_ds_interfaces

test-arraylist: build/mokac $(STD_FILES) tests/test_arraylist.moka
	$(MOKAC_TEST) tests/test_arraylist.moka -o build/test_arraylist
	./build/test_arraylist

test-arraydeque: build/mokac $(STD_FILES) tests/test_arraydeque.moka
	$(MOKAC_TEST) tests/test_arraydeque.moka -o build/test_arraydeque
	./build/test_arraydeque

test-hashmap: build/mokac $(STD_FILES) tests/test_hashmap.moka
	$(MOKAC_TEST) tests/test_hashmap.moka -o build/test_hashmap
	./build/test_hashmap

test-priorityqueue: build/mokac $(STD_FILES) tests/test_priorityqueue.moka
	$(MOKAC_TEST) tests/test_priorityqueue.moka -o build/test_priorityqueue
	./build/test_priorityqueue

test-linkedlist: build/mokac $(STD_FILES) tests/test_linkedlist.moka
	$(MOKAC_TEST) tests/test_linkedlist.moka -o build/test_linkedlist
	./build/test_linkedlist

test-treemap: build/mokac $(STD_FILES) tests/test_treemap.moka
	$(MOKAC_TEST) tests/test_treemap.moka -o build/test_treemap
	./build/test_treemap

test-foreach: build/mokac $(STD_FILES) tests/test_foreach.moka
	$(MOKAC_TEST) tests/test_foreach.moka -o build/test_foreach
	./build/test_foreach

test-toplevel: build/mokac $(STD_FILES) tests/test_toplevel.moka
	$(MOKAC_TEST) tests/test_toplevel.moka -o build/test_toplevel
	./build/test_toplevel

test-sorting: build/mokac $(STD_FILES) tests/test_sorting.moka
	$(MOKAC_TEST) tests/test_sorting.moka -o build/test_sorting
	./build/test_sorting

test-json: build/mokac $(STD_FILES) tests/test_json.moka
	$(MOKAC_TEST) tests/test_json.moka -o build/test_json
	./build/test_json

test-socket: build/mokac $(STD_FILES) tests/test_socket.moka
	$(MOKAC_TEST) tests/test_socket.moka -o build/test_socket
	./build/test_socket

test-hardening: build/mokac $(STD_FILES) tests/test_hardening.moka
	$(MOKAC_TEST) tests/test_hardening.moka -o build/test_hardening
	./build/test_hardening

test-bootstrap: build/mokac $(BOOT_STD_FILES) $(SRC_FILES)
	./build/mokac --emit-c $(BOOT_STD_FILES) $(SRC_FILES) -o build/stage1_gen1.c
	$(CC) $(TEST_CFLAGS) -I$(RUNTIME_DIR) build/stage1_gen1.c -o build/mokac_s2 -lm
	./build/mokac_s2 --emit-c $(BOOT_STD_FILES) $(SRC_FILES) -o build/stage1_gen2.c
	diff -u build/stage1_gen1.c build/stage1_gen2.c
	@echo "Bootstrap fixed-point verified: stage1_gen1.c == stage1_gen2.c"

PREFIX ?= $(HOME)/.local
MOKA_SHARE = $(PREFIX)/share/moka

install: build/mokac
	@mkdir -p "$(PREFIX)/bin" "$(MOKA_SHARE)"
	cp build/mokac "$(MOKA_SHARE)/mokac"
	rm -rf "$(MOKA_SHARE)/std" "$(MOKA_SHARE)/runtime"
	cp -r std "$(MOKA_SHARE)/std"
	cp -r runtime "$(MOKA_SHARE)/runtime"
	printf '#!/usr/bin/env sh\nexec "%s/mokac" --std-dir "%s/std" --runtime-dir "%s/runtime" "$$@"\n' "$(MOKA_SHARE)" "$(MOKA_SHARE)" "$(MOKA_SHARE)" > "$(PREFIX)/bin/mokac"
	chmod +x "$(PREFIX)/bin/mokac"
	@echo "Installed mokac globally to $(PREFIX)/bin/mokac"

uninstall:
	rm -rf "$(PREFIX)/bin/mokac" "$(MOKA_SHARE)"
	@echo "Uninstalled mokac from $(PREFIX)/bin/mokac and $(MOKA_SHARE)"

MINGW_CC ?= x86_64-w64-mingw32-gcc
MACOS_ARCH := $(shell uname -m)
UNAME_S := $(shell uname -s)

windows: build/mokac
	@mkdir -p build/windows
	$(MINGW_CC) -std=c11 -O2 -Wall -Wextra -Werror -pthread -I$(RUNTIME_DIR) build/stage1.c -o build/windows/mokac.exe -lm -lws2_32
	rm -rf build/windows/std build/windows/runtime
	cp -r std build/windows/std
	cp -r runtime build/windows/runtime
	cp scripts/install.ps1 build/windows/install.ps1
	@echo "Built Windows distribution in stage1/build/windows/ (mokac.exe + std/ + runtime/)"

release-linux: build/mokac
	@rm -rf build/release/moka-linux-x86_64 build/release/moka-linux-x86_64.tar.gz
	@mkdir -p build/release/moka-linux-x86_64
	cp build/mokac build/release/moka-linux-x86_64/mokac
	chmod +x build/release/moka-linux-x86_64/mokac
	cp -r std build/release/moka-linux-x86_64/std
	cp -r runtime build/release/moka-linux-x86_64/runtime
	cp scripts/install.sh build/release/moka-linux-x86_64/install.sh
	cp scripts/uninstall.sh build/release/moka-linux-x86_64/uninstall.sh
	chmod +x build/release/moka-linux-x86_64/install.sh build/release/moka-linux-x86_64/uninstall.sh
	cp ../LICENSE build/release/moka-linux-x86_64/LICENSE
	cp ../README.md build/release/moka-linux-x86_64/README.md
	tar -C build/release -czf build/release/moka-linux-x86_64.tar.gz moka-linux-x86_64
	@echo "Packaged Linux release: stage1/build/release/moka-linux-x86_64.tar.gz"

release-macos: build/mokac
	@rm -rf "build/release/moka-macos-$(MACOS_ARCH)" "build/release/moka-macos-$(MACOS_ARCH).zip"
	@mkdir -p "build/release/moka-macos-$(MACOS_ARCH)"
	cp build/mokac "build/release/moka-macos-$(MACOS_ARCH)/mokac"
	chmod +x "build/release/moka-macos-$(MACOS_ARCH)/mokac"
	cp -r std "build/release/moka-macos-$(MACOS_ARCH)/std"
	cp -r runtime "build/release/moka-macos-$(MACOS_ARCH)/runtime"
	cp scripts/install.sh "build/release/moka-macos-$(MACOS_ARCH)/install.sh"
	cp scripts/uninstall.sh "build/release/moka-macos-$(MACOS_ARCH)/uninstall.sh"
	chmod +x "build/release/moka-macos-$(MACOS_ARCH)/install.sh" "build/release/moka-macos-$(MACOS_ARCH)/uninstall.sh"
	cp ../LICENSE "build/release/moka-macos-$(MACOS_ARCH)/LICENSE"
	cp ../README.md "build/release/moka-macos-$(MACOS_ARCH)/README.md"
	cd build/release && zip -rq "moka-macos-$(MACOS_ARCH).zip" "moka-macos-$(MACOS_ARCH)"
	@echo "Packaged macOS release: stage1/build/release/moka-macos-$(MACOS_ARCH).zip"

release-windows: windows
	@rm -rf build/release/moka-windows-x86_64 build/release/moka-windows-x86_64.zip
	@mkdir -p build/release/moka-windows-x86_64
	cp -r build/windows/. build/release/moka-windows-x86_64/
	cp ../LICENSE build/release/moka-windows-x86_64/LICENSE
	cp ../README.md build/release/moka-windows-x86_64/README.md
	cd build/release && zip -rq moka-windows-x86_64.zip moka-windows-x86_64
	@echo "Packaged Windows release: stage1/build/release/moka-windows-x86_64.zip"

release:
ifeq ($(UNAME_S),Darwin)
	@$(MAKE) release-macos
else
	@$(MAKE) release-linux
	@if command -v $(MINGW_CC) >/dev/null 2>&1 && command -v zip >/dev/null 2>&1; then \
		$(MAKE) release-windows; \
	else \
		echo "Note: skipping Windows release ($(MINGW_CC) or zip not found)"; \
	fi
endif

clean:
	rm -rf build
