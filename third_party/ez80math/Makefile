# Copyright (C) 2026 Tobias Erichsen
# SPDX-License-Identifier: MIT
NAME=ez80math
LDHAS_ARG_PROCESSING=1
LDHAS_EXIT_HANDLER=1
ifeq ($(filter-out host-test lib lib-clean,$(MAKECMDGOALS)),)
ifneq ($(MAKECMDGOALS),)
SKIP_AGONDEV := 1
endif
endif
ifneq ($(SKIP_AGONDEV),1)
include $(shell agondev-config --makefile)
OPT ?= -O2
CFLAGS := $(filter-out -Oz,$(CFLAGS)) $(OPT)
endif
.PHONY: host-test
host-test:
	cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -Iinclude src/main.c src/math.c src/baseline.c src/ref.c src/fused.c src/fused_test.c src/signed12_test.c -o /tmp/ez80math-host-test
	/tmp/ez80math-host-test

# Standalone archive: no application startup, MOS, or test objects.
LIB_AS ?= ez80-none-elf-as
LIB_AR ?= ez80-none-elf-ar
.PHONY: lib lib-clean
lib: lib/libez80math.a
lib/libez80math.a: tools/gen-lib.py src/project_d.s src/q14.s src/mul16_c.s src/fused_asm.s src/project_signed12.s
	python3 tools/gen-lib.py build-lib
	mkdir -p lib
	$(LIB_AS) -march=ez80+full -o build-lib/project_d.o build-lib/project_d.s
	$(LIB_AS) -march=ez80+full -o build-lib/q14.o build-lib/q14.s
	$(LIB_AS) -march=ez80+full -o build-lib/mul16_c.o build-lib/mul16_c.s
	$(LIB_AS) -march=ez80+full -o build-lib/fused_asm.o build-lib/fused_asm.s
	$(LIB_AS) -march=ez80+full -o build-lib/project_signed12.o src/project_signed12.s
	rm -f $@.tmp
	$(LIB_AR) rcs $@.tmp build-lib/project_d.o build-lib/q14.o build-lib/mul16_c.o build-lib/fused_asm.o build-lib/project_signed12.o
	mv $@.tmp $@
lib-clean:
	rm -rf build-lib lib/libez80math.a lib/libez80math.a.tmp
