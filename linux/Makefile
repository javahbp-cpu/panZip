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
all: panzip

HEADERS = locale.hpp archive.hpp pack.hpp list_model.hpp ../src/parallel.hpp ../src/archive_limits.hpp

panzip: main.cpp $(HEADERS)
	$(CXX) $(FLAGS) $< $(QT) $(LIBS) -o $@

peony.moc: peony.cpp
	$(MOC) -I$(PEONY_INCLUDE) $(shell pkg-config --cflags Qt5Widgets) $< -o $@

libpanzip-menu.so: peony.cpp peony.moc locale.hpp
	$(CXX) $(FLAGS) -shared -I$(PEONY_INCLUDE) $< $(QT) -o $@

test-peony: test_peony.cpp locale.hpp
	$(CXX) $(FLAGS) -I$(PEONY_INCLUDE) $< $(QT) -o $@

test-list: test_list.cpp main.cpp $(HEADERS)
	$(CXX) $(FLAGS) $< $(QT) $(LIBS) -o $@

check: panzip test-list
	python3 test_locale.py ./panzip
	QT_QPA_PLATFORM=offscreen ./test-list zh-CN
	QT_QPA_PLATFORM=offscreen ./test-list zh-TW
	QT_QPA_PLATFORM=offscreen ./test-list en
	python3 test.py ./panzip

check-menu: libpanzip-menu.so test-peony
	QT_QPA_PLATFORM=offscreen ./test-peony "$(CURDIR)/libpanzip-menu.so" zh-CN
	QT_QPA_PLATFORM=offscreen ./test-peony "$(CURDIR)/libpanzip-menu.so" zh-TW
	QT_QPA_PLATFORM=offscreen ./test-peony "$(CURDIR)/libpanzip-menu.so" en

BIN ?= panzip
MENU ?= libpanzip-menu.so
install: $(BIN)
	install -Dm755 "$(BIN)" "$(DESTDIR)/usr/bin/panzip"
	install -Dm644 ../LICENSE "$(DESTDIR)/usr/share/doc/panzip/copyright"
	install -Dm644 panzip.desktop "$(DESTDIR)/usr/share/applications/panzip.desktop"
	install -Dm644 panzip.conf "$(DESTDIR)/usr/share/applications/context-menus/panzip.conf"
	install -Dm644 ../assets/sail.png "$(DESTDIR)/usr/share/icons/hicolor/256x256/apps/panzip.png"
	if test -f "$(MENU)"; then install -Dm755 "$(MENU)" "$(DESTDIR)$(PLUGIN_DIR)/libpanzip-menu.so"; fi

clean:
	$(RM) panzip libpanzip-menu.so peony.moc test-peony test-list
