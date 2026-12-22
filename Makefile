# SPDX-License-Identifier: AGPL-3.0-or-later
# Every vocoder module in modules/, and the feed. Needs T48_SDK (README.md).
#   make            build every module, for the phone and for this PC
#   make tools      each module's test and timing tools
#   make test       each module's tests, on this PC
#   make feed       package every module into site/, with index.json and a page;
#                   site/source/ has the source of each module that has to ship it (GPL)
MODULES := $(patsubst modules/%/Makefile,%,$(wildcard modules/*/Makefile))
SITE := site

all tools test:
	@for m in $(MODULES); do $(MAKE) -C modules/$$m $@ || exit 1; done

feed: all
	rm -rf ./$(SITE)
	mkdir -p $(SITE)
	@for m in $(MODULES); do $(MAKE) -s -C modules/$$m package >/dev/null || exit 1; \
		cp modules/$$m/build/*.t48app $(SITE)/; \
		if cat modules/$$m/Makefile modules/$$m/*.mk | grep -q '^source:'; then \
			$(MAKE) -s -C modules/$$m source >/dev/null || exit 1; \
			mkdir -p $(SITE)/source; cp modules/$$m/build/*-source.tar.gz $(SITE)/source/; fi; done
	$(T48_SDK)/bin/t48-pack --index $(SITE)
	python3 scripts/feed-page.py $(SITE) > $(SITE)/index.html

clean:
	@for m in $(MODULES); do $(MAKE) -C modules/$$m clean; done
	rm -rf ./$(SITE)

.PHONY: all tools test feed clean
