# LynxView - visor de imágenes liviano (GTK2)
# Licencia: GPLv3 o posterior
# Compila igual en Slackware 15 de 32 (i586/i686) y 64 bits.

PREFIX  ?= /usr/local
BINDIR  ?= $(PREFIX)/bin
DATADIR ?= $(PREFIX)/share
DESTDIR ?=

CC      ?= gcc
PKGS     = gtk+-2.0 gio-2.0
CFLAGS  ?= -O2 -g
# flags propias aparte, para que CFLAGS="..." desde un SlackBuild no las pise
ALL_CFLAGS = $(CFLAGS) -std=gnu99 -Wall -Wextra -Wno-unused-parameter \
           -Wno-deprecated-declarations \
           -DDATADIR=\"$(DATADIR)\" \
           $(shell pkg-config --cflags $(PKGS))
ALL_LIBS = $(shell pkg-config --libs $(PKGS)) -lm $(LDLIBS)

# Si falta alguna dependencia, avisar claro antes de compilar
ifeq ($(filter clean dist icons,$(MAKECMDGOALS)),)
MISSING := $(shell for p in $(PKGS); do pkg-config --exists $$p || printf '%s ' $$p; done)
ifneq ($(strip $(MISSING)),)
$(error Falta: $(MISSING)-- en Slackware 15 viene en la serie l (gtk+2, glib2); en Debian/Ubuntu: libgtk2.0-dev)
endif
endif

SRC = src/main.c src/viewer.c src/canvas.c src/imgops.c src/fileio.c \
      src/icons.c src/prefs.c src/dialogs.c \
      src/thumbs.c src/sidebar.c
OBJ = $(SRC:.c=.o)
BIN = lynxview
ICON_SIZES = 16 22 24 32 48 64 128 256

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $(OBJ) $(ALL_LIBS)

src/%.o: src/%.c src/lynxview.h
	$(CC) $(ALL_CFLAGS) -c -o $@ $<

# Regenera el ícono (pixel art) desde el dibujo de data/icons/make_icons.py
icons:
	python3 data/icons/make_icons.py

install: $(BIN)
	install -Dm755 $(BIN) $(DESTDIR)$(BINDIR)/$(BIN)
	install -Dm644 data/lynxview.desktop $(DESTDIR)$(DATADIR)/applications/lynxview.desktop
	for s in $(ICON_SIZES); do \
		install -Dm644 data/icons/hicolor/$${s}x$${s}/apps/lynxview.png \
			$(DESTDIR)$(DATADIR)/icons/hicolor/$${s}x$${s}/apps/lynxview.png; \
	done
	install -Dm644 data/icons/hicolor/scalable/apps/lynxview.svg \
		$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/lynxview.svg
	if [ -z "$(DESTDIR)" ]; then \
		gtk-update-icon-cache -q -t $(DATADIR)/icons/hicolor 2>/dev/null || true; \
		update-desktop-database -q $(DATADIR)/applications 2>/dev/null || true; \
	fi

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(BIN) \
		$(DESTDIR)$(DATADIR)/applications/lynxview.desktop \
		$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/lynxview.svg
	for s in $(ICON_SIZES); do \
		rm -f $(DESTDIR)$(DATADIR)/icons/hicolor/$${s}x$${s}/apps/lynxview.png; \
	done

clean:
	rm -f $(OBJ) $(BIN)

VERSION = 0.2.0
dist: clean
	mkdir -p /tmp/lynxview-$(VERSION)
	cp -r Makefile README.md COPYING src data slackbuild /tmp/lynxview-$(VERSION)/
	tar -C /tmp -czf lynxview-$(VERSION).tar.gz lynxview-$(VERSION)
	rm -rf /tmp/lynxview-$(VERSION)

.PHONY: all install uninstall clean icons dist
