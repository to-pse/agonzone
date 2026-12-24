# Copyright (C) 2026 Tobias Erichsen
# SPDX-License-Identifier: GPL-3.0-or-later
NAME=agonzone
LDHAS_ARG_PROCESSING=1
LDHAS_EXIT_HANDLER=1
USE_EZ80MATH ?= 1
USE_EZ80MATH_Q14 ?= 1
USE_EZ80MATH_MUL16 ?= 1
OPT ?= -O2
PROFILE ?= 0
FAST_CLIP ?= 1
FAST_PROJECTION ?= 1
PROJECTION_TEST ?= 0
BUILD ?= release
ifeq ($(BUILD),release)
ifneq ($(PROFILE):$(PROJECTION_TEST),0:0)
$(error PROFILE and PROJECTION_TEST require BUILD=development)
endif
else ifeq ($(BUILD),development)
# Override the SDK defaults before it expands its build and clean rules.
override OBJDIR := obj-development
override BINDIR := bin-development
else
$(error BUILD must be development or release)
endif

AGONRUNTIME_ADDON_DIR ?= ../agonruntime-addon
EZ80MATH_DIR ?= ../ez80math
AGONVEC_DIR ?= ../agonvec
override CONFIG := $(BUILD)
override AGONVEC_MODULES := audio_external cli clock config input mos_env resident_group rng16 scoreedit scorestore text_relative vdp
ifeq ($(BUILD),development)
override AGONVEC_MODULES += audio_diagnostics benchmark benchmark_csv
META := $(OBJDIR)/meta
endif
include $(AGONVEC_DIR)/mk/agonvec.mk
ifeq ($(BUILD),development)
AGONVEC_CPPFLAGS += -I$(META)
endif
AV_HEADERS := $(AGONVEC_ROOT)/include/agonvec
ifneq ($(shell awk '/^#define AGONVEC_VERSION / {print $$3}' $(AV_HEADERS)/version.h),"0.1.10")
$(error AGONVEC 0.1.10 required)
endif

include $(shell agondev-config --makefile)
include $(AGONRUNTIME_ADDON_DIR)/runtime.mk
ifneq ($(AGONRUNTIME_ADDON_VERSION),0.1.5)
$(error AGONRUNTIME-ADDON 0.1.5 required)
endif

# Keep the remaining game objects in 0.1.74 order independently of find(1).
GAME_ORDER := $(addprefix $(OBJDIR)/,wireframe.o projection_test.o \
              main.o impact.o highscore.o gameplay.o)
OBJS := $(filter $(OBJS),$(GAME_ORDER)) $(sort $(filter-out $(GAME_ORDER),$(OBJS)))

# The SDK has no header dependencies. Also invalidate objects when changing
# options within one variant (e.g. returning from a projection test).
.PHONY: check-config
$(OBJDIR)/flags $(OBJDIR)/agonvec/flags: check-config
	@mkdir -p $(dir $@)
	@echo '$(CFLAGS)' | cmp -s - $@ || echo '$(CFLAGS)' > $@
