# SPDX-License-Identifier: AGPL-3.0-or-later
# mbelib-neo, fetched and built here, never kept in this repository. Include
# after app.mk: it uses O, ARM_CC and HOST_CC.
#
# The source is cloned from MBELIB_URL at MBELIB_COMMIT into $(O)/mbelib, the
# commit is checked, then patches/*.patch (if any) are applied in order. Its
# own CMake builds it twice as a static library, for the phone and for this
# PC. CMake also fetches pffft-neo, its FFT, at the commit and SHA-256 that
# mbelib-neo pins (tools/ci-dependency-pins.env). Scalar code only: the phone
# has no NEON. Its tests, examples and checks on warnings are off. Each
# function and table in a section of its own, so the link keeps only what
# IMBE uses: mbelib-neo also has AMBE, ProVoice and TETRA.
#
# To build from another mbelib-neo: make MBELIB_URL=... MBELIB_COMMIT=<full sha>
MBELIB_URL ?= https://github.com/arancormonk/mbelib-neo.git
MBELIB_COMMIT ?= 9366601040556d1ccd65996ba98343bcc7971065
MBELIB_PATCHES := $(sort $(wildcard patches/*.patch))
MBELIB := $(O)/mbelib
MBELIB_STAMP := $(MBELIB)/.t48-patched
MBELIB_CMAKE = -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="-ffunction-sections -fdata-sections" -DMBELIB_ENABLE_SIMD=OFF -DMBELIB_BUILD_TESTS=OFF \
	-DMBELIB_BUILD_EXAMPLES=OFF -DMBELIB_BUILD_DOCS=OFF -DMBELIB_WARNINGS_AS_ERRORS=OFF -DBUILD_SHARED_LIBS=OFF \
	$(MBELIB_CMAKE_EXTRA)

# what was fetched, so a change to the address, commit or patches is noticed
MBELIB_WANT := $(MBELIB_URL) $(MBELIB_COMMIT) $(MBELIB_PATCHES)
$(shell mkdir -p $(O); [ "$$(cat $(O)/mbelib.want 2>/dev/null)" = "$(MBELIB_WANT)" ] || echo "$(MBELIB_WANT)" > $(O)/mbelib.want)

$(MBELIB_STAMP): $(O)/mbelib.want $(MBELIB_PATCHES)
	rm -rf $(MBELIB) $(O)/mbelib-arm $(O)/mbelib-host
	git init -q $(MBELIB)
	git -C $(MBELIB) fetch -q --depth 1 $(MBELIB_URL) $(MBELIB_COMMIT) || git -C $(MBELIB) fetch -q $(MBELIB_URL)
	git -C $(MBELIB) -c advice.detachedHead=false checkout -q $(MBELIB_COMMIT)
	test "$$(git -C $(MBELIB) rev-parse HEAD)" = "$(MBELIB_COMMIT)"
	for p in $(abspath $(MBELIB_PATCHES)); do echo "mbelib-neo: $$(basename $$p)"; git -C $(MBELIB) apply --whitespace=nowarn $$p || exit 1; done
	touch $@

$(O)/mbelib-arm/libmbe.a: $(MBELIB_STAMP)
	cmake -S $(MBELIB) -B $(O)/mbelib-arm -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=arm \
		-DCMAKE_C_COMPILER=$(ARM_CC) $(MBELIB_CMAKE) > $(O)/mbelib-arm.log 2>&1 || { tail -30 $(O)/mbelib-arm.log; exit 1; }
	cmake --build $(O)/mbelib-arm --target mbe-static -j$$(nproc) >> $(O)/mbelib-arm.log 2>&1 || { tail -30 $(O)/mbelib-arm.log; exit 1; }
	cp "$$(find $(O)/mbelib-arm -name 'libmbe*.a' | head -1)" $@
$(O)/mbelib-host/libmbe.a: $(MBELIB_STAMP)
	cmake -S $(MBELIB) -B $(O)/mbelib-host -DCMAKE_C_COMPILER=$(HOST_CC) $(MBELIB_CMAKE) > $(O)/mbelib-host.log 2>&1 || { tail -30 $(O)/mbelib-host.log; exit 1; }
	cmake --build $(O)/mbelib-host --target mbe-static -j$$(nproc) >> $(O)/mbelib-host.log 2>&1 || { tail -30 $(O)/mbelib-host.log; exit 1; }
	cp "$$(find $(O)/mbelib-host -name 'libmbe*.a' | head -1)" $@

# the licences that go in the package beside the program
$(O)/LICENSE.mbelib-neo: $(MBELIB_STAMP)
	cp $(MBELIB)/LICENSE $@
$(O)/NOTICE.mbelib-neo: $(MBELIB_STAMP)
	{ echo "radiohead.imbe is built with mbelib-neo $(MBELIB_COMMIT)"; \
	  echo "($(MBELIB_URL)), GPL-2.0-or-later, and its FFT, pffft-neo."; \
	  echo "The source of this build is published beside the package in the feed."; echo; \
	  echo "== mbelib's original ISC notice"; cat $(MBELIB)/LICENSES/ISC.txt; echo; \
	  echo "== PFFFT's notice"; cat $(MBELIB)/LICENSES/LicenseRef-PFFFT.txt; } > $@

# the complete source of this build, for the feed (GPL): this module, mbelib-neo
# as patched (mbelib/), and pffft-neo as CMake fetched it (pffft-neo/, which
# mbelib-neo's CMake takes with -DFETCHCONTENT_SOURCE_DIR_MBELIB_PFFFT=DIR;
# MBELIB_CMAKE_EXTRA passes it)
source: $(O)/mbelib-arm/libmbe.a
	mkdir -p $(O)/src-tmp/radiohead.imbe-$(VERSION)
	tar -C . --exclude=./build -cf - . | tar -C $(O)/src-tmp/radiohead.imbe-$(VERSION) -xf -
	tar -C $(O) --exclude=.git -cf - mbelib | tar -C $(O)/src-tmp/radiohead.imbe-$(VERSION) -xf -
	cp -r $(O)/mbelib-arm/_deps/mbelib_pffft-src $(O)/src-tmp/radiohead.imbe-$(VERSION)/pffft-neo
	tar -C $(O)/src-tmp --sort=name --mtime=@0 --owner=0 --group=0 -czf $(O)/radiohead.imbe-$(VERSION)-source.tar.gz radiohead.imbe-$(VERSION)
	rm -rf $(O)/src-tmp
.PHONY: source
