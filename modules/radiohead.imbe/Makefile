# SPDX-License-Identifier: AGPL-3.0-or-later
# radiohead.imbe, a codec module of RadioHead: P25 Phase 1's IMBE in software, with
# mbelib-neo (GPL-2.0-or-later). mbelib-neo isn't kept here: mbelib.mk clones
# it at a pinned commit and applies patches/. Its licence and notices go beside
# the program. Needs T48_SDK, git, cmake and python3. The feed is made by the
# top-level Makefile, from every module in modules/.
#   make            build/arm/radiohead.imbe for the phone, build/host/radiohead.imbe for the simulator
#   make test       an encode-decode run on this PC
#   make package    build/radiohead.imbe-VERSION.t48app
#   make source     build/radiohead.imbe-VERSION-source.tar.gz, the source of this build
#   make tools      xbench, for the phone and this PC
APP = radiohead.imbe
SRC = imbemod.c
EXTRA = $(O)/LICENSE.mbelib-neo $(O)/NOTICE.mbelib-neo
VERSION := $(shell python3 -c 'import json; print(json.load(open("manifest.json"))["version"])')
include $(T48_SDK)/share/t48/app.mk
include mbelib.mk
TOP := ../..

MBELIB_INC = -I$(MBELIB)/include
$(O)/arm/$(APP)/$(APP): $(O)/mbelib-arm/libmbe.a
$(O)/arm/$(APP)/$(APP): CFLAGS += $(MBELIB_INC) -I$(O)/mbelib-arm/include
$(O)/arm/$(APP)/$(APP): LDLIBS += $(O)/mbelib-arm/libmbe.a
$(O)/host/$(APP)/$(APP): $(O)/mbelib-host/libmbe.a
$(O)/host/$(APP)/$(APP): CFLAGS += $(MBELIB_INC) -I$(O)/mbelib-host/include
$(O)/host/$(APP)/$(APP): LDLIBS += $(O)/mbelib-host/libmbe.a

# xbench (shared, ../../scripts/tools) runs the module as RadioHead does and times every answer
tools: $(O)/arm/tools/xbench $(O)/host/tools/xbench
$(O)/arm/tools/xbench: $(TOP)/scripts/tools/xbench.c
	@mkdir -p $(@D)
	$(ARM_CC) -O2 $(T48_FLAGS) -static -s -o $@ $< -lm
$(O)/host/tools/xbench: $(TOP)/scripts/tools/xbench.c
	@mkdir -p $(@D)
	$(HOST_CC) -O2 -g $(T48_FLAGS) -o $@ $< -lm

test: $(O)/host/$(APP)/$(APP) $(O)/host/tools/xbench
	sh test.sh $(O) $(TOP)

.PHONY: tools test
