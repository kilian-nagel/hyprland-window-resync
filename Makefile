PROTO_XML := /usr/share/wayland-protocols/staging/ext-foreign-toplevel-list/ext-foreign-toplevel-list-v1.xml
PROTO_H   := protocols/ext-foreign-toplevel-list-v1-client-protocol.h
PROTO_C   := protocols/ext-foreign-toplevel-list-v1-protocol.c

CFLAGS ?= -Wall -Wextra -Wno-unused-parameter -g
LDLIBS := -lwayland-client

main: main.c $(PROTO_C) $(PROTO_H)
	$(CC) $(CFLAGS) -o $@ main.c $(PROTO_C) $(LDLIBS)

$(PROTO_H): $(PROTO_XML)
	@mkdir -p protocols
	wayland-scanner client-header $< $@

$(PROTO_C): $(PROTO_XML)
	@mkdir -p protocols
	wayland-scanner private-code $< $@

clean:
	rm -f main

.PHONY: clean
