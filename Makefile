PREFIX ?= /usr/local
DESTDIR ?=
BIN = whatmyage
DATA_FILE ?= /etc/users.age
ALLOW_USER_SET ?= 1

CC ?= gcc

-include config.mk

CFLAGS += -Wall -Wextra -DDATA_FILE=\"$(DATA_FILE)\" -DALLOW_USER_SET=$(ALLOW_USER_SET)

all: $(BIN)

$(BIN): whatmyage.c config.mk
	$(CC) $(CFLAGS) -o $@ $<

config.mk:
	@echo "# Auto-generated - do not edit" > $@
	@echo "DATA_FILE := $(DATA_FILE)" >> $@
	@echo "ALLOW_USER_SET := $(ALLOW_USER_SET)" >> $@

install: $(BIN)
	install -d $(DESTDIR)$(PREFIX)/bin
	install -d $(DESTDIR)$(shell dirname $(DATA_FILE))
	install -m 4755 $(BIN) $(DESTDIR)$(PREFIX)/bin/$(BIN)
	touch $(DESTDIR)$(DATA_FILE)
	chmod 600 $(DESTDIR)$(DATA_FILE)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(BIN)

clean:
	rm -f $(BIN) config.mk

.PHONY: all install uninstall clean
