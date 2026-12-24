CXX ?= g++
MOC ?= moc
PEONY_INCLUDE ?= /usr/include/peony-qt
TRIPLET ?= $(shell $(CXX) -dumpmachine)
PLUGIN_DIR ?= /usr/lib/$(TRIPLET)/peony-extensions
CXXFLAGS ?= -O2 -Wall -Wextra
FLAGS = $(CXXFLAGS) -std=c++17 -fPIC -pthread
QT = $(shell pkg-config --cflags --libs Qt5Widgets)
LIBS = $(shell pkg-config --cflags --libs libarchive libzip)

.PHONY: all check check-menu install clean
all: fengzip

fengzip: main.cpp archive.hpp pack.hpp ../src/parallel.hpp
	$(CXX) $(FLAGS) $< $(QT) $(LIBS) -o $@

peony.moc: peony.cpp
	$(MOC) -I$(PEONY_INCLUDE) $(shell pkg-config --cflags Qt5Widgets) $< -o $@

libfengzip-menu.so: peony.cpp peony.moc
	$(CXX) $(FLAGS) -shared -I$(PEONY_INCLUDE) $< $(QT) -o $@

test-peony: test_peony.cpp
	$(CXX) $(FLAGS) -I$(PEONY_INCLUDE) $< $(QT) -o $@

check: fengzip
	python3 test.py ./fengzip

check-menu: libfengzip-menu.so test-peony
	QT_QPA_PLATFORM=offscreen ./test-peony "$(CURDIR)/libfengzip-menu.so"

BIN ?= fengzip
MENU ?= libfengzip-menu.so
install: $(BIN)
	install -Dm755 "$(BIN)" "$(DESTDIR)/usr/bin/fengzip"
	install -Dm644 fengzip.desktop "$(DESTDIR)/usr/share/applications/fengzip.desktop"
	install -Dm644 fengzip.conf "$(DESTDIR)/usr/share/applications/context-menus/fengzip.conf"
	install -Dm644 ../assets/sail.png "$(DESTDIR)/usr/share/icons/hicolor/256x256/apps/fengzip.png"
	if test -f "$(MENU)"; then install -Dm755 "$(MENU)" "$(DESTDIR)$(PLUGIN_DIR)/libfengzip-menu.so"; fi

clean:
	$(RM) fengzip libfengzip-menu.so peony.moc test-peony
