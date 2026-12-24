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
$(OBJDIR)/flags: check-config
	@mkdir -p $(OBJDIR)
	@echo '$(CFLAGS)' | cmp -s - $@ || echo '$(CFLAGS)' > $@
$(OBJS): $(OBJDIR)/flags Makefile $(wildcard include/*.h src/*.inc src/dev/*.inc)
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
CFLAGS += -DAGONZONE_USE_EZ80MATH
ifeq ($(USE_EZ80MATH_Q14),1)
CFLAGS += -DAGONZONE_USE_EZ80MATH_Q14
endif
ifeq ($(USE_EZ80MATH_MUL16),1)
CFLAGS += -DAGONZONE_USE_EZ80MATH_MUL16
endif
LIBS += -lez80math
$(LINKBINARY): lib/libez80math.a
endif

ifeq ($(FAST_PROJECTION),1)
CFLAGS += -DAGONZONE_FAST_PROJECTION
endif
ifeq ($(PROJECTION_TEST),1)
CFLAGS += -DAGONZONE_PROJECTION_TEST
endif
