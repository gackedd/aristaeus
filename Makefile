PREFIX ?= /usr/local

aris:
	sh build.sh

test:
	sh tests.sh

install: aris
	install -m 755 aris $(DESTDIR)$(PREFIX)/bin/aris

skill:
	sh skill/package.sh

clean:
	rm -f aris src/*_str.h aristaeus-skill.zip

.PHONY: aris test install skill clean
