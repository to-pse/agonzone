# Copyright (c) 2026 Tobias Erichsen
# SPDX-License-Identifier: MIT
NAME=fixture
LDHAS_ARG_PROCESSING=1
LDHAS_EXIT_HANDLER=1
AGONRUNTIME_ADDON_DIR ?= ../../../../agonruntime-addon
include $(shell agondev-config --makefile)
include $(AGONRUNTIME_ADDON_DIR)/runtime.mk
ifneq ($(AGONRUNTIME_ADDON_VERSION),0.1.5)
$(error AGONRUNTIME-ADDON 0.1.5 required)
endif
