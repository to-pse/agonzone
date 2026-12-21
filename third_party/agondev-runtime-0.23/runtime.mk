# Copyright (c) 2026 Tobias Erichsen
# SPDX-License-Identifier: MIT
# Include after agondev v0.23 makefile.inc, before freezing CFLAGS.
RT_ROOT := $(dir $(lastword $(MAKEFILE_LIST)))
include $(RT_ROOT)sources.mk

RT_DIR := $(OBJDIR)/agondev-runtime-0.23
RT_RULES := $(RT_ROOT)runtime.mk $(RT_ROOT)sources.mk
RT_HEADERS := $(wildcard $(RT_ROOT)include/*.* $(RT_ROOT)include/agon/*.*)
RT_START := $(addprefix $(RT_DIR)/,src/setflag.o startup/crt0.o \
            startup/arg_processing.o startup/static_exit.o)
RT_MEMBERS := $(RT_DIR)/src/textformat.o \
              $(addprefix $(RT_DIR)/,$(addsuffix .o,$(basename $(RT_SOURCES))))
RT_ARCHIVE := $(RT_DIR)/libagon.a

# No -l agon or SDK search directory. The four explicit inputs replace
# startup and signed comparisons even when another archive needs them.
INCLUDEDIR := $(RT_ROOT)include
CFLAGS += -fno-builtin-printf -fno-builtin-snprintf
LINKERCONFIG := $(RT_ROOT)linker.conf
LINKERLIBFLAGS = -L$(PROJECTLIBDIR) $(LIBS) $(RT_START) $(RT_ARCHIVE)
$(LINKBINARY): $(RT_START) $(RT_ARCHIVE) $(LINKERCONFIG) $(RT_RULES)
$(OBJS): $(RT_HEADERS)

.PHONY: runtime
runtime: $(RT_START) $(RT_ARCHIVE)

# Recreate the archive in manifest order, including after a source removal.
$(RT_ARCHIVE): $(RT_MEMBERS) $(RT_RULES)
	@$(RM) $@
	$(V)$(AR) rcs $@ $(RT_MEMBERS)

RT_CCFLAGS := -mllvm -z80-gas-style -mllvm -z80-print-zero-offset \
              -target ez80-none-elf -Oz -Wa,-march=ez80+full -nostdinc -I$(INCLUDEDIR)
$(RT_DIR)/src/textformat.o: RT_CCFLAGS := $(filter-out -Oz,$(RT_CCFLAGS)) -DAGONDEV -O2 \
                                        -fno-builtin-printf -fno-builtin-snprintf
$(RT_DIR)/%.o: $(RT_ROOT)%.c $(RT_RULES) $(RT_HEADERS) $(RT_ROOT)src/lib/libc/console_input.h
	@mkdir -p $(dir $@)
	$(V)$(CC) $(RT_CCFLAGS) -c $< -o $@

$(RT_DIR)/%.o: $(RT_ROOT)%.src $(RT_RULES) $(RT_HEADERS)
	@mkdir -p $(dir $@)
	$(V)$(ASM) -march=ez80+full -I $(INCLUDEDIR) $< -o $@

$(RT_DIR)/%.o: $(RT_ROOT)%.asm $(RT_RULES)
	@mkdir -p $(dir $@)
	$(V)$(ASM) -march=ez80+full $< -o $@
