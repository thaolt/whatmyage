PREFIX ?= /usr/local
DESTDIR ?=
BIN = whatmyage
DATA_FILE ?= /etc/users.age

CC ?= gcc
CFLAGS ?= -Wall -Wextra -DDATA_FILE=\"$(DATA_FILE)\"

all: $(BIN)

$(BIN): whatmyage.c
	$(CC) $(CFLAGS) -o $@ $<

install: $(BIN)
	install -d $(DESTDIR)$(PREFIX)/bin
	install -d $(DESTDIR)$(shell dirname $(DATA_FILE))
	install -m 4755 $(BIN) $(DESTDIR)$(PREFIX)/bin/$(BIN)
	touch $(DESTDIR)$(DATA_FILE)
	chmod 600 $(DESTDIR)$(DATA_FILE)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(BIN)

clean:
	rm -f $(BIN)

.PHONY: all install uninstall clean
