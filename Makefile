PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin
BUILD ?= build
VERSION := $(shell cat VERSION)

CC ?= gcc
CXX ?= g++

COMMON_CFLAGS ?= -O2 -g
COMMON_CXXFLAGS ?= -O2 -g

LAUNCHER_CFLAGS := $(COMMON_CFLAGS) -std=c17 -Wall -Wextra -Wpedantic \
	-D_POSIX_C_SOURCE=200809L -DTAM_WITH_VERSION='"$(VERSION)"'

QT_CFLAGS := $(shell pkg-config --cflags Qt6Widgets)
QT_LIBS := $(shell pkg-config --libs Qt6Widgets)
QT_CXXFLAGS := $(COMMON_CXXFLAGS) -std=c++17 -Wall -Wextra -fPIC \
	-DTAM_WITH_VERSION='"$(VERSION)"' $(QT_CFLAGS)

GTK_CFLAGS := $(COMMON_CFLAGS) -std=c17 -Wall -Wextra -D_POSIX_C_SOURCE=200809L \
	-DTAM_WITH_VERSION='"$(VERSION)"' $(shell pkg-config --cflags gtk4 cairo)
GTK_LIBS := $(shell pkg-config --libs gtk4 cairo) -lm

EFL_CFLAGS := $(COMMON_CFLAGS) -std=c17 -Wall -Wextra -D_POSIX_C_SOURCE=200809L \
	-DTAM_WITH_VERSION='"$(VERSION)"' $(shell pkg-config --cflags elementary cairo)
EFL_LIBS := $(shell pkg-config --libs elementary cairo) -lm

BINS := $(BUILD)/tam-with $(BUILD)/tam-with-qt $(BUILD)/tam-with-gtk $(BUILD)/tam-with-efl

all: $(BINS)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/tam-with: src/launcher/tam-with.c VERSION | $(BUILD)
	$(CC) $(LAUNCHER_CFLAGS) $(LDFLAGS) -o $@ src/launcher/tam-with.c

$(BUILD)/tam-with-qt: src/qt/main.cpp VERSION | $(BUILD)
	$(CXX) $(QT_CXXFLAGS) $(LDFLAGS) -o $@ src/qt/main.cpp $(QT_LIBS)

$(BUILD)/tam-with-gtk: src/gtk/main.c VERSION | $(BUILD)
	$(CC) $(GTK_CFLAGS) $(LDFLAGS) -o $@ src/gtk/main.c $(GTK_LIBS)

$(BUILD)/tam-with-efl: src/efl/main.c VERSION | $(BUILD)
	$(CC) $(EFL_CFLAGS) $(LDFLAGS) -o $@ src/efl/main.c $(EFL_LIBS)

test: all
	sh tests/smoke.sh $(BUILD) $(VERSION)

install: all
	install -Dm755 $(BUILD)/tam-with $(DESTDIR)$(BINDIR)/tam-with
	install -Dm755 $(BUILD)/tam-with-qt $(DESTDIR)$(BINDIR)/tam-with-qt
	install -Dm755 $(BUILD)/tam-with-gtk $(DESTDIR)$(BINDIR)/tam-with-gtk
	install -Dm755 $(BUILD)/tam-with-efl $(DESTDIR)$(BINDIR)/tam-with-efl

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/tam-with \
	      $(DESTDIR)$(BINDIR)/tam-with-qt \
	      $(DESTDIR)$(BINDIR)/tam-with-gtk \
	      $(DESTDIR)$(BINDIR)/tam-with-efl

clean:
	rm -rf $(BUILD)

.PHONY: all test install uninstall clean
