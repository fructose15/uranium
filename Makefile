# Generated automatically by ./configure
# Target: linux (x86_64)
# System locale default: auto
# For Windows builds, use config.h with build.bat or Makefile.win.

CC        = /usr/bin/gcc
CFLAGS    = -std=c99 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L -O2 -DURANIUM_PLATFORM_LINUX=1 -DURANIUM_DEFAULT_LANG="auto" -Isrc -I.
OBJCFLAGS = -fobjc-arc -Wall -Wextra -O2 -DURANIUM_PLATFORM_LINUX=1 -DURANIUM_DEFAULT_LANG="auto" -Isrc -I.
LDFLAGS   = 
LIBS      = -lm
PREFIX    = /usr/local
BINDIR    = /usr/local/bin
SHAREDIR  = /usr/local/share/uranium
MANDIR    = /usr/local/share/man

SRCS = src/main.c src/locale.c src/html.c src/net.c src/window.c 
OBJS = $(addsuffix .o,$(basename $(SRCS)))
TARGET = uranium

.PHONY: all install uninstall clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS) $(LIBS)

src/%.o: src/%.c src/platform.h src/locale.h src/html.h src/net.h src/window.h src/logo.h config.h
	$(CC) $(CFLAGS) -c $< -o $@



install: $(TARGET)
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 0755 $(TARGET) "$(DESTDIR)$(BINDIR)/$(TARGET)"
	install -d "$(DESTDIR)$(SHAREDIR)"
	@if [ -f assets/logo.png ]; then install -m 0644 assets/logo.png "$(DESTDIR)$(SHAREDIR)/logo.png"; fi
	@if [ -f LICENSE ]; then install -m 0644 LICENSE "$(DESTDIR)$(SHAREDIR)/LICENSE"; fi
	@if [ -f MANUAL.md ]; then install -m 0644 MANUAL.md "$(DESTDIR)$(SHAREDIR)/MANUAL.md"; fi
	@if [ -f agents.md ]; then install -m 0644 agents.md "$(DESTDIR)$(SHAREDIR)/agents.md"; fi
	@if [ -f man/uranium.1 ]; then install -d "$(DESTDIR)$(MANDIR)/man1" && install -m 0644 man/uranium.1 "$(DESTDIR)$(MANDIR)/man1/uranium.1"; fi

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/$(TARGET)"
	rm -f "$(DESTDIR)$(MANDIR)/man1/uranium.1"
	rm -rf "$(DESTDIR)$(SHAREDIR)"

test: $(TARGET)
	./$(TARGET) --version
	./$(TARGET) --lang
	./$(TARGET) help
	./$(TARGET) --dump uranium://home | head -n 12

clean:
	rm -f $(OBJS) $(TARGET)
