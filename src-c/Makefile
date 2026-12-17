CC ?= cc

SRC := \
	lib/log.c \
	lib/arena.c \
	lib/strbuf.c \
	lib/pathbuf.c \
	lib/fdutil.c \
	lib/ipc.c \
	lib/loop.c \
	lib/xwin.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
SAN := -fsanitize=address,undefined
LDLIBS := -lxcb

TESTS := test_util test_ipc test_loop test_xwin

all: $(TESTS:%=build/%)

build/%: tests/%.c $(SRC) $(wildcard include/lane/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) -Iinclude $< $(SRC) $(LDLIBS) -o $@

test: all
	./build/test_util
	./build/test_ipc
	./build/test_loop
	@if command -v xvfb-run >/dev/null 2>&1; then \
		xvfb-run -a ./build/test_xwin; \
	else \
		./build/test_xwin; \
	fi

clean:
	rm -rf build

.PHONY: all test clean