GAME_HEADERS := $(filter-out include/ez80math.h,$(wildcard include/*.h))
GAME_INCLUDES := $(wildcard src/*.inc src/dev/*.inc)
$(OBJS): $(OBJDIR)/flags Makefile $(GAME_HEADERS) $(GAME_INCLUDES)
GAME_SOURCES := $(patsubst $(OBJDIR)/%.o,src/%.c,$(OBJS))
CFLAGS := $(filter-out -O0 -O1 -O2 -O3 -Os -Oz -Og,$(CFLAGS)) $(OPT)
ifeq ($(BUILD),release)
CFLAGS += -DAGONZONE_RELEASE_BUILD
endif
ifeq ($(FAST_CLIP),1)
CFLAGS += -DAGONZONE_FAST_CLIP
endif
ifeq ($(PROFILE),1)
CFLAGS += -DAGONZONE_PROFILE
endif
ifeq ($(USE_EZ80MATH),1)
EZ80MATH_HEADER := $(EZ80MATH_DIR)/public/ez80math.h
EZ80MATH_ARCHIVE := $(EZ80MATH_DIR)/lib/libez80math.a
ifneq ($(shell awk '/^#define EZ80MATH_VERSION / {print $$3}' $(EZ80MATH_HEADER)),"0.1.10")
$(error EZ80MATH 0.1.10 required in $(EZ80MATH_DIR))
endif
# Search the public API before the retained 0.2.0 header.
CFLAGS := -I$(EZ80MATH_DIR)/public $(CFLAGS)
$(OBJDIR)/wireframe.o $(OBJDIR)/gameplay.o: $(EZ80MATH_HEADER)
CFLAGS += -DAGONZONE_USE_EZ80MATH
ifeq ($(USE_EZ80MATH_Q14),1)
CFLAGS += -DAGONZONE_USE_EZ80MATH_Q14
endif
ifeq ($(USE_EZ80MATH_MUL16),1)
CFLAGS += -DAGONZONE_USE_EZ80MATH_MUL16
endif
PROJECTLIBDIR := $(EZ80MATH_DIR)/lib
LIBS += $(EZ80MATH_ARCHIVE)
$(LINKBINARY): $(EZ80MATH_ARCHIVE)

# Let ez80math check its own inputs; only a newer archive requires relinking.
.PHONY: check-ez80math
$(EZ80MATH_ARCHIVE): check-ez80math
	$(MAKE) -C $(EZ80MATH_DIR) lib
endif

ifeq ($(FAST_PROJECTION),1)
CFLAGS += -DAGONZONE_FAST_PROJECTION
endif
ifeq ($(PROJECTION_TEST),1)
CFLAGS += -DAGONZONE_PROJECTION_TEST
endif

# The SDK has already expanded the link prerequisites for the game objects.
AGONVEC_OBJS := $(patsubst $(AGONVEC_ROOT)/src/%,$(OBJDIR)/agonvec/%.o,$(basename $(AGONVEC_SOURCES)))
OBJS += $(AGONVEC_OBJS)
$(LINKBINARY): $(AGONVEC_OBJS)
AV_USERS := $(OBJDIR)/main.o $(OBJDIR)/gameplay.o $(OBJDIR)/highscore.o $(AGONVEC_OBJS)
$(AV_USERS) $(OBJDIR)/agonvec/flags: private CFLAGS += $(AGONVEC_CPPFLAGS)
$(AV_USERS): $(OBJDIR)/agonvec/flags Makefile $(AGONVEC_DIR)/mk/agonvec.mk $(AV_HEADERS)/version.h
$(OBJDIR)/main.o $(OBJDIR)/agonvec/cli.o: $(AV_HEADERS)/cli.h
$(OBJDIR)/gameplay.o $(OBJDIR)/agonvec/clock.o: $(AV_HEADERS)/clock.h
$(OBJDIR)/main.o $(OBJDIR)/gameplay.o $(OBJDIR)/agonvec/rng16_adl.o: $(AV_HEADERS)/rng16.h
$(OBJDIR)/main.o: $(addprefix $(AV_HEADERS)/,input.h mos_input.h)
$(OBJDIR)/main.o $(OBJDIR)/agonvec/audio_external.o: $(addprefix $(AV_HEADERS)/,audio_external.h audio.h vdp.h clock.h)
$(OBJDIR)/agonvec/audio_external.o: $(AGONVEC_ROOT)/src/audio_internal.h
TEXT_OBJS := $(addprefix $(OBJDIR)/agonvec/,text.o text_relative.o)
$(TEXT_OBJS) $(OBJDIR)/main.o $(OBJDIR)/agonvec/font.o $(OBJDIR)/agonvec/display.o: \
  $(addprefix $(AV_HEADERS)/,display.h config.h env.h)
$(TEXT_OBJS) $(OBJDIR)/main.o $(OBJDIR)/agonvec/font.o: $(AV_HEADERS)/font.h
$(TEXT_OBJS) $(OBJDIR)/main.o: $(AV_HEADERS)/text.h $(AV_HEADERS)/plot.h
$(OBJDIR)/main.o $(OBJDIR)/agonvec/text_relative.o: $(AV_HEADERS)/text_relative.h
$(TEXT_OBJS): $(AGONVEC_ROOT)/src/text_internal.h
$(OBJDIR)/agonvec/plot.o: $(AV_HEADERS)/plot.h
$(OBJDIR)/agonvec/plot.o $(OBJDIR)/agonvec/text.o: $(AGONVEC_ROOT)/src/plot_internal.h
GROUP_OBJS := $(addprefix $(OBJDIR)/agonvec/,resident_group.o resident_io.o)
$(GROUP_OBJS) $(OBJDIR)/main.o: $(addprefix $(AV_HEADERS)/,resident.h plot.h vdp.h clock.h)
$(OBJDIR)/main.o $(OBJDIR)/agonvec/resident_group.o: $(AV_HEADERS)/resident_group.h
$(GROUP_OBJS): $(AGONVEC_ROOT)/src/resident_internal.h
$(OBJDIR)/agonvec/resident_io.o $(OBJDIR)/agonvec/vdp.o: $(AGONVEC_ROOT)/src/vdp_internal.h
$(OBJDIR)/agonvec/vdp.o: $(addprefix $(AV_HEADERS)/,vdp.h clock.h mos_clock.h)
$(OBJDIR)/main.o $(OBJDIR)/agonvec/cli.o $(OBJDIR)/agonvec/config.o: $(AV_HEADERS)/config.h $(AV_HEADERS)/env.h
$(OBJDIR)/main.o $(OBJDIR)/agonvec/mos_env.o: $(AV_HEADERS)/mos_env.h $(AV_HEADERS)/env.h
$(OBJDIR)/agonvec/cli.o $(OBJDIR)/agonvec/decimal.o $(OBJDIR)/agonvec/scorecodec.o: $(AV_HEADERS)/decimal.h
SCORE_OBJS := $(addprefix $(OBJDIR)/agonvec/,scorecodec.o scorestore.o)
$(SCORE_OBJS): $(AGONVEC_ROOT)/src/scorecodec_internal.h
$(SCORE_OBJS) $(OBJDIR)/highscore.o: $(AV_HEADERS)/scorecodec.h
$(SCORE_OBJS) $(OBJDIR)/highscore.o $(OBJDIR)/main.o $(OBJDIR)/agonvec/scores.o: $(AV_HEADERS)/scores.h
$(OBJDIR)/main.o $(OBJDIR)/agonvec/scoreedit.o: $(AV_HEADERS)/scoreedit.h
$(OBJDIR)/agonvec/scoreedit.o: $(addprefix $(AV_HEADERS)/,scores.h input.h clock.h)
$(OBJDIR)/highscore.o $(OBJDIR)/agonvec/scorestore.o: $(AV_HEADERS)/scorestore.h
# Observe errors even when a later recovery file loads successfully.
STORE_FLAGS := -include include/score_io.h
$(OBJDIR)/agonvec/scorestore.o: private CFLAGS += $(STORE_FLAGS)
$(OBJDIR)/agonvec/scorestore.o: include/score_io.h
$(OBJDIR)/agonvec/mos_env.o: $(AGONVEC_ROOT)/src/mos_lookup.h
$(OBJDIR)/agonvec/mos_lookup.o: $(INCLUDEDIR)/agon/mos.inc
ifeq ($(BUILD),development)
$(OBJDIR)/main.o $(OBJDIR)/agonvec/benchmark.o: $(AV_HEADERS)/benchmark.h
$(OBJDIR)/main.o: $(AV_HEADERS)/benchmark_run.h
$(OBJDIR)/agonvec/benchmark.o: $(addprefix $(AV_HEADERS)/,cli.h config.h env.h decimal.h)
CSV_USERS := $(OBJDIR)/main.o $(addprefix $(OBJDIR)/agonvec/,benchmark_csv.o report_meta.o report_platform.o)
$(CSV_USERS): $(addprefix $(AV_HEADERS)/,report_platform.h config.h env.h)
$(OBJDIR)/main.o $(OBJDIR)/agonvec/benchmark_csv.o: $(AV_HEADERS)/benchmark_csv.h
$(OBJDIR)/main.o $(OBJDIR)/agonvec/benchmark_csv.o $(OBJDIR)/agonvec/report_meta.o: $(AV_HEADERS)/report_meta.h
WIDE_OBJS := $(OBJDIR)/agonvec/csv_wide.o $(OBJDIR)/agonvec/csv_ratio.o
$(WIDE_OBJS): $(AGONVEC_ROOT)/src/csv_wide.h
$(WIDE_OBJS) $(OBJDIR)/main.o $(OBJDIR)/agonvec/benchmark_csv.o: $(AV_HEADERS)/csv_wide.h
$(CSV_USERS) $(WIDE_OBJS) $(OBJDIR)/agonvec/csv.o: $(AV_HEADERS)/csv.h
$(OBJDIR)/agonvec/csv.o: $(AGONVEC_ROOT)/src/csv_mos.h
endif
$(AGONVEC_OBJS): $(RT_HEADERS)
$(OBJDIR)/agonvec/%.o: $(AGONVEC_ROOT)/src/%.c
	$(V)$(CC) $(CFLAGS) $< -c -o $@
$(OBJDIR)/agonvec/%.o: $(AGONVEC_ROOT)/src/%.asm
	$(V)$(ASM) -march=ez80+full -I $(INCLUDEDIR) $< -o $@

ifeq ($(BUILD),development)
GAME_INPUTS := Makefile tools/benchmark_build.py $(GAME_SOURCES) $(GAME_HEADERS) $(GAME_INCLUDES)
AV_INPUTS := mk/agonvec.mk tools/report_build.py $(patsubst $(AGONVEC_ROOT)/%,%,$(AGONVEC_SOURCES)) \
  src/mos_lookup.h src/csv_mos.h src/csv_wide.h src/scorecodec_internal.h \
  src/resident_internal.h src/vdp_internal.h src/text_internal.h src/plot_internal.h \
  src/audio_internal.h \
  $(addprefix include/agonvec/,$(addsuffix .h,$(filter-out audio_diagnostics,$(AGONVEC_SELECTED)) audio env benchmark_run mos_input mos_clock resident version))
RT_INPUTS := runtime.mk sources.mk linker.conf src/setflag.asm startup/crt0.src \
  startup/arg_processing.c startup/static_exit.c src/textformat.c src/lib/libc/console_input.h \
  $(RT_SOURCES) $(patsubst $(RT_ROOT)%,%,$(RT_HEADERS))
BUILD_SETTINGS := adl=1 profile=$(PROFILE) projection_test=$(PROJECTION_TEST) \
  fast_clip=$(FAST_CLIP) fast_projection=$(FAST_PROJECTION) ez80math=$(USE_EZ80MATH) \
  ram_start=$(RAM_START) ram_size=$(RAM_SIZE) stacktop=$(STACKTOP)

# Recheck commits and input contents on every build. The generator preserves
# the header timestamp when the build identity has not changed.
.PHONY: check-meta benchmark-artifact
$(OBJS): $(META)/report_build.h
$(META)/report_build.h: check-meta $(EZ80MATH_ARCHIVE)
	$(V)python3 -B tools/benchmark_build.py $(META) $(BINDIR) $(AGONVEC_DIR) \
	  $(AGONRUNTIME_ADDON_DIR) '$(EZ80MATH_ARCHIVE)' $(CC) $(TARGET) \
	  '$(AGONVEC_MODULES)' '$(BUILD_SETTINGS)' '$(GAME_INPUTS)' '$(AV_INPUTS)' '$(RT_INPUTS)' \
	  '$(CFLAGS)' '$(AGONVEC_CPPFLAGS)' '$(STORE_FLAGS)' '$(RT_CCFLAGS)' 'rcsD $(RT_ARCHIVE) $(RT_MEMBERS)' \
	  '$(LINKERFLAGS)$(LINKBINARY) $(OBJS) $(LINKERLIBFLAGS)'
all: benchmark-artifact
# The SDK depends on BINDIR, whose mtime advances on first naming the BIN.
# Mark the intermediate as part of that same completed link.
benchmark-artifact: $(BINARY)
	@if test $(BINDIR) -nt $(LINKBINARY); then touch -r $< $(LINKBINARY); fi
	$(V)python3 -B $(AGONVEC_DIR)/tools/report_build.py $(META) --artifact $<
endif
