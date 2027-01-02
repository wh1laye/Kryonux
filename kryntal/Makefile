CC ?= gcc
CFLAGS ?= -O2
CFLAGS += -std=gnu17 -Wall -Wextra -Wsign-conversion -Wformat=2 -Werror -Wformat-truncation -fstack-protector-strong -fPIE -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3
LDFLAGS += -pie -Wl,-z,relro,-z,now
PREFIX ?= /usr/local
DESTDIR ?=
THEMES := $(wildcard themes/*.theme)
CFLAGS += -DTHEMES_SYSDIR=\"$(PREFIX)/share/kryntal/themes\"

SRCS := main.c util.c lang.c config.c parse.c expand.c env.c builtin.c exec.c repl.c alias.c func.c script.c history.c syntax.c complete.c prompt.c git.c theme.c flow.c context.c recovery.c help.c edit.c power.c
HDRS := kryntal.h messages.h
TRIPLE := $(shell $(CC) -dumpmachine 2>/dev/null)

all: kryntal

kryntal: platform $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRCS)

platform:
	@case "$(TRIPLE)" in \
	  x86_64-*linux*|aarch64-*linux*|arm64-*linux*) ;; \
	  *) echo "kryntal: unsupported target '$(TRIPLE)': only Linux x86_64 and ARM64 are supported" >&2; exit 1 ;; \
	esac

check: kryntal
	sh tests/run.sh ./kryntal
	sh tests/resilience.sh ./kryntal

install: kryntal
	install -Dm755 kryntal $(DESTDIR)$(PREFIX)/bin/kryntal
	install -Dm755 kryntal-login $(DESTDIR)$(PREFIX)/bin/kryntal-login
	install -Dm644 config.example $(DESTDIR)$(PREFIX)/share/kryntal/config.example
	for t in $(THEMES); do install -Dm644 $$t $(DESTDIR)$(PREFIX)/share/kryntal/themes/$$(basename $$t); done

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/kryntal
	rm -f $(DESTDIR)$(PREFIX)/bin/kryntal-login
	rm -f $(DESTDIR)$(PREFIX)/share/kryntal/config.example
	for t in $(THEMES); do rm -f $(DESTDIR)$(PREFIX)/share/kryntal/themes/$$(basename $$t); done
	-rmdir $(DESTDIR)$(PREFIX)/share/kryntal/themes
	-rmdir $(DESTDIR)$(PREFIX)/share/kryntal

clean:
	rm -f kryntal

.PHONY: all platform check install uninstall clean
