# SPDX-License-Identifier: AGPL-3.0-or-later
# xombe, fetched and built here, never kept in this repository. Include after
# app.mk: it uses O, ARM_CC and HOST_CC.
#
# The source is cloned from XOMBE_URL at XOMBE_COMMIT into $(O)/xombe, the
# commit is checked, then patches/*.patch are applied in order with git apply.
# CMake then builds it twice as a static library: once for the phone and once
# for this PC (the simulator). Both use the fixed-point (q15) kernels, so the
# simulator runs what the phone runs. The phone has no FPU, and xombe's float
# build is far too slow there. Release: -O3.
#
# To build from another xombe, for example a local checkout:
#   make XOMBE_URL=$HOME/devel/xombe XOMBE_COMMIT=<full sha>
# A different XOMBE_URL or XOMBE_COMMIT, or a changed patch, fetches it again.
XOMBE_URL ?= https://github.com/x0rro/xombe.git
XOMBE_COMMIT ?= 2f0a8e744645b51c1749a39c8a4ee581fef1f20a
XOMBE_PATCHES := $(sort $(wildcard patches/*.patch))
XOMBE := $(O)/xombe
XOMBE_STAMP := $(XOMBE)/.t48-patched
XOMBE_CMAKE = -DCMAKE_BUILD_TYPE=Release -DXOMBE_KERNELS=q15 -DXOMBE_BUILD_TESTS=OFF -DXOMBE_BUILD_TOOLS=OFF \
	-DXOMBE_INSTALL=OFF -DBUILD_SHARED_LIBS=OFF

# what was fetched, so a change to the address, commit or patches is noticed
XOMBE_WANT := $(XOMBE_URL) $(XOMBE_COMMIT) $(XOMBE_PATCHES)
$(shell mkdir -p $(O); [ "$$(cat $(O)/xombe.want 2>/dev/null)" = "$(XOMBE_WANT)" ] || echo "$(XOMBE_WANT)" > $(O)/xombe.want)

$(XOMBE_STAMP): $(O)/xombe.want $(XOMBE_PATCHES)
	rm -rf $(XOMBE) $(O)/xombe-arm $(O)/xombe-host
	git init -q $(XOMBE)
	git -C $(XOMBE) fetch -q --depth 1 $(XOMBE_URL) $(XOMBE_COMMIT) || git -C $(XOMBE) fetch -q $(XOMBE_URL)
	git -C $(XOMBE) -c advice.detachedHead=false checkout -q $(XOMBE_COMMIT)
	test "$$(git -C $(XOMBE) rev-parse HEAD)" = "$(XOMBE_COMMIT)"
	for p in $(abspath $(XOMBE_PATCHES)); do echo "xombe: $$(basename $$p)"; git -C $(XOMBE) apply --whitespace=nowarn $$p || exit 1; done
	touch $@

$(O)/xombe-arm/libxombe.a: $(XOMBE_STAMP)
	cmake -S $(XOMBE) -B $(O)/xombe-arm -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=arm \
		-DCMAKE_C_COMPILER=$(ARM_CC) $(XOMBE_CMAKE) > $(O)/xombe-arm.log
	cmake --build $(O)/xombe-arm -j$$(nproc) >> $(O)/xombe-arm.log || { tail -30 $(O)/xombe-arm.log; exit 1; }
	touch $@
$(O)/xombe-host/libxombe.a: $(XOMBE_STAMP)
	cmake -S $(XOMBE) -B $(O)/xombe-host -DCMAKE_C_COMPILER=$(HOST_CC) $(XOMBE_CMAKE) > $(O)/xombe-host.log
	cmake --build $(O)/xombe-host -j$$(nproc) >> $(O)/xombe-host.log || { tail -30 $(O)/xombe-host.log; exit 1; }
	touch $@
$(O)/LICENSE.xombe: $(XOMBE_STAMP)
	cp $(XOMBE)/LICENSE $@

