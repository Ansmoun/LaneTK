CC ?= cc

SRC := \
	lib/log.c \
	lib/arena.c \
	lib/strbuf.c \
	lib/pathbuf.c \
	lib/fdutil.c \
	lib/ipc.c \
	lib/loop.c \
	lib/xwin.c \
	lib/server.c \
	lib/window.c \
	lib/tooltip.c \
	lib/prompt.c \
	lib/popover.c \
	lib/textpopup.c \
	lib/osd.c \
	lib/idlewatch.c \
	lib/lock.c \
	lib/anim.c \
	lib/fs.c \
	lib/inotify.c \
	lib/xkb.c \
	lib/signal.c \
	lib/mem.c \
	lib/ewmh.c \
	lib/poll.c \
	lib/reload.c \
	lib/usock.c \
	lib/autostart.c \
	lib/xsessions.c \
	lib/uri.c \
	lib/pngmeta.c \
	lib/thumbs.c \
	lib/xshape_anim.c \
	lib/power.c \
	lib/udev_monitor.c \
	lib/lru.c \
	lib/images.c \
	lib/format.c \
	lib/util.c \
	lib/json.c \
	lib/greetd.c \
	lib/async.c \
	lib/data.c \
	lib/intro.c \
	lib/xdnd.c \
	lib/xsettings.c \
	lib/draw.c \
	lib/widget.c \
	lib/textarea.c \
	lib/popup.c \
	lib/scroll.c \
	lib/pages.c \
	lib/entry.c \
	lib/theme.c \
	lib/screens.c \
	lib/icons.c \
	lib/tabs.c \
	lib/controls.c \
	lib/datashow.c \
	lib/text.c \
	lib/group.c \
	lib/rows.c \
	lib/card.c \
	lib/pills.c \
	lib/pillrow.c \
	lib/dataviz.c \
	lib/barrow.c \
	lib/barmulti.c \
	lib/dualspark.c \
	lib/closebutton.c \
	lib/sidebar.c \
	lib/calendar.c \
	lib/gallery.c \
	lib/paletteui.c \
	lib/logoutbutton.c \
	lib/actions.c \
	lib/button.c \
	lib/cardbutton.c \
	lib/menutree.c \
	lib/contextmenu.c \
	lib/tabsbar.c \
	lib/tabbedpanel.c \
	lib/icon.c \
	lib/avatar.c \
	lib/kv.c \
	lib/svg.c \
	lib/golden.c \
	lib/clipboard.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
SAN := -fsanitize=address,undefined
LDLIBS := -lxcb -lxcb-icccm -lxkbcommon $(PANGO_LIBS) -ldl -lpthread -lm

TESTS := test_util test_ipc test_loop test_xwin test_server test_core test_popups test_anim test_ewmh test_util_sys test_sysproc test_thumbs test_helpers test_data test_intro test_xdnd test_xsettings test_osd test_idlewatch test_lock test_clipboard test_draw test_widget test_svg test_scroll test_entry test_theme test_icons test_widgets2 test_text test_widgets3 test_widgets4 test_widgets5 test_widgets6 test_widgets7 test_widgets8 test_widgets9 test_widgets10 test_widgets11 test_greetd

all: $(TESTS:%=build/%)

build/%: tests/%.c $(SRC) $(wildcard include/lane/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) -Iinclude $< $(SRC) $(LDLIBS) -o $@

test: all
	./build/test_anim
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_ewmh
	./build/test_util
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_util_sys
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_sysproc
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_thumbs
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_helpers
	./build/test_data
	./build/test_intro
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_xdnd
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_xsettings
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_osd
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_idlewatch
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_clipboard
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_lock
	./build/test_ipc
	ASAN_OPTIONS=detect_leaks=1 ./build/test_greetd
	./build/test_loop
	./build/test_widget
	./build/test_scroll
	./build/test_entry
	./build/test_theme
	./build/test_icons
	./build/test_widgets2
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_text
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets3
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets4
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets5
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets6
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets7
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets8
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets9
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets10
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_widgets11
	./build/test_svg
	@if command -v xvfb-run >/dev/null 2>&1; then \
		xvfb-run -a ./build/test_xwin; \
		ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_server; \
		ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_core; \
		ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_popups; \
	else \
		./build/test_xwin; \
		ASAN_OPTIONS=detect_leaks=0 ./build/test_server; \
		ASAN_OPTIONS=detect_leaks=0 ./build/test_core; \
		ASAN_OPTIONS=detect_leaks=0 ./build/test_popups; \
	fi
	@ASAN_OPTIONS=detect_leaks=0 ./build/test_draw --golden-dir tests/goldens

clean:
	rm -rf build

.PHONY: all test clean
