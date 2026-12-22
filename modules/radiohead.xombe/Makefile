# SPDX-License-Identifier: AGPL-3.0-or-later
# radiohead.xombe, a codec module of RadioHead: DMR's AMBE+2 and D-STAR's AMBE
# in software, with xombe (MIT). xombe isn't kept here: xombe.mk clones it at a
# pinned commit and applies patches/. Its LICENSE goes beside the program as
# LICENSE.xombe. Needs T48_SDK, git, cmake and python3. The feed is made by
# the top-level Makefile, from every module in modules/.
#   make            build/arm/radiohead.xombe for the phone, build/host/radiohead.xombe for the simulator
#   make test       xcheck and an encode-decode run of each codec, on this PC
#   make package    build/radiohead.xombe-VERSION.t48app
#   make tools      xbench and xcheck, for the phone and this PC
APP = radiohead.xombe
SRC = xombemod.c
EXTRA = $(O)/LICENSE.xombe
include $(T48_SDK)/share/t48/app.mk
include xombe.mk
TOP := ../..

XOMBE_INC = -I$(XOMBE)/include
$(O)/arm/$(APP)/$(APP): $(O)/xombe-arm/libxombe.a
$(O)/arm/$(APP)/$(APP): CFLAGS += $(XOMBE_INC) -I$(O)/xombe-arm/include
$(O)/arm/$(APP)/$(APP): LDLIBS += $(O)/xombe-arm/libxombe.a
$(O)/host/$(APP)/$(APP): $(O)/xombe-host/libxombe.a
$(O)/host/$(APP)/$(APP): CFLAGS += $(XOMBE_INC) -I$(O)/xombe-host/include
$(O)/host/$(APP)/$(APP): LDLIBS += $(O)/xombe-host/libxombe.a

# tools, not in the package: xbench runs the module as RadioHead does and times
# every answer; xcheck checks xombe's frames against RadioHead's
tools: $(O)/arm/tools/xbench $(O)/host/tools/xbench $(O)/arm/tools/xcheck $(O)/host/tools/xcheck
$(O)/arm/tools/xbench: $(TOP)/scripts/tools/xbench.c
	@mkdir -p $(@D)
	$(ARM_CC) -O2 $(T48_FLAGS) -static -s -o $@ $< -lm
$(O)/host/tools/xbench: $(TOP)/scripts/tools/xbench.c
	@mkdir -p $(@D)
	$(HOST_CC) -O2 -g $(T48_FLAGS) -o $@ $< -lm
$(O)/arm/tools/xcheck: tools/xcheck.c $(O)/xombe-arm/libxombe.a
	@mkdir -p $(@D)
	$(ARM_CC) -O2 $(T48_FLAGS) $(XOMBE_INC) -I$(O)/xombe-arm/include -static -s -o $@ $< $(O)/xombe-arm/libxombe.a -lm
$(O)/host/tools/xcheck: tools/xcheck.c $(O)/xombe-host/libxombe.a
	@mkdir -p $(@D)
	$(HOST_CC) -O2 -g $(T48_FLAGS) $(XOMBE_INC) -I$(O)/xombe-host/include -o $@ $< $(O)/xombe-host/libxombe.a -lm

test: $(O)/host/$(APP)/$(APP) $(O)/host/tools/xbench $(O)/host/tools/xcheck
	sh test.sh $(O) $(TOP)

.PHONY: tools test
